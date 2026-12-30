/*******************************************************************************
 * 檔案名稱：thingspeakLib.h
 * 功能說明：將土壤感測資料透過 HTTP GET 上傳至 ThingSpeak 雲端平台的函式庫標頭檔
 * 
 * ============================================================================
 * 【整體程式運作解說】
 * ============================================================================
 * 本程式為 Arduino C 語言撰寫的 ThingSpeak 雲端上傳函式庫標頭檔，主要用途如下：
 *
 * 1. 功能概述：
 *    本程式負責將裝置端感測到的資料（土壤濕度與溫度）透過 WiFi 模組，
 *    以 HTTP GET 協定送至 ThingSpeak 雲端平台的 Channel 更新 API，
 *    完成資料上傳，並將伺服器回應字串印出供除錯觀察。
 *
 * 2. ThingSpeak API 格式：
 *    實際送出的 HTTP GET 請求網址格式如下：
 *    http://api.thingspeak.com/update?api_key=XXXXX&field1=濕度&field2=溫度
 *    其中：
 *    - api_key：ThingSpeak Channel 的 Write API Key（寫入金鑰）。
 *    - field1 ：Channel 的第 1 欄位，本程式對應土壤濕度（moisture）。
 *    - field2 ：Channel 的第 2 欄位，本程式對應土壤溫度（temperature）。
 *
 * 3. 程式結構：
 *    - 全域變數區：宣告 apiKey（Write Key 字串）。
 *    - 函式原型宣告：SendToThingSpeak(int moisture, int temperature)。
 *    - 函式實作：組裝 URL、依 WiFi 狀態決定是否重新連線、執行 HTTP GET、
 *      印出伺服器回應。
 *
 * 4. 運作流程（SendToThingSpeak 函式）：
 *    (1) 定義 ThingSpeak 伺服器位址 TSserver 與埠號 TSport（80）。
 *    (2) 宣告區域變數 apiKey（Write Key）與字元緩衝區 tsbuf[200]。
 *    (3) 使用 sprintf() 將 API 格式字串與參數（apiKey、moisture、temperature）
 *        合併，產生完整的 URL 查詢參數字串 tsbuf。
 *    (4) 將 C 字元陣列轉為 String 物件 ts_url，並透過 Serial 印出供除錯。
 *    (5) 以 Wifi.getStatus() 檢查 WiFi 連線狀態：
 *        - 若已連線：直接進行 HTTP GET 上傳。
 *        - 若未連線：先呼叫 initWiFi() 重新初始化並連線 WiFi，
 *          再以 GetMAC() 取得 MAC 位址並印出，之後進行 HTTP GET 上傳。
 *    (6) HTTP GET 上傳步驟（兩種路徑相同）：
 *        - Wifi.http_begin(TSserver, TSport, ts_url)：開始 HTTP GET。
 *        - Wifi.http_get()：執行 HTTP GET 動作。
 *        - Wifi.http_getString()：取得伺服器回傳字串並存入 resp。
 *        - 透過 Serial 印出回應字串供除錯。
 *        - Wifi.http_end()：結束此次 HTTP GET 連線。
 *
 * 5. 注意事項：
 *    - 本檔依賴 TCP.h 中定義的 Wifi 物件、initWiFi()、GetMAC()、MacData 等，
 *      使用前需先引入相關標頭檔。
 *    - apiKey 在檔頭全域區與函式內區域各宣告一次（同名但作用域不同），
 *      函式內會遮蔽全域變數；若要統一管理金鑰，建議僅保留一處宣告。
 *    - ThingSpeak 免費版對更新頻率有限制（一般為每 15 秒一次），
 *      上傳間隔過短可能被拒絕，需注意呼叫頻率。
 *    - tsbuf[200] 為固定大小，若 API Key 或參數過長可能造成緩衝區溢位，
 *      實務上可改用 snprintf 限制寫入長度。
 *    - 本函式未判斷伺服器回應是否成功（ThingSpeak 成功時回傳寫入筆數編號，
 *      失敗時回傳 0），僅印出回應供人工觀察；若需自動判斷成功與否，
 *      可檢查 resp 是否為 "0"。
 *    - 與 clouding.h 相同，本檔將函式實作直接放在標頭檔中，若被多個
 *      原始檔引入可能造成重複定義，實務上建議將實作移至單一 .cpp 檔。
 * ============================================================================
 *******************************************************************************/

//------全域變數區--------------------------
String apiKey = "I9H10F0CLEPC9BQ2";              // 你的 WRITE KEY（ThingSpeak Channel 的寫入金鑰）
// 注意：此全域 apiKey 與函式內的區域 apiKey 同名，函式內會遮蔽此全域變數

void SendToThingSpeak(int moisture, int temperature) ; // 宣告傳送感測資料到雲端伺服器
// 參數說明：moisture = 土壤濕度值；temperature = 土壤溫度值


// 實作：傳送感測資料到雲端伺服器
void SendToThingSpeak(int moisture, int temperature)
{
  String TSserver = "http://api.thingspeak.com";   // 主機（ThingSpeak API 伺服器位址）
  int TSport = 80;                                 // ThingSpeak 只用 80（HTTP 標準埠）
  
  String apiKey = "I9H10F0CLEPC9BQ2";              // 你的 WRITE KEY（區域變數，遮蔽全域 apiKey）
  char tsbuf[200];                                 // C 字元緩衝區，供 sprintf 格式化 URL 使用（最大 200 字元）

  // 用 sprintf 組 URL
  // /update?api_key=XXXXX&field1=數值
  // field2
  sprintf(tsbuf, "/update?api_key=%s&field1=%d&field2=%d", apiKey.c_str(), moisture, temperature);
  // 說明：將 API Key、濕度（field1）、溫度（field2）格式化進 URL 路徑與查詢參數字串
  // apiKey.c_str() 將 String 轉為 C 字串指標，供 %s 使用
  String ts_url = String(tsbuf);
  // 將 C 字元陣列轉為 String 物件，方便後續 WiFi 函式使用

  Serial.println("[TS] URL = " + ts_url);
  // 除錯用途：印出組裝好的完整 URL 路徑與參數字串

  if (Wifi.getStatus())  // 檢查 WiFi 模組目前是否已連線成功
  {
      // 若已連線，直接進行 HTTP GET 上傳
      Wifi.http_begin(TSserver, TSport, ts_url);
      // 開始 HTTP GET 請求，參數為伺服器位址、埠號、請求路徑與參數字串
      Wifi.http_get();
      // 執行 HTTP GET 動作
      String resp = Wifi.http_getString();
      // 取得伺服器回傳字串並存入區域變數 resp
      Serial.println("[TS] Response: " + resp);
      // 除錯用途：印出 ThingSpeak 伺服器的回應內容
      Wifi.http_end();
      // 結束此次 HTTP GET 連線
  }
  else  // 若 WiFi 尚未連線
  {
      initWiFi();
      // 執行 WiFi 模組初始化與連線（定義於 TCP.h）
      MacData = GetMAC();
      // 重新取得 MAC 位址並更新全域 MacData 變數
      Serial.println("---MAC RECONNECT---");
      // 印出重連提示訊息
      Serial.println(MacData);
      // 印出取得的 MAC 位址

      Wifi.http_begin(TSserver, TSport, ts_url);
      // 重新連線後開始 HTTP GET 請求
      Wifi.http_get();
      // 執行 HTTP GET 動作
      String resp = Wifi.http_getString();
      // 取得伺服器回傳字串並存入區域變數 resp
      Serial.println("[TS] Response: " + resp);
      // 除錯用途：印出 ThingSpeak 伺服器的回應內容
      Wifi.http_end();
      // 結束此次 HTTP GET 連線
  }
}