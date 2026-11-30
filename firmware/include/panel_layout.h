#pragma once
#include "config.h"
#include <cstdint>
namespace frame {
inline uint8_t nativePixel(const uint8_t* buffer,int x,int y){
 int lx=config::kNativePortrait?y:x,ly=config::kNativePortrait?config::kHeight-1-x:y;
 size_t index=size_t(ly)*(config::kWidth/2)+lx/2;
 return (buffer[index]>>(lx%2?0:4))&15;
}
inline uint8_t nativeByte(const uint8_t* buffer,int x,int y){return (nativePixel(buffer,x,y)<<4)|nativePixel(buffer,x+1,y);}
}
