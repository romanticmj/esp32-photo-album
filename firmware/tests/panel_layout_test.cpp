#include "config.h"
#include "panel_layout.h"
#include "graphics.h"
#include "sidebar.h"
#include <cassert>
#include <iostream>
#include <vector>
uint8_t visible(const uint8_t* p,int x,int y){if(config::kRotate180){x=config::kWidth-1-x;y=config::kHeight-1-y;}size_t i=size_t(y)*config::kWidth/2+x/2;return(p[i]>>(x%2?0:4))&15;}
int main(){
 std::vector<uint8_t> p(config::kFramebufferBytes+32,0x11);std::fill(p.end()-32,p.end(),0xA7);Canvas c(p.data());
 Weather w;w.date=20261130;w.code=0;w.available=true;w.low=3;w.high=12;w.humidity=45;w.tomorrow={20261201,2,2,10,true};
 ScreenStatus alert;alert.totalPhotos=730;alert.remainingPhotos=7;alert.battery.present=true;alert.battery.percent=20;
 displayOptions.sensor=true;displayOptions.sensorAvailable=true;displayOptions.temperature=24.1;displayOptions.humidity=45;
 drawSidebar(c,{2026,11,30},1,w,true,alert);
 bool changed=false;
 for(int y=0;y<config::kHeight;++y)for(int x=0;x<config::kWidth;++x){auto color=visible(p.data(),x,y);bool inside=x>=config::kSidebarX && x<config::kSidebarX+config::kSidebarWidth && y>=config::kSidebarY && y<config::kSidebarY+config::kSidebarHeight;if(!inside)assert(color==White);else if(color!=White)changed=true;}
 assert(changed);for(auto i=p.end()-32;i!=p.end();++i)assert(*i==0xA7);
 std::fill(p.begin(),p.end()-32,0x11);c.pixel(0,0,Red);c.pixel(config::kWidth-1,config::kHeight-1,Blue);
 if(config::kNativePortrait){assert(frame::nativePixel(p.data(),config::kNativeWidth-1,0)==Red);assert(frame::nativePixel(p.data(),0,config::kNativeHeight-1)==Blue);}
 else{assert(frame::nativePixel(p.data(),config::kNativeWidth-1,config::kNativeHeight-1)==Red);assert(frame::nativePixel(p.data(),0,0)==Blue);}
 if(config::kNativePortrait){
  int y=123,half=config::kNativeWidth/2;c.pixel(y,config::kHeight-half,Yellow);c.pixel(y,config::kHeight-1-half,Green);
  assert(frame::nativePixel(p.data(),half-1,y)==Yellow);assert(frame::nativePixel(p.data(),half,y)==Green);
 }
 size_t count=0;for(int y=0;y<config::kNativeHeight;++y)for(int x=0;x<config::kNativeWidth;x+=2){uint8_t b=frame::nativeByte(p.data(),x,y);assert((b>>4)==frame::nativePixel(p.data(),x,y));assert((b&15)==frame::nativePixel(p.data(),x+1,y));++count;}
 assert(count==config::kFramebufferBytes);
 // RGB565 + compressed JPEG + packed framebuffer fit 8MB, with room for metadata.
 assert(size_t(config::kWidth)*config::kHeight*2+config::kMaxJpegBytes+config::kFramebufferBytes<8*1024*1024-512*1024);
 std::cout<<"PASS "<<config::kProfile<<": sidebar bounds, canary, corner rotation, split seam, native byte stream and PSRAM budget\n";
}
