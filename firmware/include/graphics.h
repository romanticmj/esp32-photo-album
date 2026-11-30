#pragma once
#include <cstdint>
#include <string>

struct Glyph { uint32_t codepoint, offset; uint8_t width, advance; };
struct BitmapFont { int size, count; const Glyph* glyphs; const uint8_t* bits; };
enum Color : uint8_t { Black=0, White=1, Yellow=2, Red=3, Blue=5, Green=6 };
class Canvas {
 public:
  explicit Canvas(uint8_t* data):pixels(data) {}
  const uint8_t* buffer() const { return pixels; }
  void beginUi(bool sidebar=false){uiMode=sidebar?2:1;}
  void endUi(){uiMode=0;}
  void pixel(int x,int y,uint8_t color);
  void rectangle(int x,int y,int w,int h,uint8_t color);
  void line(int x0,int y0,int x1,int y1,uint8_t color);
  void circle(int x,int y,int radius,uint8_t color,bool fill=false);
  int textWidth(const std::string& text,const BitmapFont& font) const;
  void text(int x,int y,const std::string& text,const BitmapFont& font,uint8_t color);
  void centered(int y,const std::string& text,const BitmapFont& font,uint8_t color);
 private:
  uint8_t* pixels;
  int uiMode=0;
  void physicalPixel(int x,int y,uint8_t color);
};
