/*****************************************************************
File:         readKeyValue.ino
Description:  Connect the IIC interface of BMK52T016 to Wire of Arduino
              and connect the INT interface to PIN2 at the same time. 
              When a button is pressed, Arduino will get the key status 
              via the I2C and then be displayed on the Serial monitor.
******************************************************************/
// 檔案說明：
// 將 BMK52T016 矩陣鍵盤的 I2C 介面接到 Arduino 的 Wire，並將 INT 腳接到 PIN2。
// 按下按鍵時，Arduino 會透過 I2C 取得按鍵狀態，並顯示在序列監控視窗。
#pragma once
#include "BMK52T016.h"
#include "AppState.h" 
#include "OledLib.h"

/*
==============================================================================
 檔案名稱：BMK52T016Lib.h
 功能說明：BMK52T016 4x4 矩陣鍵盤讀取與按鍵事件處理（含長按、短按、
           輸入模式切換、送出、刪除、逾時退出）

------------------------------------------------------------------------------
 一、整體運作流程解說
------------------------------------------------------------------------------
 本檔封裝 BMK52T016 鍵盤的讀取與「按鍵事件 → 動作」的對應邏輯。主程式
 在 setup() 呼叫 initBMK() 初始化鍵盤與 I2C，並在 loop() 反覆呼叫
 BMKStart() 掃描按鍵並處理事件。

 鍵盤為 4x4 矩陣，共有 16 個鍵，索引 0~15 對應 HEX_DIGITS 陣列：
   索引: 0  1  2  3  |  4  5  6  7  |  8  9 10 11  | 12 13 14 15
   字元: 1  2  3  A  |  4  5  6  B  |  7  8  9  C  |  *  0  #  D

 程式將其中四個鍵賦予特殊功能（其餘鍵作為十六進位輸入）：
   - C 鍵（索引 3）：長按 1 秒 → 進入輸入模式（started = true），
                     清畫面、顯示提示、重設輸入緩衝。
   - E 鍵（索引 11）：長按 1 秒 → 離開輸入模式（started = false），
                     清畫面、顯示 Exit 提示。
   - D 鍵（索引 7）：長按 1 秒 → 刪除最後一個字元；之後每 500ms
                     重複刪除（連續刪除）。
   - F 鍵（索引 15）：長按 1 秒 → 送出。若已滿 10 碼則呼叫 Submit()
                     上傳雲端；未滿則顯示「Need 10 digits」提示。

 其餘鍵（1~9、0、A、B、*、#）在輸入模式下按一下即附加到輸入緩衝；
 其中 *、#、A、B、C、D 被排除（不作為輸入）。

 運作流程：

 1. initBMK()
    - BMK52.begin()：初始化 BMK52T016 鍵盤模組。
    - Wire.begin()：啟動 I2C。

 2. BMKStart()（主迴圈每次呼叫）
    a. 讀取目前按鍵位元遮罩 nowMask = BMK52.readKeyValue()。
       若與上一拍 prevMask 不同，視為有活動，呼叫 touchActivity()。
    b. handleCLongStart(nowMask)：處理 C 鍵長按 → 進入輸入模式。
    c. 若 started == true，呼叫 handleELongExit(nowMask)：處理 E 鍵長按
       → 離開輸入模式。
    d. handleDLongDelete(nowMask)：處理 D 鍵長按 → 刪除（含連刪）。
    e. handleFLongOK(nowMask)：處理 F 鍵長按 → 送出。
    f. 計算新按下的鍵 newly = nowMask & ~prevMask，並排除 C/E/D/F
       四個特殊鍵。
    g. 若在輸入模式且有新按鍵，逐一比對索引，若字元不是 *、#、A、B、
       C、D，則呼叫 appendHexIndex() 附加到輸入緩衝並印出 Serial。
    h. 若 idleTimedOut(started) 為真（閒置超過 30 秒），呼叫 exitInput()
       離開輸入模式並顯示 Exit 提示。
    i. 更新 prevMask = nowMask，供下一拍比對。

 3. 長按偵測機制（每個特殊鍵各自一組狀態）
    - xxxPrevDown：上一拍是否按下。
    - xxxLongTriggered：本次長按是否已觸發（避免重複觸發）。
    - xxxDownAt：按下的時間戳。
    - 當按下且未觸發且 (now - downAt >= LONG_MS) 時觸發動作。
    - 放開後對應的 xxxPrevDown 更新為 false，下次按下重新計時。

 二、全域狀態變數
    - HEX_DIGITS[]：16 個鍵對應的字元。
    - prevMask：上一拍的按鍵位元遮罩，用於偵測「新按下」的鍵。
    - KEY_C_INDEX / KEY_E_INDEX / KEY_D_INDEX / KEY_F_INDEX：
      四個特殊鍵的索引（3 / 11 / 7 / 15）。
    - LONG_MS：長按門檻（1000ms）。
    - started：是否處於輸入模式（定義於 AppState.h）。
    - modeChangedAt：進入/離開輸入模式的時間戳，用於避免剛切換就誤觸發。
    - c/e/d/f 各自的 PrevDown / LongTriggered / DownAt 狀態。
    - fPressedWhileStarted：F 按下當下是否已在輸入模式。
    - now：目前 millis()（全域變數，於檔頭初始化一次）。

 三、注意事項
    - 短按 C/E/D/F 的處理目前都被註解掉（僅保留長按功能）；若需短按
      也作為一般輸入，可取消對應註解。
    - handleFLongOK() 內有 `if (!started) return;`，代表未進入輸入模式
      時 F 鍵完全無效（Exit 優先）。
    - handleFLongOK() 內 `(long)(now - modeChangedAt) >= 50` 是為避免
      剛進入輸入模式就立刻被 F 鍵送出，加了 50ms 的保護。
    - BMKStart() 中排除 *、#、A、B、C、D 的判斷寫在迴圈內，且用
      `return;` 直接離開函式（不是 continue），若同一拍有多個新鍵，
      遇到排除字元會直接結束本輪處理。實務上若要更嚴謹，可改為
      `continue;` 只跳過該鍵。
    - idleTimedOut() 與 touchActivity() 來自 OledLib.h。
    - Submit()、isReadyToSubmit()、showNeed10()、Deletedata()、
      appendHexIndex()、resetLine()、clearDisplay()、display()、
      showHint()、showExit() 皆來自 OledLib.h。
==============================================================================
*/

// 建立 BMK52T016 物件：INT 腳接 PIN2，使用 Wire（第一組 I2C）
BMK52T016     BMK52(2,&Wire);//intPin,Please comment out this line of code if you don't use Wire
//BMK52T016     BMK52(22,&Wire1);//Please uncomment out this line of code if you use Wire1 on BMduino
//BMK52T016     BMK52(25,&Wire2);//Please uncomment out this line of code if you use Wire2 on BMduino

// 16 個鍵對應的字元（4x4 矩陣，索引 0~15）
const char HEX_DIGITS[] = {'1','2','3','A',
  '4','5','6','B',
  '7','8','9','C',
  '*','0','#','D'};
//static char oledbuf[9] = {0};       // 最多 8 碼 + '\0'
//static uint8_t cursor = 0;          // 下一個要寫入的位置
static uint16_t prevMask = 0;       // 上一拍的按鍵位元遮罩

const uint8_t KEY_C_INDEX   = 3;      // 'C' 的索引（長按 = 開始）
const uint8_t KEY_E_INDEX   = 11;      // 'E' 的索引（長按 = 離開）
const uint8_t KEY_D_INDEX   = 7;      // 'D' 的索引（長按 = 刪除）
const uint8_t KEY_F_INDEX   = 15;     // 'F' 的索引（長按 = 送出）
const unsigned long LONG_MS = 1000;  // 長按多久算開始（1000ms）

//static bool started        = false;    // 是否已開始（定義於 AppState.h）
static bool cPrevDown      = false;    // C 前一拍是否按下
static bool cLongTriggered = false;    // C 本次長按是否已觸發
static unsigned long cDownAt = 0;      // C 被按下的時間戳

static bool ePrevDown=false;           // E 前一拍是否按下
static bool eLongTriggered=false;      // E 本次長按是否已觸發
static unsigned long eDownAt=0;        // E 被按下的時間戳

static bool dPrevDown=false;           // D 前一拍是否按下
static bool dLongTriggered=false;      // D 本次長按是否已觸發
static unsigned long dDownAt=0;        // D 被按下的時間戳

static bool fPrevDown=false;           // F 前一拍是否按下
static bool fLongTriggered=false;      // F 本次長按是否已觸發
static unsigned long fDownAt=0;        // F 被按下的時間戳
static bool fPressedWhileStarted = false;  // F 按下當下是否已在輸入模式
static unsigned long modeChangedAt = 0;    // 進入/離開輸入模式的時間戳
unsigned long now = millis();          // 目前時間（全域，於檔頭初始化一次）

/*
 函式：enterInput()
 功能：進入輸入模式（started=true），並記錄切換時間。
*/
inline void enterInput()  { started = true;  modeChangedAt = millis(); /* resetLine(); 或 render */ }

/*
 函式：exitInput()
 功能：離開輸入模式（started=false），並記錄切換時間。
*/
inline void exitInput()   { started = false; modeChangedAt = millis(); /* showHint(); 或 render */ }


// ---- 處理 C 長按 = 開始 ----
/*
 函式：handleCLongStart(mask)
 功能：偵測 C 鍵長按 1 秒，進入輸入模式。
 參數：mask — 目前按鍵位元遮罩
 流程：按下時記錄時間；持續按住達 LONG_MS 且未觸發過 → 進入輸入模式、
       清畫面、顯示提示、重設輸入緩衝。
*/
static inline void handleCLongStart(uint16_t mask) {
  bool cDown = (mask & (1u << KEY_C_INDEX)) != 0;   // C 是否按下
  unsigned long now = millis();

  if (cDown && !cPrevDown) {                 // 剛按下 C
    cDownAt = now;
    cLongTriggered = false;
  }
  if (cDown && !cLongTriggered && (now - cDownAt >=LONG_MS)) {
    started = true;                          // 進入「開始」
    clearDisplay();
    display();
    showHint();                     // 清空一行再開始（想保留就改成 renderLine()）
    resetLine(); 
    cLongTriggered = true;
    
  }
  // if (!cDown && cPrevDown) {                 // 剛放開 C
  //   if (!cLongTriggered) {
  //     // 短按：未開始則忽略；已開始才把 'C' 加入
  //     if (started) appendHexIndex('C');
  //   }
  // }
  cPrevDown = cDown;
}

/*
 函式：handleELongExit(mask)
 功能：偵測 E 鍵長按 1 秒，離開輸入模式。
 參數：mask — 目前按鍵位元遮罩
 流程：按下時記錄時間；持續按住達 LONG_MS 且未觸發過 → 離開輸入模式、
       清畫面、顯示 Exit 提示。
*/
static inline void handleELongExit(uint16_t mask) {
  bool eDown = (mask & (1u << KEY_E_INDEX)) != 0;   // E 是否按下
  unsigned long now = millis();

  if (eDown && !ePrevDown) { eDownAt = now; eLongTriggered = false; }
  if (eDown && !eLongTriggered && (now - eDownAt >= LONG_MS)) {
    started = false;           // 離開可輸入狀態
    // 離開時是否清空畫面：預設「不清空」，僅顯示提示
    clearDisplay();
    display();
    exitInput();
    showExit();                // 例如顯示 "exit"
    eLongTriggered = true;
  }
  // if (!eDown && ePrevDown) {   // 放開 E
  //   if (!eLongTriggered) {
  //     // 短按 E：若在 started==true 時要當作一般輸入就保留；不需要就註解
  //     if (started) appendHexIndex('E');
  //   }
  // }
  ePrevDown = eDown;
}

/*
 函式：handleDLongDelete(mask)
 功能：偵測 D 鍵長按 1 秒，刪除最後一個字元；之後每 500ms 重複刪除。
 參數：mask — 目前按鍵位元遮罩
 流程：按下時記錄時間；達 LONG_MS 首次觸發刪除；之後每 REPEAT_MS
       （500ms）再刪一次，直到放開。
*/
static inline void handleDLongDelete(uint16_t mask) {
  const unsigned long REPEAT_MS = 500;   // 連刪間隔

  bool dDown = (mask & (1u << KEY_D_INDEX)) != 0;   // D 是否按下
  static unsigned long lastRepeatAt = 0;            // 上次連刪時間
  unsigned long now = millis();

  if (dDown && !dPrevDown) {            // 剛按下
    dDownAt = now;
    dLongTriggered = false;
    lastRepeatAt = 0;
  }

  if (dDown) {
    if (!dLongTriggered && (now - dDownAt >= LONG_MS)) {
      // 第一次觸發
      clearDisplay();
      display();
      Deletedata(started);
      dLongTriggered = true;
      lastRepeatAt = now;
    } else if (dLongTriggered && (now - lastRepeatAt >= REPEAT_MS)) {
      // 之後每 REPEAT_MS 刪一次
      clearDisplay();
      display();
      Deletedata(started);
      lastRepeatAt = now;
    }
  }

  // if (!dDown && dPrevDown) {            // 放開
  //   if (!dLongTriggered) {
  //     if (started) appendHexIndex('D');  // 短按當一般輸入
  //   }
  // }

  dPrevDown = dDown;
}

// ---- 處理 F 長按 = 送出 ----
/*
 函式：handleFLongOK(mask)
 功能：偵測 F 鍵長按 1 秒，送出目前輸入。
 參數：mask — 目前按鍵位元遮罩
 流程：按下時記錄時間與當下是否在輸入模式；達 LONG_MS 且未觸發過，
       若已滿 10 碼則 Submit()，否則顯示「Need 10 digits」。
       未在輸入模式時直接忽略（Exit 優先）。
*/
static inline void handleFLongOK(uint16_t mask) {
  bool fDown = (mask & (1u << KEY_F_INDEX)) != 0;   // F 是否按下
  unsigned long now = millis();

  if (fDown && !fPrevDown) {                 // 剛按下 F
    fDownAt = now;
    fLongTriggered = false;
    fPressedWhileStarted = started;   // 記錄按下當下是否在輸入模式
  }
  // 若此刻已不在輸入模式，直接忽略（Exit 優先）
  if (!started) { 
    fPrevDown = fDown; 
    return; 
  }
  if (fDown && !fLongTriggered && (now - fDownAt >= LONG_MS)) {
    if (fPressedWhileStarted && (long)(now - modeChangedAt) >= 50) {
    // ★ 長按達門檻：只有集滿 10 碼才送出，否則提示不足
        if (isReadyToSubmit(started)){//有10碼
          Submit();//送出資料
        } 
        else{
          showNeed10();//顯示不足 10 碼
        }  
    }                 
    fLongTriggered = true;
  }
  // if (!fDown && fPrevDown) {                 // 剛放開 F
  //   if (!fLongTriggered && started) {
  //     // 短按：未開始則忽略；已開始才把 'F' 加入
  //     if (started) appendHexIndex('F');
  //   }
  // }
  fPrevDown = fDown;
}

/*
 函式：initBMK()
 功能：初始化 BMK52T016 鍵盤與 I2C。
*/
void initBMK() 
{
    BMK52.begin();
    Wire.begin();
    //initOled();
    //Serial.println("BMD31M090 0.96\" OLED Module Sketch");
    //Serial.begin(115200);
    //Serial.println("BMD31M090 0.96\" OLED Module Sketch");
}

/*
 函式：BMKStart()
 功能：主迴圈每次呼叫，讀取鍵盤並處理所有按鍵事件。
 流程：
   1. 讀取目前按鍵遮罩 nowMask，與 prevMask 不同視為有活動。
   2. 依序處理 C 長按（開始）、E 長按（離開，僅在 started 時）、
      D 長按（刪除）、F 長按（送出）。
   3. 計算新按下的鍵 newly，排除 C/E/D/F，若在輸入模式且字元不在
      排除清單（*、#、A、B、C、D）則附加到輸入緩衝。
   4. 閒置逾時（30 秒）則離開輸入模式並顯示 Exit。
   5. 更新 prevMask。
*/
void BMKStart(){
  uint16_t nowMask = BMK52.readKeyValue();
      if (nowMask != prevMask) touchActivity();   // ★ 任一變化都視為活動
      // 先處理「長按 C = 開始」
      handleCLongStart(nowMask);
      if(started==true){
        handleELongExit(nowMask);//離開輸入狀態
      }
      handleDLongDelete(nowMask);//刪除一格
      handleFLongOK(nowMask);//送出資料

      uint16_t newly   = nowMask & ~prevMask;   // 本拍新按下的鍵
      newly &= ~(1u << KEY_C_INDEX  | (1u << KEY_E_INDEX)| (1u << KEY_D_INDEX)| (1u << KEY_F_INDEX));  // 排除 C/E/D/F
      if(started && newly){
        for (uint8_t i = 0; i < 16; i++) {
          if (newly & (1u << i)) {
            // i: 0..15 -> 螢幕顯示 '0'..'9','A'..'F'
            //clearDisplay();
            if(HEX_DIGITS[i]=='*'||HEX_DIGITS[i]=='#'||HEX_DIGITS[i]=='A'||HEX_DIGITS[i]=='B'||HEX_DIGITS[i]=='C'||HEX_DIGITS[i]=='D'){
              return;   // 注意：這裡是 return，不是 continue，會直接結束本輪
            }
            appendHexIndex(HEX_DIGITS[i]);
            //display();
            Serial.print("Key:"); Serial.println(HEX_DIGITS[i]);
            //delay(500);
          }
        }
      }
      // ★ 30 秒無操作自動退出
      if (idleTimedOut(started)) {
        exitInput();               // 你原本的退出函式：started=false; modeChangedAt=millis();
        showExit();  // 或 showHint(); 視你的 UI 喜好
        // 不重置 oledbuf → 畫面會保留；想清空就 resetLine();
      }
      prevMask = nowMask;
}