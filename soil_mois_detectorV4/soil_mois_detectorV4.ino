/*******************************************************************************
 * 檔案名稱：soil_mois_detectorV4.ino
 * 功能說明：土壤濕度偵測、自動澆水控制與雙雲端上傳主程式（Arduino C）
 * 
 * ============================================================================
 * 【整體程式運作解說】
 * ============================================================================
 * 本程式為 Arduino 主程式（.ino 檔），以 BMduino 開發板為平台，
 * 整合土壤濕度感測、OLED 顯示、Wi-Fi 連線、自動澆水控制與雙雲端上傳等功能，
 * 實現「定時量測 → OLED 顯示 → 自動補水 → HTTP 上傳自建雲端 → 上傳 ThingSpeak」
 * 的自動化流程。
 *
 * 1. 硬體與通訊介面：
 *    - Serial  (9600)  ：主序列埠，用於除錯訊息輸出。
 *    - Serial1 (115200)：BCOM1，連接土壤濕度感測模組。
 *    - Serial2 (9600)  ：BCOM2，連接 BMC81M001 Wi-Fi 模組。
 *    - OLED 顯示器     ：透過 OledLib 控制，顯示 LOGO、網路資訊與感測值。
 *    - 繼電器／抽水馬達：透過 relayLib 的 setWaterPump() 控制澆水開關。
 *
 * 2. 引入的模組／函式庫：
 *    - TCP.h           ：Wi-Fi 模組控制（連線、MAC/SSID/IP 查詢等）。
 *    - clouding.h      ：自建雲端上傳封裝（HTTP GET 上傳感測資料）。
 *    - OledLib.h       ：OLED 顯示模組控制。
 *    - relayLib.h      ：繼電器控制模組（setWaterPump）。
 *    - SoilLib.h       ：土壤濕度感測模組（讀取溫度與濕度）。
 *    - thingspeakLib.h ：ThingSpeak 雲端上傳封裝（SendToThingSpeak）。
 *    - String.h        ：Arduino 內建字串類別。
 *
 * 3. 程式結構：
 *    - 自訂函式宣告：initSensor()、initAll()、INITtWIFI()、ReadSoilData()、
 *      SendtoClouding()，以及 OLED 顯示輔助函式（showDeviceonOled 等）。
 *    - 全域變數：SSIDData、IPData（網路資訊）、waterctl（補水狀態旗標）。
 *    - setup()：開機初始化流程。
 *    - loop() ：主迴圈，定時量測、自動澆水、雙雲端上傳。
 *    - 各函式實作：初始化、Wi-Fi 連線、感測讀取與顯示。
 *
 * 4. 運作流程：
 *    【setup() 開機初始化階段】
 *    (1) 呼叫 initAll()：
 *        - 啟動 Serial(9600)、Serial1(115200)、Serial2(9600)。
 *        - 呼叫 initSensor()：初始化 OLED、繼電器、土壤感測器，
 *          並延遲 2000ms 等待顯示器穩定。
 *    (2) 延遲 200ms 讓硬體穩定。
 *    (3) 呼叫 INITtWIFI()：
 *        - 呼叫 initWiFi() 連線至指定 AP。
 *        - 依序取得並印出 SSID、IP、MAC，存入 SSIDData、IPData、MacData。
 *    (4) 顯示開機歡迎畫面：
 *        - 清除 OLED，繪製 BestModule LOGO（128x64 全螢幕）。
 *        - 停留 3000ms 後清除畫面。
 *    (5) 顯示網路基本資訊：
 *        - 第 0 列顯示 MAC（作為裝置 ID）。
 *        - 第 2 列顯示 IP。
 *    (6) 印出提示訊息，準備進入主迴圈。
 *
 *    【loop() 主迴圈階段】（每輪約 34 秒）
 *    (1) 呼叫 ReadSoilData()：
 *        - 讀取土壤溫度 temp 與濕度 hum。
 *        - 透過 Serial 印出溫度與濕度。
 *        - 依濕度判斷狀態：hum < 15 顯示「Water On」，否則「Water Off」。
 *        - 清除 OLED，依序顯示標題、溫度、濕度、狀態。
 *    (2) 自動澆水控制：
 *        - 再次讀取濕度 mois = readMoisture()。
 *        - 以 while (mois < 15) 迴圈持續開啟抽水馬達（setWaterPump(true)）
 *          並重新讀取濕度，直到濕度達到 15% 以上才跳出迴圈。
 *        - 跳出迴圈後關閉抽水馬達（setWaterPump(false)）。
 *        - 注意：此 while 迴圈為阻塞式設計，若感測器異常或濕度始終不足，
 *          程式將停留在迴圈中無法執行後續上傳與延遲。
 *    (3) 上傳自建雲端：
 *        - 呼叫 SendtoClouding(hum, temp) 將濕度與溫度上傳至自建伺服器
 *          （詳見 clouding.h，需對應帶兩參數的實作版本）。
 *    (4) 延遲 2000ms，等待自建雲端上傳完成。
 *    (5) 上傳 ThingSpeak：
 *        - 呼叫 SendToThingSpeak(hum, temp) 將濕度與溫度上傳至 ThingSpeak。
 *    (6) 延遲 30000ms（30 秒），形成定時量測週期，之後重複上述流程。
 *
 * 5. 注意事項：
 *    - 本程式依賴 TCP.h、clouding.h、thingspeakLib.h 等自訂標頭檔，需確保
 *      這些檔案存在且內容正確（特別是 Wifi 物件、MacData、hum、temp、
 *      mois 等全域變數的定義）。
 *    - temp、hum、mois 變數未在本檔宣告，推測定義於 SoilLib.h 或相關標頭檔中。
 *    - MacData 變數未在本檔宣告，推測定義於 TCP.h 或 clouding.h 中。
 *    - SendtoClouding() 在本檔以 SendtoClouding(hum, temp) 兩參數呼叫，
 *      但 clouding.h 中的原型宣告與實作皆為單一 int 參數版本，
 *      兩者參數數量不一致，編譯將失敗；需同步修改 clouding.h 的
 *      函式原型與實作，使其接受 (int mois, int temp) 或對應型別。
 *    - 本檔宣告 void SendtoClouding();（無參數），與實際呼叫的兩參數版本
 *      不一致，建議修正宣告為 void SendtoClouding(int mois, int temp);。
 *    - waterctl 全域變數已宣告但本檔未實際使用（澆水狀態由 while 迴圈
 *      直接控制），推測為預留或除錯用途。
 *    - 自動澆水 while 迴圈為阻塞式設計，且未設定逾時或最大執行時間，
 *      實務上建議加入逾時保護（如最多執行 N 秒）以避免程式卡死。
 *    - initRealy() 拼字推測為 initRelay() 之誤植，需確認 relayLib.h 中
 *      實際函式名稱。
 *    - OLED 顯示輔助函式（showDeviceonOled 等）僅宣告未在本檔實作，
 *      推測實作於 OledLib.h 中。
 * ============================================================================
 *******************************************************************************/

/********************* 模組／函式庫引用 *************************/
#include "TCP.h"        // Wi-Fi 模組控制（內含連線、HTTP GET）
#include "clouding.h"   // 雲端上傳（HTTP 上傳函式封裝）
#include "OledLib.h"    // OLED 顯示模組
#include "relayLib.h"    // 繼電器控制模組
#include "SoilLib.h"       // 土壤濕度感測模組
#include "thingspeakLib.h"       // ThingSpeak 雲端上傳（HTTP 上傳函式封裝）
#include <String.h>  // Arduino 內建字串類別（動態字串處理）

/********************* 自訂函式宣告 *************************/
void initSensor();    // 初始化 OLED 等感測模組
void initAll();       // 系統初始化
void INITtWIFI();     // 初始化 Wi-Fi 並顯示 SSID/IP/MAC
void ReadSoilData();  // 讀取土壤資料並顯示
void SendtoClouding();// 上傳到雲端（已在 clouding.h 中定義）
// 注意：此處宣告為無參數版本，與 clouding.h 中帶 int 參數的實作不一致，
// 且 loop() 中實際以兩參數 SendtoClouding(hum, temp) 呼叫

// ── OLED 顯示輔助：把指定字串印在指定列(row) ──
//   row：第幾列（由各自 OledLib 的列高而定，常見 0~7）
//   ss ：要顯示的字串
void showDeviceonOled(String ss, int row);  // 顯示「Device ID」
void showTitleonOled(String ss, int row);   // 顯示抬頭／任意標題
void showIPonOled(String ss, int row);      // 顯示 IP Address
void showMACeonOled(String ss, int row);    // 顯示 MAC Address
void showSSIDeonOled(String ss, int row);   // 顯示 Wi-Fi SSID

/********************* 全域變數（與網路相關） *************************/
String SSIDData, IPData;  // SSIDData：儲存目前連線的 AP 名稱；IPData：儲存本機 IP 位址
boolean waterctl = false ;  //是否補水（澆水狀態旗標，本檔宣告但未實際使用）


/********************* Arduino 生命週期：setup() *************************/
void setup()
{ 

  initAll();        // 1) 啟動序列埠、初始化感測/顯示等（詳見 initAll 實作）
  delay(200);       // 小延遲，讓硬體穩定（電壓/時鐘就緒）
  INITtWIFI();      // 2) 啟動 Wi-Fi、取得 SSID/IP/MAC 等資訊

  // ── 開機歡迎畫面（OLED 顯示廠牌 LOGO） ──
  clearScreen();                            // 清除 OLED 畫面
  drawPicture(0, 0, BestModule_LOGO, 128, 64); // 顯示 LOGO（全螢幕 128x64，左上角座標 0,0）
  delay(3000);                              // LOGO 停留 3 秒
  clearScreen();                            // 再清一次，準備顯示狀態資訊

  // ── 顯示網路基本資訊 ──
  showTitleonOled(MacData, 0);  // 第 0 列：顯示裝置 MAC（可當裝置 ID）
  showIPonOled(IPData, 2);      // 第 2 列：顯示本機 IP（便於除錯/辨識）
  delay(3000); 
  Serial.println("Check whether the soil sensor is connected...");
  // 印出提示訊息，表示準備檢查土壤感測器連線狀態

}

/********************* Arduino 生命週期：loop() *************************/
void loop()
{
  ReadSoilData();        // 讀取土壤溫度與濕度，並顯示於 OLED 與序列埠
  SendtoClouding(hum,temp);   // 每次量測後自動上傳（將濕度 hum 與溫度 temp 送至自建雲端）
  delay(2000);           // 延遲 2000ms（2 秒），等待 SendtoClouding(hum,temp) 完成
  SendToThingSpeak(hum, temp);// 上傳到 ThingSpeak（將濕度與溫度送至 ThingSpeak 平台）  
  mois = readMoisture(); // 再次讀取濕度值存入 mois，作為自動澆水判斷依據
  while (mois < 15)      // 當濕度低於 15% 時，持續進行補水
  {
    setWaterPump(true);   // 開啟澆水（啟動抽水馬達／繼電器）
    mois = readMoisture(); // 重新讀取濕度，確認是否已達標
  }
  setWaterPump(false);   // 濕度已達標或 originally 不需澆水，關閉澆水（停止抽水馬達）

  delay(30000);           // 延遲 30000 ms（30 秒），形成定時量測週期
}
/********************* 讀取土壤濕度並顯示 *************************/
void ReadSoilData() {
  temp = readTemperature();  // 取得土壤溫度（temp 為全域變數，定義於 SoilLib.h）
  hum  = readMoisture();     // 取得土壤濕度（hum 為全域變數，定義於 SoilLib.h）

  Serial.print("Temperature: ");
  Serial.print(temp);        // 印出溫度值
  Serial.print(" °C, Moisture: ");
  Serial.print(hum);         // 印出濕度值
  Serial.println(" %");

  String state = (hum < 15) ? "Water On" : "Water Off";
  // 以三元運算子判斷狀態：濕度低於 15% 顯示「Water On」，否則顯示「Water Off」
  Serial.println("狀態：" + state);  // 印出狀態訊息

  // ── 顯示於 OLED ──
  clearScreen();                        // 清除 OLED 畫面
  showTitleonOled("Soil Data", 0);      // 第 0 列：顯示標題「Soil Data」
  showIPonOled("T: " + String(temp) + "C", 2);   // 第 2 列：顯示溫度
  showMACeonOled("H: " + String(hum) + "%", 4);  // 第 4 列：顯示濕度
  showSSIDeonOled(state, 6);            // 第 6 列：顯示澆水狀態
  
}

/********************* 系統初始化相關 *************************/
// 初始化感測/周邊（此處先做 OLED；如未來加入蜂鳴器/繼電器也可放這）
void initSensor()
{
  initOled();   // 初始化 OLED 控制器（I2C/SPI、字型、座標系統等）
  initRealy();             // 初始化繼電器模組（原文 initRealy 應為 initRelay 之誤植）
  initSoil();  // 初始化土壤感測器
  Serial.println("Soil sensor initialized.");
  delay(1000);  // 等待顯示器電源穩定與初始化完成
}

// 初始化整體系統（必做：序列埠、周邊）
void initAll()
{
  Serial.begin(9600);    // 主序列埠除錯（9600 bps）
  initSensor();       // 先把顯示器就緒，後續印狀態/錯誤訊息較方便
}

// 初始化 Wi-Fi（連線、讀取基本資料）
void INITtWIFI()
{
  initWiFi();   // 由 TCP.h 封裝的 Wi-Fi 初始化／連線流程
  Serial.println();
  Serial.println("---wifi access point----");

  // 取得目前連線的 AP 名稱（SSID）
  SSIDData = GetSSID();
  Serial.println(SSIDData);

  // 取得本機 IP（用於同網段除錯、Web 連線、MQTT 鑒別等）
  Serial.println("---Show IP Address----");
  IPData = GetIP();
  Serial.println(IPData);

  // 取得本機 MAC（通常當作裝置唯一 ID，上雲或資料庫主鍵很常用）
  MacData = GetMAC();
  Serial.println("---MAC Address----");
  Serial.println(MacData);
}