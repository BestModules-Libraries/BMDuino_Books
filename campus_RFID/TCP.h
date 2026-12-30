#pragma once
#include "BMC81M001.h"

/*
==============================================================================
 檔案名稱：TCP.h
 功能說明：ESP32 + BMC81M001 Wi-Fi 模組網路初始化與資訊查詢函式庫

------------------------------------------------------------------------------
 一、整體運作流程解說
------------------------------------------------------------------------------
 本檔提供一組「連線 Wi-Fi 並取得網路資訊」的函式，主要給主程式在 setup()
 階段呼叫 initnetwork() 完成網路初始化，之後可隨時呼叫 getIP()、
 getMAC() 等函式取得目前網路狀態。

 運作流程如下：

 1. initnetwork()
    - 啟動 Serial（115200），供除錯訊息輸出。
    - 呼叫 initWiFi() 進行 Wi-Fi 連線。
    - 連線成功後，依序呼叫 getSSID()、getIP()、getGateway()、getMask()、
      GetMAC()，將取得的網路資訊列印到 Serial 監控視窗，方便確認連線結果。

 2. initWiFi()
    - 呼叫 Wifi.begin() 初始化 BMC81M001 模組（底層為 UART 通訊）。
    - 以 while 迴圈不斷嘗試 Wifi.connectToAP(WIFI_SSID, WIFI_PASS) 連線
      到指定的 AP；若失敗則延遲 500ms 後「遞迴呼叫 initWiFi()」重新嘗試，
      直到成功為止（注意：此寫法為遞迴重試，失敗次數過多可能造成堆疊累積，
      實務上可改為一般迴圈重試）。
    - 連線成功後印出 "wifi success."。

 3. 網路資訊查詢函式（GetMAC / getSSID / getIP / getGateway / getMask）
    - 每個函式開頭先 delay(200)，讓模組有時間更新狀態。
    - 除 GetMAC() 外，其餘函式皆先以 Wifi.getStatus() 判斷目前是否已連線；
      未連線時回傳空字串 ""，避免讀到無效資料。
    - GetMAC() 會將模組回傳的 MAC（可能是 12 碼無分隔、或已含冒號）統一
      格式化為 "AA:BB:CC:DD:EE:FF" 形式並轉大寫。

 二、硬體接線說明（ESP32）
    - Serial2 預設使用 GPIO16（RX2）與 GPIO17（TX2）與 BMC81M001 通訊。
    - 程式碼中 Serial2.begin(...) 目前被註解，代表模組的 UART 初始化
      可能已在 BMC81M001 函式庫內部完成；若實際無法連線，可將該行取消
      註解並確認鮑率（115200）與模組設定一致。

 三、注意事項
    - WIFI_SSID / WIFI_PASS 為寫死的連線帳密，正式產品建議改由設定檔或
      EEPROM 讀取，避免外洩。
    - initWiFi() 採遞迴重試，若 AP 一直無法連上，程式會停留在該函式內
      不斷重試（等同阻塞），主程式其餘邏輯不會執行。
    - 各查詢函式內的 delay(200) 會讓呼叫端稍微阻塞，屬簡化寫法；若需
      較即時的反應，可改用非阻塞狀態機設計。
==============================================================================
*/

// Wi-Fi 帳密（連線目標 AP 的 SSID 與密碼）
const char* WIFI_SSID = "NUKIOT";
const char* WIFI_PASS = "iot12345";

// 建立 BMC81M001 物件，使用 ESP32 的 Serial2（預設 16=RX2, 17=TX2）
BMC81M001 Wifi(&Serial2);

// ------- 函式宣告（原型）-------
String GetMAC();       // 取得模組 MAC，格式化為 AA:BB:CC:DD:EE:FF
String getSSID();      // 取得目前連線的 AP SSID（大寫）
String getIP();        // 取得目前取得的 IP
String getGateway();   // 取得預設閘道
String getMask();      // 取得子網路遮罩
void initWiFi();       // 初始化並連線 Wi-Fi
//String ScanAP();     // 先拿掉，避免不支援的介面造成編譯錯

/*
 函式：initnetwork()
 功能：網路初始化入口。啟動 Serial、連線 Wi-Fi，並列印網路資訊。
 回傳：目前宣告為 String 但函式內沒有 return，實務上可改為 void，
       或改為回傳 IP 字串（例如 return getIP();）。
*/
String initnetwork() {
  Serial.begin(115200);   // 啟動序列埠，鮑率 115200，供除錯輸出

  // 一定要開，鮑率要和模組一致
  // 若 BMC81M001 函式庫內部未初始化 UART，請取消下一行註解
  //Serial2.begin(115200, SERIAL_8N1, 16, 17);

  initWiFi();             // 進行 Wi-Fi 連線（阻塞直到成功）

  // 列印網路資訊到 Serial 監控視窗
  Serial.println();
  Serial.println("=== Network Info ===");
  Serial.println("SSID    : " + getSSID());    // 連線的 AP 名稱
  Serial.println("IP      : " + getIP());      // 取得的 IP
  //String ip=getIP();                          // 若要回傳 IP 可保留此變數
  Serial.println("Gateway : " + getGateway()); // 預設閘道
  Serial.println("Subnet  : " + getMask());    // 子網路遮罩
  Serial.println("MAC     : " + GetMAC());     // 模組 MAC
  //String MAC=GetMAC();                        // 若要回傳 MAC 可保留此變數
  Serial.println("====================");
  //return ip,MAC;                              // C++ 不支援這樣多值回傳，需改用 struct 或參考參數
}

// ------- Functions -------

/*
 函式：initWiFi()
 功能：初始化 BMC81M001 並連線到 WIFI_SSID / WIFI_PASS 指定的 AP。
 說明：採遞迴重試，連線失敗會延遲 500ms 後重新呼叫自己，直到成功。
       注意：若 AP 一直連不上，程式會卡在此函式內無限重試。
*/
void initWiFi() {
  Wifi.begin();                     // 初始化 BMC81M001 模組
  Serial.print("init wifi... ");

  //const int MAX_RETRY = 5;        // 舊版以固定次數重試的寫法（已註解）
  bool ok = false;
  while(!Wifi.connectToAP(WIFI_SSID, WIFI_PASS)){  // 嘗試連線，失敗則進入迴圈
    Serial.println("wifi fail.");
    delay(500);                    // 等待 500ms 後重試
    initWiFi();                    // 遞迴重新初始化（實務上建議改為迴圈重試）
  }
  ok=true;                         // 走到這裡代表連線成功
  /**
  // 舊版：固定重試 MAX_RETRY 次的寫法（已註解，供參考）
  for (int i = 1; i <= MAX_RETRY; ++i) {
    //Serial.printf("\n[Try %d/%d] connectToAp(%s, ****)\n", i, MAX_RETRY, WIFI_SSID);
    if (Wifi.connectToAP(WIFI_SSID, WIFI_PASS)) { // 小寫 p
      ok = true;
      break;
    }
    delay(2000);
  }
  **/
  if (ok) {
    Serial.println("wifi success.");   // 連線成功訊息
  } else {
    Serial.println("wifi fail.");      // 理論上不會走到這裡（因為 while 會卡住直到成功）
  }
}

/*
 函式：GetMAC()
 功能：取得模組 MAC 位址，統一轉為大寫並格式化為 "AA:BB:CC:DD:EE:FF"。
 說明：模組可能回傳 12 碼純十六進位（無冒號），此處會自動補上冒號。
*/
String GetMAC() {
  delay(200);                         // 等待模組狀態更新
  String mac = Wifi.getMacAddress();  // 取得 MAC（常見介面為 getMacAddress()）
  mac.toUpperCase();                  // 轉大寫，統一格式
  if (mac.length() == 12 && mac.indexOf(':') == -1) {
    // 若為 12 碼且不含冒號，每 2 碼插入一個冒號
    String f;
    for (int i = 0; i < 12; i += 2) {
      if (i) f += ":";
      f += mac.substring(i, i + 2);
    }
    mac = f;
  }
  return mac;
}

/*
 函式：getSSID()
 功能：取得目前連線的 AP SSID（轉大寫）。
 回傳：已連線回傳 SSID 字串；未連線回傳空字串 ""。
*/
String getSSID() {
  delay(200);                         // 等待模組狀態更新
  if (Wifi.getStatus()) {             // 確認目前為已連線狀態
    String s = Wifi.getSSID();        // 取得 SSID（大寫版）
    s.toUpperCase();                  // 再確保轉為大寫
    return s;
  }
  return "";                          // 未連線回傳空字串
}

/*
 函式：getIP()
 功能：取得目前取得的 IP 位址。
 回傳：已連線回傳 IP 字串；未連線回傳空字串 ""。
*/
String getIP() {
  delay(200);                         // 等待模組狀態更新
  if (Wifi.getStatus()) {
    String s = Wifi.getIP();          // 取得 IP（大寫版介面）
    // s.toUpperCase();               // IP 不需要轉大寫，省略
    return s;
  }
  return "";
}

/*
 函式：getGateway()
 功能：取得預設閘道位址。
 回傳：已連線回傳閘道字串；未連線回傳空字串 ""。
*/
String getGateway() {
  delay(200);                         // 等待模組狀態更新
  if (Wifi.getStatus()) {
    String s = Wifi.getGateway();     // 取得預設閘道（大寫版介面）
    // s.toUpperCase();               // 不需要轉大寫
    return s;
  }
  return "";
}

/*
 函式：getMask()
 功能：取得子網路遮罩。
 回傳：已連線回傳遮罩字串；未連線回傳空字串 ""。
*/
String getMask() {
  delay(200);                         // 等待模組狀態更新
  if (Wifi.getStatus()) {
    String s = Wifi.getMask();        // 取得子網路遮罩（大寫版介面）
    // s.toUpperCase();               // 不需要轉大寫
    return s;
  }
  return "";
}