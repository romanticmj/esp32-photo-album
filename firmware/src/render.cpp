#include "app.h"
#include "calendar.h"
#include "font_assets.h"
#include <JPEGDEC.h>
#include <esp_heap_caps.h>
#include <cmath>
#include <array>

namespace {
uint8_t* rgbBuffer=nullptr;
JPEGDEC decoder;
int validateBlock(JPEGDRAW*) { return 1; }
int drawBlock(JPEGDRAW* block) {
  if(!rgbBuffer)return 0;
  for(int y=0;y<block->iHeight;++y)for(int x=0;x<block->iWidthUsed;++x) {
    int xx=block->x+x,yy=block->y+y;if(xx<0 || yy<0 || xx>=800 || yy>=480)return 0;
    uint16_t p=block->pPixels[y*block->iWidth+x];
    size_t index=(size_t(yy)*800+xx)*3;
    rgbBuffer[index]=((p>>11)&31)*255/31;
    rgbBuffer[index+1]=((p>>5)&63)*255/63;
    rgbBuffer[index+2]=(p&31)*255/31;
  }
  return 1;
}

}
bool decodeJpeg(const std::string& path,Canvas& canvas) {
  File file=SD_MMC.open(path.c_str());
  if(!file || file.size()<4 || file.size()>3*1024*1024)return false;
  size_t n=file.size();uint8_t* jpeg=static_cast<uint8_t*>(heap_caps_malloc(n,MALLOC_CAP_SPIRAM|MALLOC_CAP_8BIT));
  rgbBuffer=static_cast<uint8_t*>(heap_caps_malloc(800*480*3,MALLOC_CAP_SPIRAM|MALLOC_CAP_8BIT));
  if(!jpeg || !rgbBuffer){free(jpeg);free(rgbBuffer);rgbBuffer=nullptr;return false;}
  bool ok=file.read(jpeg,n)==n;file.close();
  // Shared decoder workspace is global, never placed on Arduino's small task stack.
  ok=ok && decoder.openRAM(jpeg,int(n),drawBlock);
  if(ok){ok=decoder.getWidth()==800 && decoder.getHeight()==480;if(ok){decoder.setPixelType(RGB565_LITTLE_ENDIAN);ok=decoder.decode(0,0,0);}decoder.close();}
  free(jpeg);
  if(!ok){free(rgbBuffer);rgbBuffer=nullptr;return false;}
  // Floyd–Steinberg on real photo pixels; pure dark/light UI pixels stay noise-free.
  const int colors[6][3]={{28,28,32},{236,236,228},{232,210,40},{180,30,30},{40,80,170},{50,110,60}};
  const uint8_t native[]={Black,White,Yellow,Red,Blue,Green};
  std::vector<float> row(802*3,0),nextRow(802*3,0);
  for(int y=0;y<480;++y) {
    std::fill(nextRow.begin(),nextRow.end(),0);
    for(int x=0;x<800;++x) {
      size_t offset=(size_t(y)*800+x)*3;float value[3];
      int rawMin=std::min({rgbBuffer[offset],rgbBuffer[offset+1],rgbBuffer[offset+2]});
      int rawMax=std::max({rgbBuffer[offset],rgbBuffer[offset+1],rgbBuffer[offset+2]});
      if(rawMin>=232 && rawMax-rawMin<16){canvas.pixel(x,y,White);continue;}
      if(rawMax<=40){canvas.pixel(x,y,Black);continue;}
      for(int k=0;k<3;++k)value[k]=std::max(0.f,std::min(255.f,float(rgbBuffer[offset+k])+row[(x+1)*3+k]));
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
  if(!data || n<4 || n>3*1024*1024)return false;
  bool ok=decoder.openRAM(data,int(n),validateBlock);
  if(ok){ok=decoder.getWidth()==800 && decoder.getHeight()==480;if(ok)ok=decoder.decode(0,0,0);decoder.close();}
  return ok;
}
bool validateJpeg(const std::string& path) {
  File file=SD_MMC.open(path.c_str());if(!file || file.size()<4 || file.size()>3*1024*1024)return false;
  size_t n=file.size();auto data=static_cast<uint8_t*>(heap_caps_malloc(n,MALLOC_CAP_SPIRAM|MALLOC_CAP_8BIT));
  if(!data)return false;bool ok=file.read(data,n)==n;file.close();
  ok=ok && validateJpegBuffer(data,n);
  free(data);return ok;
}
