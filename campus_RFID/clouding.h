//http://iot.arduino.org.tw:8888/c15/regrfid.php?MAC=112233445566&KEY=1234567890&IP=127.0.0.1
//http://localhost:8888/c15/regrfid.php?MAC=112233445566&KEY=1234567890&IP=127.0.0.1

#pragma once
#define  HTTPGET_PORT_HTTP 80
#define  HTTPGET_PORT_HTTPS 443
#include "TCP.h"
#include <ArduinoJson.h>

/*
==============================================================================
 檔案名稱：clouding.h
 功能說明：將 RFID 卡號（KEY）連同 IP、MAC 透過 HTTP GET 上傳至雲端，
           並解析伺服器回傳的 JSON（Device / Result），顯示於 OLED。
檔頭整體運作解說區塊：說明本檔用途（上傳 RFID 卡號 + IP + MAC 至雲端並解析 JSON）、
伺服器端點、SendtoClouding() 的完整流程
（組合查詢字串 → 確認 Wi-Fi → HTTP GET → 處理回應 → 解析 JSON → 顯示結果）、
全域變數與巨集、注意事項
（緩衝大小、JSON 前綴截取、HTTPS 建議等）。

------------------------------------------------------------------------------
 一、整體運作解說
------------------------------------------------------------------------------
 本檔提供一個函式 SendtoClouding(data, IP, MAC)，負責把資料送到雲端
 伺服器，並解析回應。伺服器端點為：

   http://iot.arduino.org.tw:8888/c15/regrfid.php?MAC=...&KEY=...&IP=...

 呼叫端（例如 campus_RFID.ino 的 loop）在讀到 RFID UID 後呼叫本函式，
 傳入 UID（data）、目前 IP、模組 MAC。

 運作流程如下：

 1. 組合查詢字串
    - 以 sprintf 依 dbagent 格式 "KEY=%s&IP=%s&MAC=%s" 將 data、IP、
      MAC 填入全域緩衝 dbagentstr[300]。
    - 組出完整 path = ApiPathBase + "?" + connectstr。
    - 印出 path 與完整 URL 到 Serial，方便除錯。

 2. 確認 Wi-Fi 連線
    - 以 Wifi.getStatus() 檢查是否已連線；若未連線則呼叫 initWiFi()
      重新連線，並取得 MAC（MacData）印出。

 3. 發出 HTTP GET
    - Wifi.http_begin(ServerURL, ServerPort, path)：設定請求。
    - Wifi.http_get()：送出 GET。
    - Wifi.http_getString()：取得回應字串（存於 resp）。
    - Wifi.http_end()：結束此次 HTTP 連線。
    - 印出回應內容供除錯。

 4. 處理回應
    - 若回應為空字串（resp.length()==0），印出 "[HTTP] empty response"
      並直接 return。
    - 若回應前面有非 JSON 的文字，從第一個 '{' 開始截取（resp = resp.substring(brace)）。
    - 以 ArduinoJson 的 StaticJsonDocument<512> 解析 JSON。
    - 解析失敗則印出 "[JSON] parse error" 並 return。
    - 解析成功則取出 doc["Device"] 與 doc["Result"]（預設 "null"），
      轉成 String 後呼叫 returnResult(studentID, jsonresult) 顯示於 OLED。

 二、全域變數與巨集
    - ServerURL：雲端伺服器位址 "http://iot.arduino.org.tw"。
    - ServerPort：8888。
    - ApiPathBase：API 路徑 "/c15/regrfid.php"。
    - dbagent：查詢字串格式 "KEY=%s&IP=%s&MAC=%s"。
    - dbagentstr[300]：sprintf 用的暫存緩衝。
    - connectstr、MacData、webresponse、jsonresult：各階段暫存字串。
    - HTTPGET_PORT_HTTP / HTTPGET_PORT_HTTPS：預留的 HTTP/HTTPS 埠號
      巨集（目前未使用）。

 三、注意事項
    - dbagentstr 大小 300，若 data/IP/MAC 過長有溢位風險；正常 UID
      10 碼、IP 15 碼、MAC 17 碼，合計遠小於 300，安全。
    - 回應若含非 JSON 前綴（例如 HTML 錯誤頁），會從第一個 '{' 開始
      截取；若完全沒有 '{'，brace 為 -1，resp 不變，後續解析會失敗
      並 return。
    - 解析失敗的分支中，Serial.println(err.c_str()) 被註解，若需除錯
      可取消註解。
    - returnResult() 定義於 OledLib.h，用於在 OLED 顯示 ID 與 Result；
      本檔僅宣告原型。
    - 本檔依賴 TCP.h 的 Wifi 物件（BMC81M001）與 initWiFi()、GetMAC()。
    - 目前 HTTP 為明文（port 8888），正式環境建議改用 HTTPS。
==============================================================================
*/

//#include "OledLib.h"
#define ServerPort 8888
String ServerURL = "http://iot.arduino.org.tw";   // 雲端伺服器位址
const char* ApiPathBase = "/c15/regrfid.php";      // API 路徑
#define dbagent "KEY=%s&IP=%s&MAC=%s"              // 查詢字串格式

char dbagentstr[300] ; //sprint 使用之暫存區

String connectstr ;    //一個空的字串變數，後續用來動態組成完整的 RESTful 請求參數。
String MacData ;       //網路卡編號
String webresponse;    //取得http get 回傳值
String jsonresult;     //轉換json result 內容

// 函式原型宣告
void returnResult(const String studentID, const String jsonresult);
void SendtoClouding(String data,String IP,String MAC) ;    //傳送感測資料到雲端


/*
 函式：SendtoClouding(data, IP, MAC)
 功能：將資料（RFID 卡號）連同 IP、MAC 以 HTTP GET 上傳雲端，
       並解析伺服器回傳的 JSON，顯示 Device 與 Result。
 參數：KEY —  要上傳的資料（KEY，通常是RFID UID：卡號）
       IP   — 目前裝置 IP
       MAC  — 裝置 MAC
 流程：組合查詢字串 → 確認 Wi-Fi → HTTP GET → 取得回應 →
       截取 JSON → 解析 → 顯示結果。
*/
void SendtoClouding(String data,String IP,String MAC)     //傳送感測資料到雲端
{

  // 自訂函數，用來將感測器的資料（例如RFID卡號）透過 HTTP GET 請求傳送到雲端伺服器。
//http://iot.arduino.org.tw:8888/c15/regrfid.php?MAC=AABBCCDDEEFF&KEY=1234567890&IP=127.0.0.1

    sprintf(dbagentstr,dbagent,data.c_str(),IP.c_str(),MAC.c_str()) ;  // 填入 KEY/IP/MAC
    connectstr = String(dbagentstr) ;
    String path = String(ApiPathBase) + "?" + connectstr;              // 組出完整 path
    
    Serial.println(path) ;//將組合好的參數字串輸出到序列監控視窗，用於除錯
     Serial.print("[HTTP GET] "); Serial.println(ServerURL+":"+ServerPort+path);

  if (!Wifi.getStatus()) {          // 若 Wi-Fi 未連線
    initWiFi();                     // 重新連線
    MacData = GetMAC();             // 取得 MAC
    Serial.println("---MAC Address----");
    Serial.println(MacData);
  }

  Wifi.http_begin(ServerURL, ServerPort, path);  // 設定 HTTP 請求
  Wifi.http_get();                               // 送出 GET
  
  String resp = Wifi.http_getString();   // ✅ 把回應存起來
  Wifi.http_end();                       // 結束連線

  // Serial.println("[HTTP RESP]");
  Serial.println(resp);                  // 印出回應供除錯

  if (resp.length() == 0) {              // 回應為空
  Serial.println("[HTTP] empty response");
  return; // 或 returnResult("", "EMPTY_RESP");
  }

  // 若回應前面有非 JSON 的文字，從第一個 '{' 開始切
  int brace = resp.indexOf('{');
  if (brace > 0) resp = resp.substring(brace);

  // 解析 JSON
  StaticJsonDocument<512> doc;           // 配置 512 bytes 的 JSON 文件
  DeserializationError err = deserializeJson(doc, resp);
  if (err) {                             // 解析失敗
    Serial.print("[JSON] parse error: ");
    //Serial.println(err.c_str());
    return; // 或 returnResult("", "NO_JSON");
  }

  const char* ID     = doc["Device"] | "null";   // 取 Device，預設 "null"
  const char* result = doc["Result"] | "null";   // 取 Result，預設 "null"
  String studentID=String(ID);
  jsonresult = String(result);
  //Serial.println(studentID);
  //Serial.println(jsonresult);
  returnResult(studentID, jsonresult);           // 顯示於 OLED
  

}