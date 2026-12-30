/*******************************************************************************
 * 檔案名稱：RelayLib.h
 * 功能說明：BMP75M131 繼電器模組控制函式庫標頭檔（含水泵高階控制 API）
 * 
 * ============================================================================
 * 【整體程式運作解說】
 * ============================================================================
 * 本程式為 Arduino C 語言撰寫的繼電器控制函式庫標頭檔，主要用途如下：
 *
 * 1. 功能概述：
 *    本程式透過 I2C 介面控制 BMP75M131 繼電器模組，提供單一繼電器開關、
 *    全體繼電器開關、狀態查詢等低階 API，並封裝一組高階 API
 *    setWaterPump() 供主程式直接控制抽水馬達（澆水）的開關。
 *
 * 2. 硬體與通訊介面：
 *    - 繼電器模組：BMP75M131，透過 I2C 介面控制。
 *    - 使用 Wire1（I2C 第二通道）作為通訊介面，符合 BMduino 板常見配置；
 *      若使用 Wire 或 Wire2，可切換建構子參數（程式中已以註解保留替代寫法）。
 *
 * 3. 程式結構：
 *    - 函式庫引入：引入 BMP75M131.h。
 *    - 物件建立：建立 myRelay 物件（BMP75M131 類別），指定 I2C 通道。
 *    - 常數定義：RelayON(1)、RelayOFF(0)，定義繼電器開關狀態值。
 *    - 全域變數：MaxRelay（模組繼電器數量）、relayStatus（單一狀態）、
 *      Relaystatus[9]（所有繼電器狀態陣列）。
 *    - 函式原型宣告：initRealy、TurnonRelay、TurnoffRelay、TurnonAllRelay、
 *      TurnoffAllRelay、GetAllRelayStatus、RelayStatus、setWaterPump。
 *    - 函式實作：各控制與查詢函式的實作。
 *
 * 4. 運作流程：
 *    (1) 初始化階段：主程式呼叫 initRealy()：
 *        - 呼叫 myRelay.begin() 啟動 I2C 通訊與模組初始化。
 *        - 呼叫 myRelay.getNumber() 取得連接的繼電器數量存入 MaxRelay。
 *        - 透過 Serial 印出偵測到的繼電器數量。
 *    (2) 單一繼電器控制：
 *        - TurnonRelay(rno)：開啟第 rno 個繼電器並印出提示。
 *        - TurnoffRelay(rno)：關閉第 rno 個繼電器並印出提示。
 *    (3) 全體繼電器控制：
 *        - TurnonAllRelay()：開啟所有繼電器。
 *        - TurnoffAllRelay()：關閉所有繼電器。
 *    (4) 狀態查詢：
 *        - GetAllRelayStatus()：將所有繼電器狀態讀入 Relaystatus 陣列。
 *        - RelayStatus(nn)：回傳第 nn 個繼電器的狀態（ON/OFF）。
 *    (5) 高階水泵控制：
 *        - setWaterPump(enable)：依 enable 值控制水泵開關。
 *          enable = true  → 呼叫 TurnoffRelay(0)（見下方注意事項）。
 *          enable = false → 呼叫 TurnonRelay(0)（見下方注意事項）。
 *          並印出水泵狀態訊息。
 *
 * 5. 注意事項：
 *    - setWaterPump() 的開關邏輯與 RelayON/RelayOFF 定義相反：enable=true
 *      時呼叫 TurnoffRelay(0)（關閉繼電器），enable=false 時呼叫
 *      TurnonRelay(0)（開啟繼電器）。此設計推測是因繼電器採「低電位觸發」
 *      或硬體接線為常閉（NC）所致，使用時需依實際硬體接線確認邏輯是否正確。
 *    - setWaterPump() 中兩分支的 Serial 輸出皆為 enable ? "ON" : "OFF"，
 *      在 else 分支（enable=false）時會印出 "OFF"，訊息與實際動作一致，
 *      但兩處三元運算式重複，可簡化為單一運算式。
 *    - 函式名稱 initRealy 拼字為「Realy」而非「Relay」，為主程式與本檔
 *      一致的命名（雖為拼字錯誤但不影響編譯，因兩處一致）。
 *    - Relaystatus 陣列大小為 9，但 BMP75M131 模組依型號可能支援達 16 顆
 *      繼電器；若使用超過 9 顆的模組，需自行擴大陣列大小以避免溢位。
 *    - 本檔將函式實作直接放在標頭檔中，若被多個原始檔引入可能造成重複定義，
 *      實務上建議將實作移至單一 .cpp 檔，或確保僅被單一 .ino 引入。
 *    - relayStatus 全域變數宣告但本檔未實際使用，推測為預留或除錯用途。
 *    - myRelay 物件建立語句位於標頭檔中，若本檔被多處引入會造成物件重複
 *      定義，建議移至單一 .cpp 檔或主程式檔中。
 * ============================================================================
 *******************************************************************************/

#include <BMP75M131.h> // 引入 BMP75M131 繼電器模組的函式庫，支援 I2C 介面控制

// BMP75M131 myRelay(&Wire);  // 若使用 Wire (默認 I2C 通道) 作為通訊接口，請取消註解此行
BMP75M131 myRelay(&Wire1);   // 使用 Wire1 (I2C 第二通道) 作為通訊接口（BMduino 上通常使用 Wire1）
 // BMP75M131 myRelay(&Wire2); // 若使用 Wire2 作為通訊接口，請取消註解此行
//-------------------------------------------------------------
#define RelayON   1   // 定義繼電器開啟狀態為 1（開啟繼電器的狀態值）
#define RelayOFF  0   // 定義繼電器關閉狀態為 0（關閉繼電器的狀態值）

uint8_t MaxRelay = 0;        // 儲存目前偵測到的繼電器模組數量（由 getNumber() 取得）
uint8_t relayStatus;         // 儲存單一繼電器的狀態（ON / OFF，本檔宣告但未實際使用）
uint8_t Relaystatus[9];      // 儲存所有繼電器的狀態（陣列最多支援 9 個繼電器，依模組支援可達 16 顆）
//-------------------------------------------------------------
// 函式前置宣告 (Function Prototype)
void initRealy();             // 初始化繼電器模組（啟動 I2C、取得繼電器數量）
void TurnonRelay(int rno);    // 開啟第 rno 個繼電器
void TurnoffRelay(int rno);   // 關閉第 rno 個繼電器
void TurnonAllRelay();        // 開啟所有繼電器
void TurnoffAllRelay();       // 關閉所有繼電器
void GetAllRelayStatus();     // 取得所有繼電器狀態（讀入 Relaystatus 陣列）
int RelayStatus(int nn);      // 取得第 nn 個繼電器的狀態（回傳 ON/OFF）
void setWaterPump(bool enable) ;// 高階 API：控制水泵（澆水） true = 開泵；false = 關泵
//-------------------------------------------------------------

//-------------------------------------------------------------
// 初始化繼電器模組
//-------------------------------------------------------------
void initRealy()
{
  myRelay.begin();  // 初始化 BMP75M131 繼電器模組，啟動 I2C 通訊
  MaxRelay = myRelay.getNumber(); // 取得目前連接的繼電器數量（存入 MaxRelay）
  Serial.print("Total Relay Amount is :(");
  Serial.print(MaxRelay);
  Serial.print(")\n"); // 輸出偵測到的繼電器數量（供除錯確認模組連接正常）
}

//-------------------------------------------------------------
// 開啟第 n 個繼電器
//-------------------------------------------------------------
void TurnonRelay(int rno)
{
  myRelay.setRelaySwitch(rno, RelayON); // 控制第 rno 個繼電器打開（寫入 RelayON 狀態）
  Serial.print("Relay(");
  Serial.print(rno);
  Serial.print("): is on\n"); // 輸出提示資訊（第 rno 個繼電器已開啟）
}

//-------------------------------------------------------------
// 關閉第 n 個繼電器
//-------------------------------------------------------------
void TurnoffRelay(int rno)
{
  myRelay.setRelaySwitch(rno, RelayOFF); // 控制第 rno 個繼電器關閉（寫入 RelayOFF 狀態）
  Serial.print("Relay(");
  Serial.print(rno);
  Serial.print("): is off\n"); // 輸出提示資訊（第 rno 個繼電器已關閉）
}

//-------------------------------------------------------------
// 開啟所有繼電器
//-------------------------------------------------------------
void TurnonAllRelay()
{
  myRelay.setAllRelay(RelayON); // 將所有繼電器設定為開啟（一次寫入全部繼電器狀態）
}

//-------------------------------------------------------------
// 關閉所有繼電器
//-------------------------------------------------------------
void TurnoffAllRelay()
{
  myRelay.setAllRelay(RelayOFF); // 將所有繼電器設定為關閉（一次寫入全部繼電器狀態）
}

//-------------------------------------------------------------
// 取得所有繼電器狀態
//-------------------------------------------------------------
void GetAllRelayStatus()
{
  myRelay.getAllRelayStatus(Relaystatus); // 將所有繼電器狀態讀取到 Relaystatus 陣列中
  // 說明：Relaystatus 為全域陣列，讀取後可逐一檢視各繼電器狀態
}

//-------------------------------------------------------------
// 取得第 nn 個繼電器狀態
//-------------------------------------------------------------
int RelayStatus(int nn)
{
  return (int)myRelay.getRelayStatus((uint8_t)nn); // 回傳第 nn 個繼電器狀態 (ON / OFF)
  // 說明：getRelayStatus 回傳 uint8_t，此處轉型為 int 後回傳
}

// --------------------------------------------------
// 高階 API：控制水泵（澆水）
// true = 開泵；false = 關泵
// --------------------------------------------------
void setWaterPump(bool enable)
{
  if (enable)  // 若要開啟水泵（enable = true）
  {
    TurnoffRelay(0);//開啟relay
    // 注意：此處呼叫 TurnoffRelay(0) 關閉繼電器，推測因硬體為低電位觸發
    // 或常閉接線，關閉繼電器反而使水泵通電；需依實際接線確認
    Serial.print("[Relay] Water pump ");
    Serial.println(enable ? "ON" : "OFF"); // 印出水泵狀態（enable 為 true 故印 ON）
  }
  else  // 若要關閉水泵（enable = false）
  {
    TurnonRelay(0);//開啟relay
    // 注意：此處呼叫 TurnonRelay(0) 開啟繼電器，與上方邏輯相反
    // （原註解「開啟relay」與實際動作相符，但與 enable=false 語意相反）
    Serial.print("[Relay] Water pump ");
    Serial.println(enable ? "ON" : "OFF"); // 印出水泵狀態（enable 為 false 故印 OFF）
  }
    


}