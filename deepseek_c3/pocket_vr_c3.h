#pragma once
#include <WiFiUdp.h>
#include <Wire.h>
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

inline bool wr(uint8_t a,uint8_t reg,uint8_t value){
 Wire.beginTransmission(a);Wire.write(reg);Wire.write(value);return Wire.endTransmission()==0;
}
inline bool rd(uint8_t a,uint8_t reg,uint8_t *b,uint8_t len){
 Wire.beginTransmission(a);Wire.write(reg);
 if(Wire.endTransmission(false)||Wire.requestFrom(a,len)!=len)return false;
 while(len--)*b++=Wire.read();return true;
}
inline void run(){
 if(WiFi.status()!=WL_CONNECTED){viewAnswer("Connect WiFi",C_RED);return;}
 std::vector<String> cfg={"Stick + BOOT","4 keys PCF8574","Back"};
 int choice=choiceScreen("C3 VR / LEFT",cfg);
 if(choice<0 || choice>1)return;
 bool keys=choice==1;
 uint8_t a=0,id=0;
 if(Wire.begin(20,2,100000)){
 for(uint8_t i=0x68;i<=0x69;i++)if(rd(i,0,&id,1)&&id==0xd1){a=i;break;}
 }
 if(!a){Wire.end();viewAnswer("BMI160? SDA20 SCL2",C_RED);return;}
 bool ok=wr(a,0x7e,0x11);delay(15);ok &= wr(a,0x7e,0x15);delay(110);
 ok &= wr(a,0x41,3);delay(3);ok &= wr(a,0x43,2);delay(3);
 if(!ok||!rd(a,3,&id,1)||(id&0x3c)!=0x14){Wire.end();viewAnswer("BMI160 init error",C_RED);return;}
 if(keys){
   Wire.beginTransmission(0x20);Wire.write((uint8_t)0xff);
   if(Wire.endTransmission()!=0){Wire.end();viewAnswer("PCF8574? 0x20",C_RED);return;}
 }
 int hand=1;
 pinMode(9,INPUT_PULLUP);
 while(digitalRead(PIN_SW)==LOW)delay(10);
 WiFiUDP udp;
  if(!udp.begin(42832)){Wire.end();viewAnswer("UDP 42832 error",C_RED);return;}
  KeepAwake awake;
  InGame pads;
  while(digitalRead(9)==LOW || digitalRead(PIN_SW)==LOW)delay(10);
  pcMouseActive.store(true);
  tft.fillScreen(C_BLACK);
  drawUtf8(hand?"C3 VR / LEFT":"VR / RIGHT",6,12,C_WHITE,C_BLACK);
  drawUtf8(WiFi.localIP().toString().c_str(),6,48,C_GREEN,C_BLACK);
  drawUtf8(keys?"BOOT 2s: exit":"BOOT+SW+Down 2s: exit",6,90,C_LIGHT,C_BLACK);
  drawUtf8((String("VR ") + String(FW_VERSION) + " / UDP 42832").c_str(),6,128,C_LIGHT,C_BLACK);
  drawUtf8(keys?"4 KEYS / PCF8574":"Stick: move / grip",6,162,C_WHITE,C_BLACK);
  drawUtf8(keys?"SW: click":"BOOT: trigger",6,194,C_WHITE,C_BLACK);
  ButtonFilter buttons;
  IPAddress host;
  uint16_t port=0;
  uint32_t last=0, next=micros(), pressed=0, seq=0, token=0;
  bool echo=false;
  while(WiFi.status()==WL_CONNECTED){
    uint32_t ms=millis();
    bool boot=digitalRead(9)==LOW;
    int jx,jy;joyPhysical(jx,jy); if(!boot || (!keys && (digitalRead(PIN_SW)!=LOW || jy<1200)))pressed=0;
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
    
    int x=jx,y=jy;
    uint8_t buf[12];
    if(!rd(a,0x0C,buf,12))continue;
    int32_t p[15]={0x31525650,(int32_t)seq++,(int32_t)now,hand,x,y,
      int(boot)|int(digitalRead(PIN_SW)==LOW)<<1,
      echo?(int32_t)token:0};
    for(int i=0;i<6;i++)p[8+i]=(int16_t)(buf[2*i]|buf[2*i+1]<<8);
    p[14]=0;
    if(keys){
      uint8_t raw=0;
      if(Wire.requestFrom((uint8_t)0x20,(uint8_t)1)==1){
        raw=(~Wire.read())&15;
      }else{
        buttons=ButtonFilter{};
      }
      if(digitalRead(PIN_SW)==LOW)raw|=16;
      p[6]=0x4000 | buttons.read(raw);
    }
    if(udp.beginPacket(host,port)){
      udp.write((const uint8_t*)p,sizeof p);udp.endPacket();echo=false;
    }
  }
  udp.stop();Wire.end();
  while(digitalRead(9)==LOW || digitalRead(PIN_SW)==LOW)delay(10);
  pcMouseActive.store(false);noteActivity();
}
}
