/*****************************************************************
  File:         display.ino
  Description:  1.Wire interface (Clock Frequency: 400K) is used to communicate with BMD31M090.
                2.Hardware Serial (BAUDRATE 115200) is used to communicate with Serial Port Monitor.
  connection method: sclPin:SCL(D19) sdaPin:SDA(D18)
******************************************************************/
// 檔案說明：
// 1. 使用 I2C (400KHz) 與 BMD31M090 OLED 顯示模組通訊
// 2. 使用硬體序列埠 (115200) 與序列監控視窗通訊
// 硬體連線：SCL 接 D19，SDA 接 D18
#pragma once
#include "BMD31M090.h"   // 引入 BMD31M090 函式庫
#include "Bitmap.h"      // 引入圖片（位圖）資料
#include "variant.h"
#define BMD31M090_WIDTH   128        // OLED 模組寬度：128 像素
#define BMD31M090_HEIGHT  64         // OLED 模組高度：64 像素
#define BMD31M090_ADDRESS 0x3C       // OLED I2C 位址，依據硬體可選 0x3C 或 0x3D
#include "AppState.h" 
#include "clouding.h"
#include "TCP.h"

/*
==============================================================================
 檔案名稱：OledLib.h
 功能說明：BMD31M090 0.96 吋 OLED（128x64, I2C）顯示控制函式庫

------------------------------------------------------------------------------
 一、整體運作流程解說
------------------------------------------------------------------------------
 本檔封裝 OLED 顯示模組的初始化、繪字、清除、以及「按鍵輸入 → 顯示 →
 送出雲端」的互動流程。主程式（.ino）只需在 setup() 呼叫 initOled()，
 並在 loop() 中依序處理按鍵、呼叫本檔提供的函式即可。

 主要流程如下：

 1. 初始化階段
    - initOled()：啟動 Serial（115200），呼叫 BMD31.begin(0x3C) 初始化
      OLED，並在畫面顯示 "Oled ready!" 提示初始化完成。

 2. 待機 / 提示階段
    - showHint()：顯示 "Start/Restart" 與 "Enter" 提示，告知使用者按鍵
      可開始輸入。
    - showExit()：顯示 "Exit" 訊息後延遲 1 秒。

 3. 按鍵輸入階段
    - 使用者每按一個十六進位鍵（0-9、A-F），呼叫 appendHexIndex(key)
      將字元附加到全域緩衝區 oledbuf（最多 10 碼），並即時以
      printBMKOled() 重畫 "KEY:xxxxxxxxxx" 於 OLED。
    - 若輸入超過 10 碼，會顯示 "More than 10 digits" 並清空重來。
    - 若按刪除鍵，呼叫 Deletedata() 刪除最後一個字元並重畫。
    - 每次輸入/刪除都會呼叫 touchActivity() 更新最後活動時間。

 4. 閒置逾時偵測
    - idleTimedOut(started)：若已開始輸入且距 lastActivityAt 超過
      IDLE_MS（30 秒），回傳 true，主程式可據此重置狀態。
    - touchActivity()：更新 lastActivityAt 為目前 millis()。

 5. 送出階段
    - isReadyToSubmit(started)：當 cursor == 10（已輸入滿 10 碼）時
      回傳 true，主程式可據此呼叫 Submit()。
    - Submit()：印出 key、以 showMsgSubmit() 顯示 "Submit OK"，
      再呼叫 getIP()/GetMAC()（來自 TCP.h）取得網路資訊，透過
      SendtoClouding()（來自 clouding.h）上傳 key、IP、MAC，
      最後清空緩衝並重畫畫面。

 6. 結果顯示
    - returnResult(id, result)：清除畫面後顯示 "ID:" 與 "Result:"，
      常用於顯示伺服器回應。

 二、全域狀態變數
    - cursor：目前輸入位置（0~10），代表 oledbuf 中已寫入幾個字元。
    - oledbuf[11]：輸入緩衝區，最多 10 碼 + '\0' 結尾。
    - lastActivityAt：最後一次活動的時間戳（millis），用於閒置逾時判斷。
    - IDLE_MS：閒置逾時門檻（30000ms = 30 秒）。

 三、硬體接線
    - OLED SCL → D19
    - OLED SDA → D18
    - I2C 時脈 400KHz，I2C 位址預設 0x3C（部分模組為 0x3D）。

 四、注意事項
    - appendHexIndex() 的註解寫「已滿 8 碼」，但實際判斷為 cursor >= 10，
      且 isReadyToSubmit() 也以 10 碼為準，請以程式邏輯（10 碼）為準。
    - Submit() 內呼叫的 getIP()/GetMAC() 來自 TCP.h，SendtoClouding()
      來自 clouding.h，需確認主程式已正確引入並初始化網路。
    - showMsg() 與 showMsgSubmit() 內的 delay() 會阻塞主程式，屬簡化
      寫法；若需即時反應可按鍵掃描與顯示分離。
    - BMD31.drawString() 使用 (u8*) 轉型傳入 C 字串，呼叫時務必確保
      字串以 '\0' 結尾。
==============================================================================
*/

uint8_t t = ' ';  // 測試用的 ASCII 字元，初始為空白
static uint8_t cursor = 0;          // 下一個要寫入的位置（oledbuf 目前長度）
static char oledbuf[11] = {0};       // 輸入緩衝：最多 10 碼 + '\0'

// 建立 OLED 物件，使用 Wire1（第二組 I2C），尺寸 128x64
BMD31M090     BMD31(BMD31M090_WIDTH, BMD31M090_HEIGHT, &Wire1);

//void returnResult(const char* id, const String result);

const unsigned long IDLE_MS = 30000;      // 閒置逾時門檻：30 秒
static unsigned long lastActivityAt = 0;  // 最後一次活動時間戳

/*
 函式：clearDisplay()
 功能：清除 OLED 顯示緩衝（尚未實際送到螢幕，需再呼叫 display()）。
*/
void clearDisplay(){
  BMD31.clearDisplay(); // 清除顯示緩衝
}

/*
 函式：display()
 功能：將顯示緩衝內容實際更新到 OLED 螢幕。
*/
void display(){
  BMD31.display();
}

/*
 函式：returnResult(id, result)
 功能：清除畫面後顯示 "ID:" 與 "Result:" 兩行資訊，常用於顯示伺服器回應。
 參數：id     — 識別碼字串
       result — 結果字串
*/
inline void returnResult(String id,String result){
  clearDisplay();
  display();
  BMD31.drawString(6, displayROW0, (u8*)"ID:");           // 第 0 列顯示 ID:
  BMD31.drawString(40, displayROW0, (u8*)id.c_str());     // 同列右側顯示 id
  BMD31.drawString(6, displayROW3, (u8*)"Result:");       // 第 3 列顯示 Result:
  BMD31.drawString(6, displayROW5, (u8*)result.c_str());  // 第 5 列顯示結果
  //display();  
  delay(1500);                                            // 停留 1.5 秒方便閱讀
}

/*
 函式：idleTimedOut(started)
 功能：判斷是否已開始輸入且閒置超過 IDLE_MS。
 回傳：true 表示已逾時；false 表示尚未開始或尚未逾時。
*/
inline bool idleTimedOut(bool started) {
  return started && (long)(millis() - lastActivityAt) >= (long)IDLE_MS;
}

/*
 函式：touchActivity()
 功能：更新最後活動時間為目前 millis()，用於重置閒置計時。
*/
inline void touchActivity() { lastActivityAt = millis(); }

/*
 函式：printBMKOled(oledbuf)
 功能：在 OLED 第 0 列顯示 "KEY:" 與目前輸入字串。
 參數：oledbuf — 目前輸入緩衝（C 字串）
*/
static inline void printBMKOled(const char* oledbuf){
  // 合併字串 → "UID:C0459F09"
  BMD31.drawString(6, displayROW0, (u8*)"KEY:");          // 顯示 "KEY:"
  BMD31.drawString(40, displayROW0, (u8*)oledbuf);        // 右側顯示輸入內容
}

/*
 函式：renderLine()
 功能：僅將 oledbuf 畫到第 0 列（目前未使用，保留供除錯）。
*/
static inline void renderLine() {
  //BMD31.clearDisplay();
  BMD31.drawString(8, displayROW0, (u8*)oledbuf);
  //BMD31.display();
}

/*
 函式：resetLine()
 功能：重設輸入狀態（cursor 歸零、緩衝清空），不重畫畫面。
*/
static inline void resetLine() {
  cursor = 0; oledbuf[0] = '\0'; //renderLine();
}

/*
 函式：showMsg(msg, ms)
 功能：顯示一則訊息於第 0 列，並保留 "KEY:" 與目前輸入，停留 ms 毫秒後
       清除畫面並回到原本輸入畫面。
 參數：msg — 要顯示的訊息
       ms  — 停留毫秒數（預設 1000）
*/
static inline void showMsg(const char* msg, uint16_t ms=1000) {
  BMD31.clearDisplay();
  BMD31.display();
  BMD31.drawString(8, displayROW0, (u8*)msg);             // 顯示訊息
  BMD31.drawString(6, displayROW2, (u8*)"KEY:");          // 顯示 KEY:
  BMD31.drawString(40, displayROW2, (u8*)oledbuf);        // 顯示目前輸入
                          // 先顯示
  delay(ms);                              // 再停留
  clearDisplay();
  display();
  printBMKOled(oledbuf);                          // 回到原本輸入畫面
}

/*
 函式：showMsgSubmit(msg, ms)
 功能：與 showMsg 類似，但停留後「不清除畫面」，常用於送出成功提示。
 參數：msg — 要顯示的訊息
       ms  — 停留毫秒數（預設 1000）
*/
static inline void showMsgSubmit(const char* msg, uint16_t ms=1000) {
  BMD31.clearDisplay();
  BMD31.display();
  BMD31.drawString(8, displayROW0, (u8*)msg);             // 顯示訊息
  BMD31.drawString(6, displayROW2, (u8*)"KEY:");          // 顯示 KEY:
  BMD31.drawString(40, displayROW2, (u8*)oledbuf);        // 顯示目前輸入
                          // 先顯示
  delay(ms);                              // 再停留
  
}

/*
 函式：showNeed10()
 功能：顯示「輸入不足 10 碼」提示。
*/
inline void showNeed10() {
  Serial.println("Need 10 digits");
  showMsg("Need 10 digits", 1200);         // 顯示不足 10 碼
  
}

/*
 函式：Submit()
 功能：送出目前輸入的 key。流程：
       1. 序列埠印出 key。
       2. OLED 顯示 "Submit OK"。
       3. 取得 IP 與 MAC（TCP.h）。
       4. 呼叫 SendtoClouding() 上傳 key、IP、MAC（clouding.h）。
       5. 重設輸入緩衝、清畫面、回到輸入畫面、更新活動時間。
*/
void Submit(){
  Serial.print("Submit the key: ");
  Serial.println(oledbuf);
  showMsgSubmit("Submit OK", 1200);             // 顯示成功
  String ip = getIP();                          // 取得目前 IP（TCP.h）
  String MAC = GetMAC();                        // 取得模組 MAC（TCP.h）
  SendtoClouding(String(oledbuf),ip,MAC);       // 上傳至雲端（clouding.h）
  resetLine();                            // 成功後清空下一輪
  clearDisplay();
  display();
  printBMKOled(oledbuf);
  touchActivity();  
  
  //showsubmit();
}

/*
 函式：isReadyToSubmit(started)
 功能：判斷是否已開始輸入且已滿 10 碼，可進行送出。
 回傳：true 表示可以送出。
*/
inline bool isReadyToSubmit(bool started) { 
  return started && cursor == 10; 
}

/*
 函式：showExit()
 功能：顯示 "Exit" 訊息並延遲 1 秒。
*/
static inline void showExit() {
  BMD31.clearDisplay();
  BMD31.drawString(8, displayROW0, (u8*)"Exit");
  Serial.println("Exit");
  delay(1000);
  BMD31.display();
  
}

/*
 函式：showHint()
 功能：顯示 "Start/Restart" 與 "Enter" 提示，告知使用者可開始輸入。
*/
static inline void showHint() {
  BMD31.clearDisplay();
  BMD31.drawString(8, displayROW0, (u8*)"Start/Restart");
  BMD31.drawString(8, displayROW4, (u8*)"Enter");
  Serial.println("Start/Restart Enter");
  delay(1000);
  BMD31.clearDisplay();
  BMD31.display();
  
}

/*
 函式：Deletedata(started)
 功能：刪除輸入緩衝的最後一個字元並重畫；若尚未開始或緩衝為空則提示。
 參數：started — 是否已進入輸入狀態
*/
void Deletedata(bool started){
  if (!started) return;                // 未開始就不處理（可按需移除）
  if (cursor == 0){//如果沒有任何數字
    showMsg("No Message", 1000);//顯示沒有訊息
    Serial.println("no message!");
    return;//結束
  }
  Serial.print("delete!");
  Serial.println(oledbuf[cursor-1]);
  cursor--;                             // 指向上一個位置
  oledbuf[cursor] = '\0';               // 新的字串結尾
  
  printBMKOled(oledbuf);                         // 重畫
  touchActivity();  
}

/*
 函式：appendHexIndex(key)
 功能：將按鍵字元附加到輸入緩衝並重畫。若已滿 10 碼則顯示提示並清空重來。
 參數：key — 要附加的十六進位字元（0-9、A-F）
*/
inline void appendHexIndex(char key) {
    if (cursor >= 10){// 已滿 10 碼就不再追加
      
      resetLine();
      clearDisplay();
      display();
      Serial.println("More than 10 digits");
      BMD31.drawString(8, displayROW0, (u8*)"More than");
      BMD31.drawString(8, displayROW4, (u8*)"10 digits");
      delay(1500);
      clearDisplay();
      display();
      printBMKOled(oledbuf);
      return;
      
    }               
      oledbuf[cursor++] = key;          // 附加字元並遞增位置
      oledbuf[cursor] = '\0';           // 補上字串結尾
      
      Serial.println(oledbuf);
      printBMKOled(oledbuf);
      touchActivity();  
      
}

/*
 函式：initOled()
 功能：初始化序列埠與 OLED 模組，並顯示 "Oled ready!"。
*/
void initOled()
{
  Serial.begin(115200);   // 初始化序列監控
  Serial.println("BMD31M090 0.96\" OLED Module Sketch");

  BMD31.begin(BMD31M090_ADDRESS); // 初始化 OLED，設定 I2C 位址
  BMD31.drawString(8, displayROW0, (u8*)"Oled ready!");
  delay(100); // 延遲 100ms，等待模組啟動完成

  
}

/*
 函式：printNoDetect()
 功能：顯示 "No Response" 訊息（例如感測器無回應時）。
*/
void printNoDetect(){
  BMD31.drawString(8, displayROW0, (u8*)"No Response");
  //delay(2000);
}

/*
 函式：printOled(data)
 功能：在 OLED 第 0 列顯示 "UID:" + data。
 參數：data — 要顯示的 UID 字串
*/
void printOled(String data){
  // 合併字串 → "UID:C0459F09"
  String line = "UID:" + data;

  // 把 Arduino String 轉成 C 字串給函式
  BMD31.drawString(8, displayROW0, (u8*)line.c_str());
  //delay(2000);
}