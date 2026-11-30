// Offline README illustration. Date and weather are demo data, not live measurements.
#include "sidebar.h"
#include "config.h"
#include <fstream>
#include <vector>
int main(int argc,char** argv){
 if(argc!=2)return 1;
 std::vector<uint8_t> pixels(config::kFramebufferBytes,0x11);Canvas canvas(pixels.data());
 Weather w;w.available=true;w.date=20261130;w.code=0;w.low=3;w.high=12;w.humidity=45;w.tomorrow={20261201,2,2,10,true};
 ScreenStatus status;status.totalPhotos=365;status.remainingPhotos=180;drawSidebar(canvas,{2026,11,30},1,w,false,status);
 std::ofstream out(argv[1],std::ios::binary);out<<"P6\n"<<config::kWidth<<" "<<config::kHeight<<"\n255\n";
 const uint8_t colors[][3]={{28,28,32},{236,236,228},{232,210,40},{180,30,30},{0,0,0},{40,80,170},{50,110,60}};
 for(int y=0;y<config::kHeight;++y)for(int x=0;x<config::kWidth;++x){int xx=config::kRotate180?config::kWidth-1-x:x,yy=config::kRotate180?config::kHeight-1-y:y;int color=(pixels[yy*(config::kWidth/2)+xx/2]>>(xx%2?0:4))&15;out.write(reinterpret_cast<const char*>(colors[color]),3);}
 return out?0:1;
}
