#include "app.h"
#include "calendar.h"
#include "font_assets.h"
#include <JPEGDEC.h>
#include <esp_heap_caps.h>
#include <cmath>
#include <array>

namespace {
uint16_t* rgbBuffer=nullptr;
JPEGDEC decoder;
int validateBlock(JPEGDRAW*) { return 1; }
int drawBlock(JPEGDRAW* block) {
  if(!rgbBuffer)return 0;
  for(int y=0;y<block->iHeight;++y)for(int x=0;x<block->iWidthUsed;++x) {
    int xx=block->x+x,yy=block->y+y;if(xx<0 || yy<0 || xx>=config::kWidth || yy>=config::kHeight)return 0;
    uint16_t p=block->pPixels[y*block->iWidth+x];
    size_t index=size_t(yy)*config::kWidth+xx;
    rgbBuffer[index]=p;
  }
  return 1;
}

}
bool decodeJpeg(const std::string& path,Canvas& canvas) {
  File file=SD_MMC.open(path.c_str());
  if(!file || file.size()<4 || file.size()>config::kMaxJpegBytes)return false;
  size_t n=file.size();uint8_t* jpeg=static_cast<uint8_t*>(heap_caps_malloc(n,MALLOC_CAP_SPIRAM|MALLOC_CAP_8BIT));
  rgbBuffer=static_cast<uint16_t*>(heap_caps_malloc(size_t(config::kWidth)*config::kHeight*2,MALLOC_CAP_SPIRAM|MALLOC_CAP_8BIT));
  if(!jpeg || !rgbBuffer){free(jpeg);free(rgbBuffer);rgbBuffer=nullptr;return false;}
  bool ok=file.read(jpeg,n)==n;file.close();
  // Shared decoder workspace is global, never placed on Arduino's small task stack.
  ok=ok && decoder.openRAM(jpeg,int(n),drawBlock);
  if(ok){ok=decoder.getWidth()==config::kWidth && decoder.getHeight()==config::kHeight;if(ok){decoder.setPixelType(RGB565_LITTLE_ENDIAN);ok=decoder.decode(0,0,0);}decoder.close();}
  free(jpeg);
  if(!ok){free(rgbBuffer);rgbBuffer=nullptr;return false;}
  // Floyd–Steinberg on real photo pixels; pure dark/light UI pixels stay noise-free.
  const int colors[6][3]={{28,28,32},{236,236,228},{232,210,40},{180,30,30},{40,80,170},{50,110,60}};
  const uint8_t native[]={Black,White,Yellow,Red,Blue,Green};
  std::vector<float> row((config::kWidth+2)*3,0),nextRow((config::kWidth+2)*3,0);
  for(int y=0;y<config::kHeight;++y) {
    std::fill(nextRow.begin(),nextRow.end(),0);
    for(int x=0;x<config::kWidth;++x) {
      uint16_t p=rgbBuffer[size_t(y)*config::kWidth+x];float value[3];
      int raw[3]={((p>>11)&31)*255/31,((p>>5)&63)*255/63,(p&31)*255/31};
      int rawMin=std::min({raw[0],raw[1],raw[2]}),rawMax=std::max({raw[0],raw[1],raw[2]});
      if(rawMin>=232 && rawMax-rawMin<16){canvas.pixel(x,y,White);continue;}
      if(rawMax<=40){canvas.pixel(x,y,Black);continue;}
      for(int k=0;k<3;++k)value[k]=std::max(0.f,std::min(255.f,float(raw[k])+row[(x+1)*3+k]));
      int best=0;float distance=1e10;
      for(int i=0;i<6;++i){float dist=0;for(int k=0;k<3;++k){float e=value[k]-colors[i][k];dist+=e*e;}if(dist<distance){distance=dist;best=i;}}
      canvas.pixel(x,y,native[best]);
      for(int k=0;k<3;++k){float e=value[k]-colors[best][k];row[(x+2)*3+k]+=e*7/16;nextRow[x*3+k]+=e*3/16;nextRow[(x+1)*3+k]+=e*5/16;nextRow[(x+2)*3+k]+=e/16;}
    }
    row=nextRow;delay(1);
  }
  free(rgbBuffer);rgbBuffer=nullptr;return true;
}
bool validateJpegBuffer(uint8_t* data,size_t n) {
  if(!data || n<4 || n>config::kMaxJpegBytes)return false;
  bool ok=decoder.openRAM(data,int(n),validateBlock);
  if(ok){ok=decoder.getWidth()==config::kWidth && decoder.getHeight()==config::kHeight;if(ok)ok=decoder.decode(0,0,0);decoder.close();}
  return ok;
}
bool validateJpeg(const std::string& path) {
  File file=SD_MMC.open(path.c_str());if(!file || file.size()<4 || file.size()>config::kMaxJpegBytes)return false;
  size_t n=file.size();auto data=static_cast<uint8_t*>(heap_caps_malloc(n,MALLOC_CAP_SPIRAM|MALLOC_CAP_8BIT));
  if(!data)return false;bool ok=file.read(data,n)==n;file.close();
  ok=ok && validateJpegBuffer(data,n);
  free(data);return ok;
}
