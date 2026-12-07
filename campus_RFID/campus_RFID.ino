#include "BMC11T001Lib.h"          // 引入 BMC11T001 模組的函式庫
#include "BMK52T016Lib.h"          // 引入 BMK52T016 矩陣鍵盤函式庫
#include "OledLib.h"               // 引入 BMD31M090 OLED 顯示函式庫
#include "TCP.h"                   // 引入 Wi-Fi / 網路資訊函式庫
#include "clouding.h"              // 引入雲端上傳函式庫
#include "AppState.h"              // 引入全域狀態宣告（extern bool started）

/*
==============================================================================
 檔案名稱：campus_RFID.ino
 功能說明：校園 RFID 讀卡 + 矩陣鍵盤 + OLED 顯示 + Wi-Fi 雲端上傳主程式

------------------------------------------------------------------------------
 一、整體運作解說
------------------------------------------------------------------------------
 本程式為 Arduino 主程式（.ino），整合四個周邊模組：

   - BMC11T001：RFID/NFC 讀卡模組（UART，Serial4），讀取 ISO14443A 卡片 UID。
   - BMK52T016：4x4 矩陣鍵盤（I2C），提供數字/字母輸入與長按功能鍵。
   - BMD31M090：128x64 OLED（I2C），顯示提示、輸入內容與讀卡結果。
   - BMC81M001：Wi-Fi 模組（UART，Serial2），取得 IP/MAC 並上傳雲端。

 系統有兩種操作模式，由全域變數 started 區分：

   (A) 待機模式（started == false）
       - 主迴圈每 500ms 嘗試讀取 RFID 卡片。
       - 若讀到有效 UID，透過 OLED 顯示 UID，並取得 IP/MAC 後
         呼叫 SendtoClouding() 上傳雲端。
       - 此模式下矩陣鍵盤仍會被掃描，但只有長按 C 鍵能進入輸入模式。

   (B) 輸入模式（started == true）
       - 使用者以矩陣鍵盤輸入 10 碼十六進位字串，OLED 即時顯示。
       - C 鍵長按 = 開始輸入；E 鍵長按 = 離開輸入模式；
         D 鍵長按 = 刪除（可連刪）；F 鍵長按 = 送出（滿 10 碼才送）。
       - 閒置 30 秒會自動離開輸入模式。
       - 此模式下「不」讀取 RFID 卡片（避免同時觸發鍵盤與讀卡）。

 運作流程（依 setup → loop 順序）：

 1. setup()
    a. delay(1000)：等待 BMC11T001 模組完成上電初始化。
    b. BMC11.begin(115200)：初始化與讀卡模組的 UART（Serial4）。
    c. Serial.begin(9600)：初始化與電腦序列監控視窗的通訊。
    d. initBMC11()：讓讀卡模組進入 ISO14443A 模式。
    e. initOled()：初始化 OLED，顯示 "Oled ready!"。
    f. initnetwork()：連線 Wi-Fi 並列印網路資訊（TCP.h）。
    g. initBMK()：初始化矩陣鍵盤與 I2C。
    h. 印出 "start" 表示初始化完成。

 2. loop()（每圈執行）
    a. BMKStart()：掃描矩陣鍵盤並處理所有按鍵事件（含長按、輸入、
       刪除、送出、逾時退出）。此函式必須每圈呼叫，才能正確偵測
       按鍵的 0→1 邊緣；不可在 loop 內加長 delay。
    b. 若 started == false（待機模式）：
       - 以 500ms 為間隔（用 static lastTry 計時）嘗試讀卡，
         避免每圈都讀造成模組負擔。
       - 呼叫 checkReadRFIDSuccess() 讀取 UID；失敗則 return
         （結束本圈 loop）。
       - 成功則呼叫 readRFIDUIDString() 取得 UID 字串，印出 Serial、
         顯示於 OLED、取得 IP/MAC，並呼叫 SendtoClouding() 上傳。
    c. 若 started == true（輸入模式）：本 loop 不讀卡，僅由
       BMKStart() 處理鍵盤輸入。

 二、全域變數
    - ip、MAC：預留儲存網路資訊（目前 loop 內另以區域變數取得）。
    - started：是否處於輸入模式；此處為「定義」（bool started = false;），
      與 AppState.h 的 extern 宣告配對。

 三、注意事項
    - setup() 內 BMC11.begin(115200) 的註解寫「鮑率設為 9600bps」，
      但實際傳入 115200，註解與程式不一致，請以程式（115200）為準。
    - loop() 內 `String ip = getIP(); String MAC = GetMAC();` 宣告了
      區域變數，會遮蔽全域 ip/MAC；全域那兩個目前實質上沒用到。
    - `return;` 在 loop() 內等同結束本圈，Arduino 會自動再呼叫 loop()，
      不影響下一圈執行。
    - 待機模式下若讀到卡會上傳雲端，但不會進入輸入模式；若要改成
      「讀卡後進入輸入模式」，需在成功分支加上 enterInput() 之類的呼叫。
    - BMKStart() 內已包含閒置 30 秒自動退出輸入模式的邏輯。
    - 各模組的 UART/I2C 腳位與鮑率請參考對應函式庫（TCP.h、
      BMC11T001Lib.h、OledLib.h、BMK52T016Lib.h）的說明。
==============================================================================
*/

String ip,MAC;                    // 預留儲存網路資訊（全域）
bool started        = false;      // 是否已開始（定義；AppState.h 為 extern 宣告）

/*
 函式：setup()
 功能：Arduino 初始化函式，上電或重置後執行一次。
       依序初始化讀卡模組、序列埠、OLED、Wi-Fi、矩陣鍵盤。
*/
void setup() 
{ 
  delay(1000);                  // 延遲 1 秒，等待 BMC11T001 模組完成初始化
  BMC11.begin(115200);          // 初始化與 BMC11T001 模組的串列通訊（實際鮑率 115200）
  Serial.begin(9600);           // 初始化與電腦端序列監控視窗的通訊，鮑率 9600
  initBMC11();                  // 初始化 BMC11T001（讀卡），進入 ISO14443A 模式
  initOled();                   // 初始化 OLED
  initnetwork();                // 連線 Wi-Fi 並列印網路資訊
  initBMK();                    // 初始化 16 鍵矩陣鍵盤與 I2C
  Serial.println("start");      // 初始化完成提示
}

/*
 函式：loop()
 功能：Arduino 主迴圈，反覆執行。
       1. 掃描鍵盤並處理按鍵事件。
       2. 若不在輸入模式，每 500ms 嘗試讀取 RFID 卡片並上傳雲端。
*/
void loop()
{ 
  BMKStart();          // 每圈都要掃鍵，才能抓到 0→1 邊緣
  // ★不要在這裡 delay(2000);

  if(!started){                          // 待機模式才讀卡
    static unsigned long lastTry = 0;    // 上次讀卡時間（static 保留跨圈值）
    if (millis() - lastTry >= 500){      // 每 500ms 嘗試一次
      lastTry = millis();
      if (!checkReadRFIDSuccess())       // 檢查是否成功讀取 RFID 卡片
      {
        return;                          // 讀取失敗則結束本圈 loop
      }
      else{
        String data = readRFIDUIDString();   // 取得 UID 字串
        //String hexdata=
        //if (data != NO_RESPONSE) {
          
          Serial.print("UID:");
          Serial.println(data);

          clearDisplay();
          display();
          printOled(data);               // OLED 顯示 "UID:xxxx"

          String ip = getIP();           // 取得目前 IP（區域變數，遮蔽全域 ip）
          String MAC = GetMAC();         // 取得模組 MAC（區域變數，遮蔽全域 MAC）
          SendtoClouding(data, ip, MAC); // 上傳 UID、IP、MAC 至雲端

        Serial.println("");
      }
    }

  }
}