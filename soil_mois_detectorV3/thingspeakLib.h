
//------全域變數區--------------------------
String apiKey = "I9H10F0CLEPC9BQ2";              // 你的 WRITE KEY// 函式宣告：傳送感測資料到雲端

void SendToThingSpeak(int value) ;


// 實作：傳送感測資料到雲端伺服器
void SendToThingSpeak(int value)
{
  String TSserver = "http://api.thingspeak.com";   // 主機
  int TSport = 80;                                 // ThingSpeak 只用 80
  
  String apiKey = "I9H10F0CLEPC9BQ2";              // 你的 WRITE KEY
  char tsbuf[200];

  // 用 sprintf 組 URL
  // /update?api_key=XXXXX&field1=數值
  sprintf(tsbuf, "/update?api_key=%s&field1=%d", apiKey.c_str(), value);

  String ts_url = String(tsbuf);

  Serial.println("[TS] URL = " + ts_url);

  if (Wifi.getStatus())
  {
      Wifi.http_begin(TSserver, TSport, ts_url);
      Wifi.http_get();
      String resp = Wifi.http_getString();
      Serial.println("[TS] Response: " + resp);
      Wifi.http_end();
  }
  else
  {
      initWiFi();
      MacData = GetMAC();
      Serial.println("---MAC RECONNECT---");
      Serial.println(MacData);

      Wifi.http_begin(TSserver, TSport, ts_url);
      Wifi.http_get();
      String resp = Wifi.http_getString();
      Serial.println("[TS] Response: " + resp);
      Wifi.http_end();
  }
}
