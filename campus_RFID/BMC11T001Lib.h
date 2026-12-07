//#include <commlib.h>
#include <String.h>
#include "BMC11T001.h"          // 引入 BMC11T001 模組的函式庫
BMC11T001 BMC11(&Serial4); // 建立物件，使用 Serial4 與 BMC11T001 溝通

/*
==============================================================================
 檔案名稱：BMC11T001Lib.h
 功能說明：BMC11T001 RFID/NFC 讀卡模組（ISO14443A）讀取與 UID 格式化函式庫

------------------------------------------------------------------------------
 一、整體運作流程解說
------------------------------------------------------------------------------
 本檔封裝 BMC11T001 讀卡模組的初始化、卡片 UID 讀取、以及將 UID 轉成
 各種字串格式（十六進位、十進位、補零 10 碼）的輔助函式。主程式在
 setup() 呼叫 initBMC11() 初始化模組，之後在 loop() 中反覆呼叫
 checkReadRFIDSuccess() 偵測卡片，成功後再呼叫 readRFIDUUID()、
 readRFIDUUIDString()、readRFIDUIDString() 或 readRFIDDec10() 取得
 格式化後的卡號。

 主要流程如下：

 1. 初始化階段
    - initBMC11()：呼叫 BMC11.begin_ISO14443A()，讓模組進入
      ISO14443A（Mifare）模式，開始偵測卡片。

 2. 偵測卡片
    - checkReadRFIDSuccess()：呼叫 BMC11.getUID_ISO14443A(uid_buf)
      讀取 UID，回傳長度存入全域 nlens；若長度為 12 代表讀取成功
      （BMC11T001 回傳的 UID 格式含前綴，總長 12），回傳 true。
    - 讀到的原始位元組存於全域 uid_buf[50]。

 3. UID 格式化（依需求選用）
    - readRFIDUUID()：
      取 uid_buf[0..3] 四個 byte，依 d4,d3,d2,d1 加權組合成一個
      32 位元無號長整數（UUIDString），轉成十進位字串，不足 10 碼
      左補 '0'。回傳 10 碼十進位字串。
    - readRFIDUUIDString()：
      取 uid_buf[3..0]（倒序）四個 byte，每個轉成 2 碼十六進位，
      串接成 8 碼十六進位字串並轉大寫。回傳 8 碼十六進位字串。
    - readRFIDUIDString()：
      取 uid_buf[4..11] 共 8 個 byte，視為 ASCII 十六進位字元串
      （例如 "04A13B29"），切成 s1~s4 四段，各自以 strtoul 轉成
      十進位 d1~d4，再以 UUIDString(d4,d3,d2,d1) 組合成整數，
      轉十進位字串並補零至 10 碼。回傳 10 碼十進位字串。
    - readRFIDDec10()：
      先呼叫 readRFIDUIDString() 取得十六進位字串，再以 strtoul
      轉成整數，轉十進位字串並補零至 10 碼。回傳 10 碼十進位字串。

 4. 輔助函式
    - genstr(ch, count)：產生 count 個 ch 組成的字串（常用於補零）。
    - print2Hex(number)：將 0~255 的整數轉成 2 碼十六進位字串
      （小於 16 會補前導 0）。
    - UUIDString(d4,d3,d2,d1)：將四個 byte 依位元組位置加權
      （d4*16777216 + d3*65536 + d2*256 + d1）組合成 unsigned long。

 二、全域變數
    - nlens：最近一次讀取 UID 的長度。
    - uid_buf[50]：原始 UID 位元組緩衝。
    - uidByteStr：預留儲存十六進位字串（目前未使用）。

 三、注意事項
    - checkReadRFIDSuccess() 以 nlens == 12 判斷成功，這是 BMC11T001
      回傳格式（含前綴）的長度；若你的模組回傳格式不同，需調整此值。
    - readRFIDUUID() 與 readRFIDUUIDString() 都只取前 4 個 byte，
      但兩者取的位元組順序相反（前者 0..3、後者 3..0），使用時請
      確認你要的是哪一種位元組序。
    - readRFIDUIDString() 假設 uid_buf[4..11] 是 ASCII 十六進位字元
      （'0'~'9'、'A'~'F'），若模組回傳的是二進位 byte，此函式會
      得到錯誤結果；此時應改用 readRFIDUUIDString()。
    - readRFIDDec10() 先取得十六進位字串再轉整數，若 UID 超過
      32 位元（8 碼 hex 以上）會溢位，僅適用 4 byte UID。
    - 檔尾被註解的 readNFC() 為舊版嘗試從字串中解析 "UID:" 的寫法，
      目前保留供參考，未啟用。
    - Serial4 為與 BMC11T001 通訊的 UART，鮑率由函式庫內部設定。
==============================================================================
*/

//int nlens;
//uint8_t uid_buf[50]={0};

int nlens;                              // 最近一次讀取 UID 的長度
uint8_t uid_buf[50] = {0};              // 原始 UID 位元組緩衝
String uidByteStr="";                   // 儲存16進位字串（預留，目前未使用）
//uint8_t DATA[41]   = {0}; 
//static const char* NO_RESPONSE = "No Response";

/*
 函式：initBMC11()
 功能：初始化 BMC11T001 模組，進入 ISO14443A 模式以偵測卡片。
*/
void initBMC11(){
  BMC11.begin_ISO14443A();      // 初始化 ISO14443A 模式，使模組準備偵測卡片
}

/*
 函式：genstr(ch, count)
 功能：產生由 count 個字元 ch 組成的字串（常用於左補零）。
 參數：ch    — 要重複的字元
       count — 重複次數
 回傳：組成的字串；count <= 0 時回傳空字串。
*/
String genstr(char ch, int count) {
  if (count <= 0) return String();
  String s;
  s.reserve(count);                     // 預先配置記憶體，避免反覆重新配置
  for (int i = 0; i < count; ++i) s += ch;
  return s;
}

/*
 函式：print2Hex(number)
 功能：將整數轉成 2 碼十六進位字串；小於 16 會補前導 0。
 參數：number — 要轉換的整數（預期 0~255）
 回傳：2 碼十六進位字串。
*/
String print2Hex(int number) 
{
  String ttt;   //暫存字串
  if (number >= 0 && number < 16) //判斷是否在區間
  {
    ttt = String("0") + String(number, HEX);  //產生前補零之字串
  }
  else
  {
    ttt = String(number, HEX);//產生字串
  }
  return ttt; //回傳內容
} 

/*
 函式：UUIDString(d4, d3, d2, d1)
 功能：將四個 byte 依位元組位置加權組合成一個 32 位元無號長整數。
 參數：d4 — 最高位 byte
       d3、d2、d1 — 依序較低位 byte
 回傳：組合後的 unsigned long。
*/
unsigned long UUIDString(int d4,int d3, int d2, int d1) 
{
  //讀取 RFID 卡片的 UID，然後把 UID 傳入十六進位轉成之整數與十進位數值方式輸出
  long tmp = 0;
  tmp = d4 * (long)16777216 + d3 * (long)65536 + d2 * (long)256 + d1; 
  // 依據每個 byte 的位元組位置，加權組合成一個長整數
  return tmp;
}

/*
 函式：checkReadRFIDSuccess()
 功能：讀取卡片 UID 並判斷是否成功。
 回傳：true 表示讀到 12 碼 UID（成功）；false 表示未讀到或長度不符。
*/
boolean checkReadRFIDSuccess(){
  nlens=BMC11.getUID_ISO14443A(uid_buf);//從RFID卡片讀取UID，回傳長度

  if(nlens==12){                        // BMC11T001 回傳格式總長 12
    return true;
  }
  else{
    return false;
  }
}

/*
 函式：readRFIDUUID()
 功能：取 uid_buf[0..3] 四個 byte，依 d4,d3,d2,d1 加權組合成整數，
       轉十進位字串並左補零至 10 碼。
 回傳：10 碼十進位字串。
*/
String readRFIDUUID(){
  String tmp="";
  unsigned long ttmp;
  ttmp = UUIDString(
          uid_buf[3],
          uid_buf[2],
          uid_buf[1],
          uid_buf[0]
          );
  tmp=String(ttmp);
  Serial.print("tmp is:(");Serial.print(tmp);Serial.println(")");
  int len=tmp.length();
  Serial.print(" Len is:(");Serial.print(len);Serial.println(")");

  if(len<10){
    return genstr('0',10-len)+tmp;       // 左補零至 10 碼
  }
  else{
    return tmp;
  }
  return tmp;
}

/*
 函式：readRFIDUUIDString()
 功能：取 uid_buf[3..0]（倒序）四個 byte，每個轉 2 碼十六進位，
       串接成 8 碼十六進位字串並轉大寫。
 回傳：8 碼十六進位字串（例如 "04A13B29"）。
*/
String readRFIDUUIDString(){
  String uidString="";

  for(int i=3;i>=0;i--){                 // 倒序取 4 個 byte
    uidString+=print2Hex((int)uid_buf[i]);
  }
  uidString.toUpperCase();
  
  return uidString;
}

/*
 函式：readRFIDUIDString()
 功能：取 uid_buf[4..11] 共 8 個 ASCII 十六進位字元，切成四段
       s1~s4，各自以 strtoul 轉十進位 d1~d4，再以 UUIDString
       組合成整數，轉十進位字串並左補零至 10 碼。
 回傳：10 碼十進位字串。
*/
String readRFIDUIDString(){
  String tmp="";
  unsigned long ttmp;
  String uidString="";
  int d1,d2,d3,d4;//十進位
  String s1,s2,s3,s4;//各byte十六進位字串

  for(int i=4;i<12;i++){                 // 取 8 個 ASCII 字元
    uidString+=String(char(uid_buf[i]));
  }
  uidString.toUpperCase();
  //return uidString;
  Serial.println(uidString);
  s1=uidString.substring(0,2);           // 切成四段，每段 2 碼
  s2=uidString.substring(2,4);
  s3=uidString.substring(4,6);
  s4=uidString.substring(6,8);

  d1=(int)strtoul(s1.c_str(),NULL,16);   // 各段 hex → 十進位
  d2=(int)strtoul(s2.c_str(),NULL,16);
  d3=(int)strtoul(s3.c_str(),NULL,16);
  d4=(int)strtoul(s4.c_str(),NULL,16);

  ttmp=UUIDString(d4,d3,d2,d1);          // 加權組合成整數
  tmp=String(ttmp);
  int len=tmp.length();
  Serial.print(" Len is:(");Serial.print(len);Serial.println(")");

  if(len<10){
     return genstr('0',10-len)+tmp;      // 左補零至 10 碼
   }
   else{
     return tmp;
   }
  return tmp;
}

/*
 函式：readRFIDDec10()
 功能：先取得十六進位字串，再轉整數、轉十進位字串並左補零至 10 碼。
 回傳：10 碼十進位字串。
*/
String readRFIDDec10() {
  String hex = readRFIDUIDString();         // e.g. "04A13B29"
  unsigned long v = strtoul(hex.c_str(), NULL, 16);
  String dec = String(v);
  if (dec.length() < 10) {
    dec = genstr('0', 10 - dec.length()) + dec;
  }
  return dec;
}

/**
 舊版：readNFC()
 說明：嘗試從 BMC11 回傳的字串中解析 "UID:" 前綴後的內容，並轉成
       十進位字串。目前保留供參考，未啟用（整段被註解）。
**/
/**
String readNFC() {
  int n = BMC11.getUID_ISO14443A(uid_buf);
  if (n <= 0) return NO_RESPONSE;

  // 尋找 "UID:" 前綴，或第一個 ':' 之後的內容
  int start = -1;

  // 找 "UID:"
  if (n >= 4 &&
      uid_buf[0]=='U' && uid_buf[1]=='I' && uid_buf[2]=='D' && uid_buf[3]==':') {
    start = 4;
  } else {
    // 找第一個 ':'
    for (int i = 0; i < n; ++i) {
      if (uid_buf[i] == ':') { start = i + 1; break; }
    }
  }

  // 找不到 ':' → 視為錯誤（例如 "Operation Failed"）
  if (start < 0) return NO_RESPONSE;

  // 去掉尾部 \r \n 空白
  int end = n;
  while (end > start) {
    uint8_t c = uid_buf[end - 1];
    if (c == '\r' || c == '\n' || c == ' ') end--;
    else break;
  }
  if (end <= start) return NO_RESPONSE;

  // 擷取
  int len = end - start;
  if (len > 32) len = 32;                // 防呆
  char out[33];
  memcpy(out, uid_buf + start, len);
  out[len] = '\0';

  // （可選）驗證是否為 0-9 A-F
  for (int i = 0; i < len; ++i) {
    char ch = out[i];
    bool hex = (ch>='0'&&ch<='9')||(ch>='A'&&ch<='F')||(ch>='a'&&ch<='f');
    if (!hex) return NO_RESPONSE;        // 含有非十六進位字元就丟掉
  }
  
  for(int i=4;i<12;i++){
    uidString+=String(char(out[i]));
  }
  uidString.toUpperCase();

  s1=uidString.substring(0,2);
  s2=uidString.substring(2,4);
  s3=uidString.substring(4,6);
  s4=uidString.substring(6,8);

  d1=(int)strtoul(s1.c_str(),NULL,16);
  d2=(int)strtoul(s2.c_str(),NULL,16);
  d3=(int)strtoul(s3.c_str(),NULL,16);
  d4=(int)strtoul(s4.c_str(),NULL,16);

  ttmp=UUIDString(d4,d3,d2,d1);
  tmp=String(ttmp);
  return tmp;                     // ✅ 只回純卡號
}
**/