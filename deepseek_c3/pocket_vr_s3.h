#pragma once
#include <WiFiUdp.h>
namespace pocketvr {
struct ButtonFilter {
 uint8_t prev=0,stable=0;
 uint8_t read(uint8_t raw) {
   uint8_t changed=prev^raw;
   stable=(stable&changed)|(raw&~changed);
   prev=raw;
   return stable;
 }
};

inline void run(){
  if(gyroType!=3 || WiFi.status()!=WL_CONNECTED){
    viewAnswer("Check BMI160 + Wi-Fi", C_RED); return;
  }
  std::vector<String> hands={"Right","Left","Right + 4 keys","Back"};
  int hand=choiceScreen("VR / BMI160",hands);
  if(hand<0 || hand>2)return;
  bool keys=(hand==2);
  if(keys && (cfgTouch || cfgSd)){
    viewAnswer("Disable touch + SD first",C_RED);return;
  }
  const int pins[]={4,5,6,13};
  if(keys){
    hand=0;
    for(int pin:pins)pinMode(pin,INPUT_PULLUP);
    while(digitalRead(PIN_SW)==LOW)delay(10);
  }
  WiFiUDP udp;
  if(!udp.begin(42832)){viewAnswer("UDP 42832 error",C_RED);return;}
  KeepAwake awake;
  InGame pads;
  while(digitalRead(0)==LOW)delay(10);
  pcMouseActive.store(true);
  tft.fillScreen(C_BLACK);
  drawUtf8(keys?"S3 RIGHT / 4 KEYS":(hand?"VR / LEFT":"VR / RIGHT"),6,12,C_WHITE,C_BLACK);
  drawUtf8(WiFi.localIP().toString().c_str(),6,48,C_GREEN,C_BLACK);
  drawUtf8("Hold BOOT 2s: exit",6,90,C_LIGHT,C_BLACK);
  drawUtf8((String("VR ") + String(FW_VERSION) + " / UDP 42832").c_str(),6,128,C_LIGHT,C_BLACK);
  ButtonFilter buttons;
  IPAddress host;
  uint16_t port=0;
  uint32_t last=0, next=micros(), pressed=0, seq=0, token=0;
  bool echo=false;
  while(WiFi.status()==WL_CONNECTED){
    uint32_t ms=millis();
    bool boot=digitalRead(0)==LOW;
    if(!boot)pressed=0;
    else if(!pressed)pressed=ms;
    else if(ms-pressed>=2000)break;
    if(ms-last>1800)port=0;
    int n=udp.parsePacket();
    if(n>0){
      uint8_t req[8];
      int got=udp.read(req,sizeof req);
      while(udp.available())udp.read();
      if(n==8 && got==8 && !memcmp(req,"VRQ1",4) &&
         (!port || (host==udp.remoteIP() && port==udp.remotePort()))){
        host=udp.remoteIP();port=udp.remotePort();last=ms;
        memcpy(&token,req+4,4);echo=true;
      }
    }
    uint32_t now=micros();
    if(!port || (int32_t)(now-next)<0){delay(1);continue;}
    next=now+10000;
    if(!keys){touchPoll();vibroService();}
    int x,y;joyPhysical(x,y);
    uint8_t buf[12];
    if(!i2cReadN(gyroAddr,0x0C,buf,12))continue;
    int32_t p[15]={0x31525650,(int32_t)seq++,(int32_t)now,hand,x,y,
      int(boot)|int(!touchOnly() && digitalRead(PIN_SW)==LOW)<<1|int(touchActive)<<2,
      echo?(int32_t)token:0};
    for(int i=0;i<6;i++)p[8+i]=(int16_t)(buf[2*i]|buf[2*i+1]<<8);
    p[14]=touchCachedDir;
    if(keys){
      uint8_t raw=0;
      for(int k=0;k<4;++k)if(digitalRead(pins[k])==LOW)raw|=1<<k;
      if(digitalRead(PIN_SW)==LOW)raw|=16;
      p[6]=0x4000 | buttons.read(raw);p[14]=0;
    }
    if(udp.beginPacket(host,port)){
      udp.write((const uint8_t*)p,sizeof p);udp.endPacket();echo=false;
    }
  }
  udp.stop();
  if(keys)for(int pin:pins)pinMode(pin,INPUT);
  while(digitalRead(0)==LOW)delay(10);
  pcMouseActive.store(false);noteActivity();
}
}
