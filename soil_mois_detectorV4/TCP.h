/*******************************************************************************
 * 檔案名稱：TCP.h
 * 功能說明：BMC81M001 WiFi 模組控制函式庫標頭檔
 * 
 * ============================================================================
 * 【整體程式運作解說】
 * ============================================================================
 * 本程式為 Arduino C 語言撰寫的 WiFi 模組控制函式庫標頭檔，主要用途如下：
 *
 * 1. 硬體對象：
 *    本程式控制 BMC81M001 WiFi 模組（常見於 BMduino 開發板），透過硬體序列埠
 *    Serial2 與模組進行 UART 通訊，實現 WiFi 連線與網路資訊查詢功能。
 *
 * 2. 程式結構：
 *    - 防重複定義巨集（#ifndef / #define / #endif）：避免標頭檔被多次引入時
 *      產生重複定義錯誤。
 *    - 函式庫引入：引入 BMC81M001.h 控制函式庫與 Arduino 內建 String 類別。
 *    - WiFi 連線資訊定義：以巨集定義要連線的無線網路 SSID 與密碼。
 *    - 全域變數宣告：包含 LED 腳位、除錯延遲常數、串列緩衝區等。
 *    - 函式原型宣告：預先宣告各項自訂函式，供主程式呼叫。
 *    - 函式實作：實作 WiFi 初始化、MAC/SSID/IP/閘道器/子遮罩查詢、
 *      熱點掃描等功能。
 *
 * 3. 運作流程：
 *    (1) 主程式呼叫 initWiFi() 進行初始化：
 *        - 呼叫 Wifi.begin() 啟動 WiFi 模組。
 *        - 呼叫 Wifi.reset() 重置模組並清除舊設定。
 *        - 延遲 1000ms 等待模組穩定。
 *        - 呼叫 Wifi.connectToAP() 嘗試連線至指定 SSID 與密碼的熱點。
 *        - 透過 Serial 印出連線成功或失敗訊息。
 *        - 延遲 500ms 等待 WiFi 連線與 DHCP 完成。
 *    (2) 連線成功後，主程式可呼叫各查詢函式取得網路資訊：
 *        - GetMAC()      ：取得模組 MAC 位址（轉大寫回傳）。
 *        - GetSSID()     ：取得目前連線的 SSID（轉大寫回傳）。
 *        - GetIP()       ：取得 DHCP 配發的 IP 位址（轉大寫回傳）。
 *        - GetGateWay()  ：取得閘道器 IP 位址（轉大寫回傳）。
 *        - GetsubMask()  ：取得子網路遮罩（轉大寫回傳）。
 *        - ScanAP()      ：掃描附近可連接的熱點清單（轉大寫回傳）。
 *    (3) 各查詢函式共通邏輯：
 *        - 先延遲 500ms 等待模組穩定。
 *        - 以 Wifi.getStatus() 檢查目前是否已連線。
 *        - 若已連線則向模組查詢對應資訊並轉為大寫；若未連線則回傳空字串。
 *
 * 4. 注意事項：
 *    - 本檔使用 Serial2 作為與 WiFi 模組通訊的硬體序列埠，若使用其他腳位
 *      或軟體序列埠，需自行調整建構子參數（程式中已以註解保留替代寫法）。
 *    - WIFI_SSID 與 WIFI_PASS 需依實際環境修改。
 *    - 各查詢函式內含 delay(500)，連續呼叫時會累積延遲時間，使用時應注意。
 *    - SerialBuff、data、resLen、nKeyBuf、DATA_BUF、tcpBuff 等變數目前
 *      未在函式中使用，推測為預留供主程式或後續 TCP 通訊功能使用。
 * ============================================================================
 *******************************************************************************/

#ifndef _BMC81M001_H__  // 防止重複定義 Header（若未定義過 _BMC81M001_H__ 才編譯以下內容）
#define _BMC81M001_H__  // 定義 _BMC81M001_H__ 巨集，避免本標頭檔被重複引入


//*********************************************//
#include "BMC81M001.h"  // 引入 WiFi 模組控制函式庫（提供 BMC81M001 類別與 Wifi 物件）
#include <String.h>     // 引入 String 類別（注意 Arduino 已預設內建）


//*********** wifi information ****************//
/*** Connect的wifi的Access Point SSID & SSIDPWD TP-Link_EA96 37380298/TP-LINK_FB04AC B3FB04AC*/
#define WIFI_SSID "NUKIOT"     // 無線網路的 SSID (名稱)，要連線的熱點名稱
#define WIFI_PASS "iot12345"   // 無線網路的密碼，對應熱點的連線密碼



//************* IO_Port Define ***************//
//************* Variable Define ***************//

int LED = 13;   // 內建 LED 腳位，通常可用於指示狀態（Arduino 板載 LED 多為腳位 13）

#define DEB_CNT     50                // 除錯延遲常數：50 毫秒（供除錯時延遲使用）
#define RES_MAX_LENGTH 200           // 串列緩衝區最大長度（200 字元）

char  SerialBuff[RES_MAX_LENGTH];   // 串列接收資料緩衝區，用於存放從序列埠接收的資料
char  data[30];                     // 用來儲存關鍵資料的緩衝區（30 字元）
int   resLen;                       // 接收資料的實際長度，記錄 SerialBuff 中有效資料長度
int   nKeyBuf;                      // Key data 的緩衝處理指標，用於索引關鍵資料緩衝區
String DATA_BUF;                   // 暫存資料用的字串變數
String tcpBuff;                    // TCP 傳輸用資料緩衝字串
#endif  // 結束防重複定義區塊

// BMC81M001 Wifi(6,7); // rxPin 6 , txPin 7，若使用軟體序列埠請取消註解此行
// BMC81M001 Wifi(&Serial1); // 若使用 BMduino 板上的硬體 Serial1，請取消註解此行
BMC81M001 Wifi(&Serial2); // 使用 BMduino 板上的硬體 Serial2 腳位控制 WiFi 模組（例如 RX2, TX2）
                          // 建立 BMC81M001 物件 Wifi，並指定以 Serial2 與模組通訊


void initWiFi() ; // 初始化 WiFi 自訂模組（函式原型宣告）
String GetMAC() ; //取得 MAC 位址字串（函式原型宣告）
String GetSSID() ;  //取得 SSID熱點字串（函式原型宣告）
String GetIP()  ; //取得 連接上的SSID熱點之後由DHCP取得的IP ADDRESS（函式原型宣告）
String GetGateWay() ;  //取得 連接上的SSID熱點之後閘道器IP位址（函式原型宣告）
String GetsubMask() ;  //取得 連接上的SSID熱點之後子遮罩位址（函式原型宣告）
String ScanAP() ;  //取得附近可以連接到的所有熱點（函式原型宣告）


void initWiFi()   // 初始化 WiFi 自訂模組
{
   Wifi.begin();  // 初始化 WiFi 模組（啟動與模組的序列通訊）
   Wifi.reset() ;;//reset wifi clear（重置 WiFi 模組，清除先前的連線設定）
   delay(1000) ;  // 延遲 1000ms，等待模組重置完成並穩定

   Serial.print("init WFIF：");  // 透過序列埠印出初始化訊息（原文 WFIF 應為 WIFI 之誤植）
   
   // 嘗試連線至指定的 WiFi 熱點
   if(!Wifi.connectToAP(WIFI_SSID, WIFI_PASS))  // 呼叫連線函式，若回傳 false 表示連線失敗
   {
      Serial.print("WIFI fail,");  // 連線失敗，印出失敗訊息
   }  
   else
   {
      Serial.print("WIFI success,");  // 連線成功，印出成功訊息
   }
   delay(500) ;//wait for all wifi and is ok（延遲 500ms，等待 WiFi 連線與 DHCP 取得 IP 完成）
}



String GetMAC()   //取得 MAC 位址字串（原註解誤寫為 SSID 熱點字串）
{
   delay(500); // 等待模組穩定（延遲 500ms）
   String tmp = "" ;  //產生暫存字串（初始化為空字串）
   tmp = Wifi.getMacAddress(); // 從模組取得 MAC 位址
  tmp.toUpperCase(); // 將字串轉成大寫（統一 MAC 位址字母格式）
  return tmp;        // 回傳 MAC 位址字串
}

String GetSSID()   //取得 連接上的SSID熱點字串
{
   delay(500); // 等待模組穩定（延遲 500ms）
    String tmp = "" ;  //產生暫存字串（初始化為空字串）
   if  (Wifi.getStatus())  // 檢查 WiFi 模組目前是否已連線成功
   {
      tmp = Wifi.getSSID(); // 從模組取得SSID熱點字串
      tmp.toUpperCase(); // 將字串轉成大寫
   }
   else  // 若未連線
   {
      tmp = "" ;   // 回傳空字串
   }

   return tmp;        // 回傳 SSID熱點字串（未連線時為空字串）
}

String GetIP()   //取得 連接上的SSID熱點之後由DHCP取得的IP ADDRESS
{
   delay(500); // 等待模組穩定（延遲 500ms）
    String tmp = "" ;  //產生暫存字串（初始化為空字串）
   if  (Wifi.getStatus())  // 檢查 WiFi 模組目前是否已連線成功
   {
      tmp = Wifi.getIP(); // 從模組取得由 DHCP 配發的 IP 位址
      tmp.toUpperCase(); // 將字串轉成大寫
   }
   else  // 若未連線
   {
      tmp = "" ;   // 回傳空字串
   }

   return tmp;        // 回傳 IP 位址字串（未連線時為空字串）
}

String GetGateWay()   //取得 連接上的SSID熱點之後閘道器IP位址
{
   delay(500); // 等待模組穩定（延遲 500ms）
    String tmp = "" ;  //產生暫存字串（初始化為空字串）
   if  (Wifi.getStatus())  // 檢查 WiFi 模組目前是否已連線成功
   {
      tmp = Wifi.getGateway(); // 從模組取得 連接上的SSID熱點之後閘道器IP位址
      tmp.toUpperCase(); // 將字串轉成大寫
   }
   else  // 若未連線
   {
      tmp = "" ;   // 回傳空字串
   }

   return tmp;        // 回傳閘道器 IP 位址字串（未連線時為空字串）
}

String GetsubMask()   //取得 連接上的SSID熱點之後子遮罩位址
{
   delay(500); // 等待模組穩定（延遲 500ms）
    String tmp = "" ;  //產生暫存字串（初始化為空字串）
   if  (Wifi.getStatus())  // 檢查 WiFi 模組目前是否已連線成功
   {
      tmp = Wifi.getMask(); // 從模組取得 連接上的SSID熱點之後子遮罩位址
      tmp.toUpperCase(); // 將字串轉成大寫
   }
   else  // 若未連線
   {
      tmp = "" ;   // 回傳空字串
   }

   return tmp;        // 回傳子網路遮罩字串（未連線時為空字串）
}

String ScanAP()   //取得附近可以連接到的所有熱點
{
   delay(500); // 等待模組穩定（延遲 500ms）
    String tmp = "" ;  //產生暫存字串（初始化為空字串）
   if  (Wifi.getStatus())  // 檢查 WiFi 模組目前是否已連線成功
   {
      tmp = Wifi.SSID(); // 取得附近可以連接到的所有熱點（呼叫模組掃描功能）
      tmp.toUpperCase(); // 將字串轉成大寫
   }
   else  // 若未連線
   {
      tmp = "" ;   // 回傳空字串
   }

   return tmp;        // 回傳附近熱點清單字串（未連線時為空字串）
}