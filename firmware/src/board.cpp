#include "board.h"
#include <ctime>
#include "panel_layout.h"

namespace {
constexpr int EPD_DC=config::kEpdDc,EPD_CS=config::kEpdCs,EPD_SCK=config::kEpdSck,EPD_MOSI=config::kEpdMosi,EPD_RST=config::kEpdRst,EPD_BUSY=config::kEpdBusy;
uint8_t bcd(int n) { return (n / 10) * 16 + n % 10; }
int unbcd(uint8_t n) { return (n >> 4) * 10 + (n & 15); }
bool rtcRead(uint8_t address, uint8_t* bytes, size_t n) {
  Wire.beginTransmission(0x51); Wire.write(address);
  if (Wire.endTransmission(false) != 0 || Wire.requestFrom(0x51, int(n)) != n) return false;
  for (size_t i=0; i<n; ++i) bytes[i]=Wire.read();
  return true;
}
bool rtcWrite(uint8_t address, const uint8_t* bytes, size_t n) {
  Wire.beginTransmission(0x51); Wire.write(address); Wire.write(bytes,n);
  return Wire.endTransmission()==0;
}
}
bool Board::begin() {
  pinMode(config::kKeyPin, INPUT_PULLUP);
  if(config::kPhotoPainter){
  pinMode(45,OUTPUT); digitalWrite(45,HIGH);
  pinMode(42,OUTPUT); digitalWrite(42,HIGH);
  pinMode(7,OUTPUT); digitalWrite(7,LOW); // Audio amplifier stays off.
  }
  Wire.begin(config::kSda,config::kScl,100000);
  if(config::kPhotoPainter){
  for (int attempt=0; attempt<3; ++attempt) {
    delay(50); // Allow the I2C supply to settle after deep-sleep wake.
    pmuOk=pmu.begin(Wire,AXP2101_SLAVE_ADDRESS,config::kSda,config::kScl);
    if (pmuOk) break;
    Serial.printf("PMU detection retry %d; chip ID 0x%02x\n",attempt+1,pmu.getChipID());
    Wire.end();delay(100);Wire.begin(config::kSda,config::kScl,100000);
  }
  if (!pmuOk) return false;
  pmu.disableIRQ(XPOWERS_AXP2101_ALL_IRQ); pmu.clearIrqStatus();
  pmu.setDC1Voltage(3300); pmu.enableDC1();
  pmu.setALDO3Voltage(3300); pmu.enableALDO3();
  pmu.setALDO4Voltage(3300); pmu.enableALDO4();
  pmu.disableALDO1(); pmu.disableALDO2();
  pmu.disableDC2();pmu.disableDC3();pmu.disableDC4();pmu.disableDC5();
  pmu.disableBLDO1();pmu.disableBLDO2();pmu.disableCPUSLDO();pmu.disableDLDO1();pmu.disableDLDO2();
  pmu.enableBattDetection();pmu.enableBattVoltageMeasure();
  }else{pinMode(config::kEpdPower,OUTPUT);digitalWrite(config::kEpdPower,HIGH);pinMode(config::kEpdSlaveCs,OUTPUT);digitalWrite(config::kEpdSlaveCs,HIGH);}
  delay(100);
  for(int pin:{EPD_DC,EPD_CS,EPD_RST}) pinMode(pin,OUTPUT);
  digitalWrite(EPD_CS,HIGH); digitalWrite(EPD_RST,HIGH);
  pinMode(EPD_BUSY,INPUT_PULLUP);
  spi.begin(EPD_SCK,-1,EPD_MOSI,EPD_CS);
  return true;
}
bool Board::clockRead(time_t& epoch) {
  uint8_t r[7];
  if(!rtcRead(0x04,r,7) || (r[0]&0x80)) return false; // Oscillator-stop invalidates time.
  tm t{}; t.tm_sec=unbcd(r[0]&0x7f); t.tm_min=unbcd(r[1]&0x7f); t.tm_hour=unbcd(r[2]&0x3f);
  t.tm_mday=unbcd(r[3]&0x3f); t.tm_mon=unbcd(r[5]&0x1f)-1; t.tm_year=unbcd(r[6])+100;
  if(!frame::valid({t.tm_year+1900,t.tm_mon+1,t.tm_mday}) || t.tm_sec>59 || t.tm_min>59 || t.tm_hour>23) return false;
  t.tm_isdst=-1; epoch=mktime(&t); return epoch>0;
}
bool Board::clockWrite(time_t epoch) {
  tm t{}; localtime_r(&epoch,&t);
  const uint8_t stop=0x20, start=0x00; // 24-hour mode, stop during multi-register write.
  uint8_t r[]={bcd(t.tm_sec),bcd(t.tm_min),bcd(t.tm_hour),bcd(t.tm_mday),bcd(t.tm_wday),bcd(t.tm_mon+1),bcd(t.tm_year-100)};
  bool ok=rtcWrite(0x00,&stop,1) && rtcWrite(0x04,r,7);
  bool restarted=rtcWrite(0x00,&start,1);
  return ok && restarted;
}
void Board::command(uint8_t c) {
  spi.beginTransaction(SPISettings(10000000,MSBFIRST,SPI_MODE0));
  digitalWrite(EPD_DC,LOW); digitalWrite(EPD_CS,LOW); spi.transfer(c); digitalWrite(EPD_CS,HIGH);
  spi.endTransaction();
}
void Board::data(const uint8_t* bytes, size_t len) {
  spi.beginTransaction(SPISettings(10000000,MSBFIRST,SPI_MODE0));
  digitalWrite(EPD_DC,HIGH); digitalWrite(EPD_CS,LOW); spi.writeBytes(bytes,len); digitalWrite(EPD_CS,HIGH);
  spi.endTransaction();
}
void Board::reg(uint8_t c,std::initializer_list<uint8_t> bytes) { command(c); data(bytes.begin(),bytes.size()); }
bool Board::ready(uint32_t timeoutMs) {
  uint32_t start=millis();
  while(!digitalRead(EPD_BUSY)) { if(millis()-start>timeoutMs) return false; delay(10); }
  return true;
}
#if ALBUM_PANEL == 4
#include "../variants/e6_4in/display.inc"
#elif ALBUM_PANEL == 133
#include "../variants/e6_13in3/display.inc"
#else
#include "../variants/photopainter/display.inc"
#endif
frame::BatteryInfo Board::batteryInfo() {
  frame::BatteryInfo result;if(!pmuOk)return result;
  result.present=pmu.isBatteryConnect();result.externalPower=pmu.isVbusIn();result.charging=pmu.isCharging();
  if(result.present){result.percent=pmu.getBatteryPercent();result.millivolts=pmu.getBattVoltage();}
  return result;
}
void Board::peripheralsOff() {
  spi.end();
  for(int pin:{EPD_DC,EPD_CS,EPD_RST,EPD_MOSI,EPD_SCK}) pinMode(pin,INPUT);
  if(config::kPhotoPainter){digitalWrite(42,HIGH);digitalWrite(45,HIGH);}else{digitalWrite(config::kEpdPower,LOW);digitalWrite(EPD_RST,LOW);pinMode(config::kEpdSlaveCs,INPUT);}
  if(pmuOk) {
    pmu.disableBattVoltageMeasure();pmu.disableBattDetection();
    // Keep the enabled startup supplies across sleep on PhotoPainter Rev2.1.
    // Disabling both prevented PMU detection on KEY wake; the EPD is asleep.
    pmu.disableALDO1();pmu.disableALDO2();
  }
  // Keep DC1 and RTC supply alive: GPIO4 and ESP32 RTC timer can wake deep sleep.
  Wire.end();
}

bool Board::readEnvironment(float& temperature,float& humidity) {
 auto command=[](uint16_t value){Wire.beginTransmission(0x70);Wire.write(uint8_t(value>>8));Wire.write(uint8_t(value));return Wire.endTransmission()==0;};
 auto crc=[](uint8_t a,uint8_t b){uint8_t c=0xff;for(uint8_t v:{a,b}){c^=v;for(int i=0;i<8;++i)c=(c&0x80)?uint8_t((c<<1)^0x31):uint8_t(c<<1);}return c;};
 if(!command(0x3517))return false;delay(1); // Wake SHTC3.
 bool ok=command(0x7866);delay(15); // Temperature first, normal power, no clock stretching.
 uint8_t bytes[6];if(ok && Wire.requestFrom(0x70,6)==6){for(auto& b:bytes)b=Wire.read();ok=crc(bytes[0],bytes[1])==bytes[2] && crc(bytes[3],bytes[4])==bytes[5];}else ok=false;
 command(0xB098); // Sleep even after a failed measurement.
 if(!ok)return false;
 temperature=-45.0f+175.0f*((uint16_t(bytes[0])<<8)|bytes[1])/65535.0f;
 humidity=100.0f*((uint16_t(bytes[3])<<8)|bytes[4])/65535.0f;return true;
}
