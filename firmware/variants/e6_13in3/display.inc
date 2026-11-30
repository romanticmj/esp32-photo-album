// Adapted from Waveshare EPD_13in3e.c; original license: licenses/Waveshare-E6-MIT.txt.
// This controller frames command+payload by CS, matching the official ESP32 demo.
bool Board::refresh(const uint8_t* pixels){
 for(int i=0;i<2;++i){digitalWrite(EPD_RST,HIGH);delay(30);digitalWrite(EPD_RST,LOW);delay(30);}digitalWrite(EPD_RST,HIGH);delay(30);
 if(!ready(120000))return false;
 auto select=[&](int mask){digitalWrite(EPD_CS,(mask&1)?LOW:HIGH);digitalWrite(config::kEpdSlaveCs,(mask&2)?LOW:HIGH);};
 auto send=[&](uint8_t cmd,std::initializer_list<uint8_t> payload,int mask=3){
  spi.beginTransaction(SPISettings(2000000,MSBFIRST,SPI_MODE0));digitalWrite(EPD_DC,LOW);select(mask);spi.transfer(cmd);for(uint8_t b:payload)spi.transfer(b);select(0);spi.endTransaction();
 };
 send(0x74,{0xC0,0x1C,0x1C,0xCC,0xCC,0xCC,0x15,0x15,0x55},1);
 send(0xF0,{0x49,0x55,0x13,0x5D,0x05,0x10});send(0x00,{0xDF,0x69});send(0x50,{0xF7});send(0x60,{0x03,0x03});
 send(0x86,{0x10});send(0xE3,{0x22});send(0xE0,{0x01});send(0x61,{0x04,0xB0,0x03,0x20});
 send(0x01,{0x0F,0x00,0x28,0x2C,0x28,0x38},1);send(0xB6,{0x07},1);send(0x06,{0xE8,0x28},1);
 send(0xB7,{0x01},1);send(0x05,{0xE8,0x28},1);send(0xB0,{0x01},1);send(0xB1,{0x02},1);
 uint8_t row[300];
 for(int half=0;half<2;++half){
  spi.beginTransaction(SPISettings(2000000,MSBFIRST,SPI_MODE0));select(half?2:1);spi.transfer(0x10);
  for(int y=0;y<1600;++y){for(int x=0;x<600;x+=2)row[x/2]=frame::nativeByte(pixels,x+half*600,y);spi.writeBytes(row,sizeof row);delay(1);}
  select(0);spi.endTransaction();
 }
 send(0x04,{});if(!ready(120000))return false;delay(50);send(0x12,{0x00});if(!ready(180000))return false;
 send(0x02,{0x00});if(!ready(120000))return false;send(0x07,{0xA5});return true;
}
