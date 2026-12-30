/*******************************************************************************
 * 檔案名稱：clouding.h
 * 功能說明：將感測資料透過 HTTP GET 上傳至雲端伺服器的函式庫標頭檔
 * 
 * ============================================================================
 * 【整體程式運作解說】
 * ============================================================================
 * 本程式為 Arduino C 語言撰寫的雲端資料上傳函式庫標頭檔，主要用途如下：
 *
 * 1. 功能概述：
 *    本程式負責將裝置端感測到的資料（例如土壤濕度值）透過 WiFi 模組，
 *    以 HTTP GET 協定送至遠端雲端伺服器的 RESTful API，完成資料上傳，
 *    並依據伺服器回傳內容判斷上傳是否成功。
 *
 * 2. 目標 API 格式：
 *    實際送出的 HTTP GET 請求網址格式如下（範例）：
 *    http://iot.arduino.org.tw:8888/c17/soilmois/dataadd.php?MAC=AABBCCDDEEFF&D=56&T=24
 *    其中：
 *    - MAC：Wi-Fi 模組的 MAC 位址（裝置識別碼）。
 *    - D  ：感測資料值（如土壤濕度）。
 *    - T  ：感測資料值（如土壤溫度）。
 *
 * 3. 程式結構：
 *    - 通訊埠定義：定義 HTTP(80)、HTTPS(443) 預設埠，以及伺服器專用埠 8888。
 *    - 伺服器位址定義：以 String 定義 ServerURL 伺服器位址。
 *    - API 格式定義：以巨集定義 RESTful API 的 URL 路徑與查詢參數格式
 *      （使用 %s、%d 作為格式化字元）。
 *    - 暫存變數宣告：
 *        dbagentstr  ：C 字元陣列，供 sprintf() 格式化 URL 字串使用。
 *        connectstr  ：String 物件，儲存完整請求字串。
 *        MacData     ：紀錄本機網卡 MAC 位址。
 *        webresponse ：儲存伺服器回傳的 HTTP 結果。
 *    - 函式宣告與實作：SendtoClouding(int mois) 負責組裝 URL 並上傳資料。
 *
 * 4. 運作流程（SendtoClouding 函式）：
 *    (1) 使用 sprintf() 將 API 格式字串與參數（MacData、mois）合併，
 *        產生完整的 URL 查詢參數字串 dbagentstr。
 *    (2) 將 C 字元陣列轉為 String 物件 connectstr，方便後續 WiFi 函式使用。
 *    (3) 透過 Serial 印出組合好的 URL 字串，供除錯觀察。
 *    (4) 以 Wifi.getStatus() 檢查 WiFi 連線狀態：
 *        - 若已連線：直接進行 HTTP GET 上傳。
 *        - 若未連線：先呼叫 initWiFi() 重新初始化並連線 WiFi，
 *          再以 GetMAC() 取得 MAC 位址並印出，之後進行 HTTP GET 上傳。
 *    (5) HTTP GET 上傳步驟（兩種路徑相同）：
 *        - Wifi.http_begin(ServerURL, ServerPort, connectstr)：開始 HTTP GET。
 *        - Wifi.http_get()：執行 HTTP GET 動作。
 *        - Wifi.http_getString()：取得伺服器回傳字串。
 *        - 印出回傳內容供除錯。
 *        - 以 webresponse.indexOf("資料寫入成功") 判斷回傳是否包含成功字串，
 *          據此印出「Http GET Successful」或「Http GET Fail」。
 *        - Wifi.http_end()：結束此次 HTTP GET 連線。
 *
 * 5. 注意事項：
 *    - 本檔依賴 TCP.h 中定義的 Wifi 物件、initWiFi()、GetMAC() 等函式，
 *      使用前需先引入相關標頭檔。
 *    - API 格式字串 dbagent 中的 %s 對應 MAC 字串、%d 對應整數感測值，
 *      若感測值為浮點數需自行調整格式（如改用 %f）。
 *    - dbagentstr 緩衝區大小為 300 字元，若 URL 過長可能造成溢位，需注意。
 *    - 成功判斷依賴伺服器回傳包含「資料寫入成功」字串，若伺服器回應格式
 *      變更，需同步調整判斷條件。
 *    - 函式宣告為 SendtoClouding() 無參數，但實作帶有 int mois 參數，
 *      原型宣告與實作不一致，實際呼叫時應以帶參數版本為準，建議修正宣告。
 * ============================================================================
 *******************************************************************************/

// 範例網址格式 (實際上就是 Arduino 要送出的 HTTP GET 請求)
// http://iot.arduino.org.tw:8888/c17/soilmois/dataadd.php?MAC=AABBCCDDEEFF&D=56

// 定義 HTTP/HTTPS 的預設通訊埠
#define  HTTPGET_PORT_HTTP 80     // HTTP 預設連接埠（標準 HTTP 服務埠）
#define  HTTPGET_PORT_HTTPS 443   // HTTPS 預設連接埠（標準 HTTPS 服務埠）

// 定義伺服器的專用通訊埠
#define ServerPort 8888           // 伺服器的實際服務埠號（本專案伺服器使用 8888 埠）
String ServerURL = "http://iot.arduino.org.tw";   // 伺服器位址
// 上方註解保留範例：http://127.0.0.1:8888/c17/soilmois_data/dataadd.php?MAC=E89F6DE8F54C&D=13

// 設定 RESTful API 的資料上傳格式（使用 %s、%f、%d 作為格式化字元）
// MAC = Wi-Fi 模組的 MAC 位址
// D = 土壤濕度 (整數或浮點數皆可)
#define dbagent "/c17/soilmois/dataadd.php?MAC=%s&D=%d&T=%d"
// 說明：%s 將被替換為 MAC 位址字串，%d 將被替換為整數感測值

// 宣告暫存變數，用來存放 sprintf 格式化後的 URL 字串
char dbagentstr[300];   // C 字元陣列，作為 sprintf() 格式化字串的暫存區（最大 300 字元）
String connectstr;      // 字串物件，用來儲存完整的 RESTful 請求字串
String MacData;         // 紀錄本機網卡 MAC 位址
String webresponse;     // 儲存伺服器回傳的 HTTP GET 結果

// 函式宣告：傳送感測資料到雲端
void SendtoClouding();
// 注意：此處原型宣告為無參數版本，但下方實作為帶 int 參數版本，兩者不一致

// 實作：傳送感測資料到雲端伺服器
void SendtoClouding(int mois,int temp)  // mois：要上傳的感測資料值（如土壤濕度）
{
  // 使用 sprintf() 將感測數據格式化成完整的 URL 參數字串
  // MacData：裝置的 MAC 位址
  // mois：濕度值（對應格式字串中的 %d）
  sprintf(dbagentstr, dbagent, MacData.c_str(), mois,temp);
  // 說明：dbagent.c_str() 將 String 轉為 C 字串指標，供 sprintf 的 %s 使用

  // 將 C 字元陣列轉為 String，方便後續使用 WiFi 函式
  connectstr = String(dbagentstr);

  // 除錯用途：將組好的 URL 字串印到序列監控器
  Serial.println(connectstr) ;//將組合好的參數字串輸出到序列監控視窗，用於除錯
 
 if  (Wifi.getStatus())  // 檢查 WiFi 模組目前是否已連線成功
 {
    // 若已連線，直接進行 HTTP GET 上傳
    Wifi.http_begin(ServerURL,ServerPort,connectstr);//begin http get 
    // 說明：開始 HTTP GET 請求，參數為伺服器位址、埠號、請求路徑與參數字串

    Wifi.http_get();//http get opration（執行 HTTP GET 動作）
   webresponse = Wifi.http_getString();//get http result（取得伺服器回傳字串）
    Serial.println(webresponse);//get http result（印出伺服器回傳內容供除錯）
   if (webresponse.indexOf("資料寫入成功") != -1) //判斷回傳內容是否有"資料寫入成功" 字串
   {Serial.println("Http GET Successful"); /*印出http get上傳成功*/} 
   else
    {Serial.println("Http GET Fail"); /*印出http get上傳失敗*/ }
    Wifi.http_end(); //end of http get（結束此次 HTTP GET 連線）
   }
 else  // 若 WiFi 尚未連線
 {
    initWiFi();              // 執行 WiFi 模組初始化與連線（定義於 TCP.h / BMC81M001.h）
      MacData = GetMAC() ; //取得 MAC 位址字串（並更新 MacData 變數）
    Serial.println("---MAC Address----"); // 分隔線，美觀用途
    Serial.println(MacData); // 印出取得的 MAC 位址字串
   Wifi.http_begin(ServerURL,ServerPort,connectstr);//begin http get 
    // 說明：重新連線後開始 HTTP GET 請求
    Wifi.http_get();//http get opration（執行 HTTP GET 動作）
   webresponse = Wifi.http_getString();//get http result（取得伺服器回傳字串）
    Serial.println(webresponse);//get http result（印出伺服器回傳內容供除錯）
   if (webresponse.indexOf("資料寫入成功") != -1) //判斷回傳內容是否有"資料寫入成功" 字串
   {Serial.println("Http GET Successful"); /*印出http get上傳成功*/} 
   else
    {Serial.println("Http GET Fail"); /*印出http get上傳失敗*/ }
    Wifi.http_end(); //end of http get（結束此次 HTTP GET 連線）
 }
}