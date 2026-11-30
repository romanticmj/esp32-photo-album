#include "graphics.h"
#include "config.h"
#include <algorithm>
#include <cstdlib>

namespace {
uint32_t next(const std::string& text,size_t& pos) {
  uint8_t c=text[pos++]; if(c<128) return c;
  int n=(c&0xe0)==0xc0?1:(c&0xf0)==0xe0?2:3; uint32_t cp=c&((1<<(6-n))-1);
  for(int i=0;i<n && pos<text.size();++i) cp=(cp<<6)|(uint8_t(text[pos++])&0x3f);
  return cp;
}
const Glyph* glyph(uint32_t cp,const BitmapFont& font) {
  // Glyph lists are tiny; binary search keeps drawing independent of Unicode range.
  int lo=0,hi=font.count;
  while(lo<hi) { int m=(lo+hi)/2; if(font.glyphs[m].codepoint<cp) lo=m+1; else hi=m; }
  if(lo<font.count && font.glyphs[lo].codepoint==cp) return &font.glyphs[lo];
  return nullptr;
}
}
void Canvas::pixel(int x,int y,uint8_t color) {
  if(x<0 || y<0 || x>=config::kWidth || y>=config::kHeight) return;
  if(config::kRotate180) { x=config::kWidth-1-x; y=config::kHeight-1-y; }
  size_t pos=size_t(y)*config::kWidth/2+x/2;
  if(x&1) pixels[pos]=(pixels[pos]&0xf0)|color;
  else pixels[pos]=(pixels[pos]&0x0f)|(color<<4);
}
void Canvas::rectangle(int x,int y,int w,int h,uint8_t color) {
  for(int yy=std::max(0,y);yy<std::min(config::kHeight,y+h);++yy)
    for(int xx=std::max(0,x);xx<std::min(config::kWidth,x+w);++xx) pixel(xx,yy,color);
}
void Canvas::line(int x0,int y0,int x1,int y1,uint8_t color) {
  int dx=abs(x1-x0),sx=x0<x1?1:-1,dy=-abs(y1-y0),sy=y0<y1?1:-1,err=dx+dy;
  for(;;) { pixel(x0,y0,color); if(x0==x1 && y0==y1) break; int e=2*err; if(e>=dy){err+=dy;x0+=sx;} if(e<=dx){err+=dx;y0+=sy;} }
}
void Canvas::circle(int cx,int cy,int r,uint8_t color,bool fill) {
  for(int y=-r;y<=r;++y) for(int x=-r;x<=r;++x) {
    int d=x*x+y*y; if(d<=r*r && (fill || d>=(r-1)*(r-1))) pixel(cx+x,cy+y,color);
  }
}
int Canvas::textWidth(const std::string& text,const BitmapFont& font) const {
  int width=0;
  for(size_t i=0;i<text.size();) { auto g=glyph(next(text,i),font); width+=g?g->advance:font.size; }
  return width;
}
void Canvas::text(int x,int y,const std::string& text,const BitmapFont& font,uint8_t color) {
  for(size_t i=0;i<text.size();) {
    auto g=glyph(next(text,i),font);
    if(!g) { x+=font.size; continue; }
    int stride=(g->width+7)/8;
    for(int yy=0;yy<font.size;++yy) for(int xx=0;xx<g->width;++xx)
      if(font.bits[g->offset+yy*stride+xx/8]&(0x80>>(xx%8))) pixel(x+xx,y+yy,color);
    x+=g->advance;
  }
}
void Canvas::centered(int y,const std::string& value,const BitmapFont& font,uint8_t color) {
  text(config::kSidebarX+(config::kSidebarWidth-textWidth(value,font))/2,y,value,font,color);
}
