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
// Accept both orientations of the C3's dedicated GPIO2/GPIO20 pair.
// Identify the chip before sending any configuration writes.
inline uint8_t findBMI(int& sda,int& scl){
 for(int pass=0;pass<2;pass++){
  sda=pass?2:20; scl=pass?20:2;
  pinMode(sda,INPUT_PULLUP);pinMode(scl,INPUT_PULLUP);delay(2);
  int d=digitalRead(sda),c=digitalRead(scl);
  Serial.printf("[BMI160] SDA=%d SCL=%d idle=%d,%d\n",sda,scl,d,c);
  if(!d || !c){
   Serial.println("[BMI160] LOW: check for a short to GND, pull-ups and power");
   continue;
  }
  if(!Wire.begin(sda,scl,100000)){
   Serial.println("[BMI160] Wire.begin failed");Wire.end();continue;
  }
  Wire.setTimeOut(30);
  for(uint8_t a=0x68;a<=0x69;a++){
   Wire.beginTransmission(a);
   uint8_t ack=Wire.endTransmission();
   if(ack){
    Serial.printf("[BMI160] 0x%02X I2C error=%u (2=NACK, 5=timeout)\n",a,ack);
    continue;
   }
   uint8_t id=0;
   if(!rd(a,0,&id,1)){
    Serial.printf("[BMI160] 0x%02X ACK but CHIP_ID read failed\n",a);
    continue;
   }
   Serial.printf("[BMI160] 0x%02X CHIP_ID=0x%02X expected 0xD1\n",a,id);
   if(id==0xd1)return a;
  }
  Wire.end();delay(5);
 }
 return 0;
}
inline bool startBMI(uint8_t a){
 bool acc=wr(a,0x7e,0x11);delay(16);
 bool gyr=wr(a,0x7e,0x15);delay(120);
 bool ar=wr(a,0x41,3);delay(3);
 bool gr=wr(a,0x43,2);delay(3);
 uint8_t st[2]={},ra=0,rg=0;
 bool status=rd(a,2,st,2);
 bool raok=rd(a,0x41,&ra,1),rgok=rd(a,0x43,&rg,1);
 Serial.printf("[BMI160] writes ACC=%d GYR=%d RANGE_A=%d RANGE_G=%d (1=OK)\n",acc,gyr,ar,gr);
 Serial.printf("[BMI160] status_read=%d ERR_REG=0x%02X PMU_STATUS=0x%02X ACC_RANGE=%d GYR_RANGE=%d\n",status,st[0],st[1],raok?ra:-1,rgok?rg:-1);
 if(st[0]&1)Serial.println("[BMI160] fatal_err: power cycle, check supply");
 if(st[0]&64)Serial.println("[BMI160] command dropped");
 if((st[1]&48)!=16)Serial.println("[BMI160] accelerometer not in normal mode");
 if((st[1]&12)!=4)Serial.println("[BMI160] gyro not in normal mode");
 return acc&&gyr&&ar&&gr&&status&&!(st[0]&1)&&(st[1]&0x3c)==0x14&&raok&&ra==3&&rgok&&rg==2;
}
inline void consoleTest(uint8_t a,int sda,int scl){
 KeepAwake awake;
 tft.fillScreen(C_BLACK);
 drawUtf8("BMI160 USB / 115200",6,12,C_WHITE,C_BLACK);
 char line[64];
 snprintf(line,sizeof(line),"0x%02X SDA%d SCL%d",a,sda,scl);
 drawUtf8(line,6,52,C_GREEN,C_BLACK);
 drawUtf8("BOOT: exit",6,92,C_LIGHT,C_BLACK);
 uint32_t reads=0,errors=0,last=millis();
 while(digitalRead(9)!=LOW){
  uint8_t b[12];
  if(rd(a,0x0c,b,12)){
   int16_t v[6];
   for(int i=0;i<6;i++)v[i]=(int16_t)(b[2*i]|b[2*i+1]<<8);
   ++reads;
   Serial.printf("[BMI160] G=%.2f,%.2f,%.2f dps A=%.4f,%.4f,%.4f g\n",v[0]/65.6,v[1]/65.6,v[2]/65.6,v[3]/16384.,v[4]/16384.,v[5]/16384.);
  }else{
   ++errors;Serial.println("[BMI160] DATA read failed: check contacts and power");
  }
  if(millis()-last>=1000){
   last=millis();
   snprintf(line,sizeof(line),"OK %lu ERR %lu",(unsigned long)reads,(unsigned long)errors);
   tft.fillRect(0,132,240,44,C_BLACK);
   drawUtf8(line,6,132,errors?C_RED:C_GREEN,C_BLACK);
   Serial.printf("[BMI160] SDA=%d SCL=%d addr=0x%02X %s\n",sda,scl,a,line);
  }
  delay(100);
 }
 while(digitalRead(9)==LOW)delay(10);
 noteActivity();
}
inline void run(){
 std::vector<String> cfg={"Stick + BOOT","4 keys PCF8574","BMI160 USB test","Back"};
 int choice=choiceScreen("C3 VR / LEFT",cfg);
 if(choice<0 || choice>2)return;
 bool keys=choice==1;
 if(choice!=2 && WiFi.status()!=WL_CONNECTED){viewAnswer("Connect WiFi",C_RED);return;}
 pinMode(9,INPUT_PULLUP);
 int sda=0,scl=0;
 uint8_t a=findBMI(sda,scl);
 if(!a){
  Serial.println("[BMI160] no BMI160 on either pin pair. Check 3V3, GND, CSB high, SDO and solder joints.");
  viewAnswer("No BMI160. USB log",C_RED);return;
 }
 if(!startBMI(a)){Wire.end();viewAnswer("BMI160 init: USB log",C_RED);return;}
 if(choice==2){consoleTest(a,sda,scl);Wire.end();return;}
 if(keys){
   Wire.beginTransmission(0x20);Wire.write((uint8_t)0xff);
   if(Wire.endTransmission()!=0){Wire.end();viewAnswer("PCF8574? 0x20",C_RED);return;}
 }
 int hand=1;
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
  char pins[36];
  snprintf(pins,sizeof(pins),"SDA%d SCL%d",sda,scl);
  drawUtf8(pins,6,218,C_LIGHT,C_BLACK);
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
