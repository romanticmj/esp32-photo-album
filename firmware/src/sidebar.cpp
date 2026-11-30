#include "sidebar.h"
#include "config.h"
#include "calendar.h"
#include "font_assets.h"
#include <cmath>
#include <cstdio>
DisplayOptions displayOptions;
namespace {
const char* weatherLabel(int code) {
  if(code==0)return "晴朗";if(code<=2)return "多云转晴";if(code==3)return "阴天";
  if(code==45 || code==48)return "有雾";if(code>=51 && code<=57)return "小雨";
  if((code>=61 && code<=67)||(code>=80 && code<=82))return "有雨";
  if((code>=71 && code<=77)||code==85||code==86)return "降雪";
  if(code>=95)return "雷阵雨";return "多云转晴";
}
void icon(Canvas& c,int code,int x,int y) {
  if(code<=2) {
    int sx=code?x+12:x,sy=code?y-8:y;
    c.circle(sx,sy,14,Yellow,true);c.circle(sx,sy,14,Black);
    for(int i=0;i<8;++i){float a=i*3.1415926f/4;c.line(sx+int(cos(a)*19),sy+int(sin(a)*19),sx+int(cos(a)*24),sy+int(sin(a)*24),Black);}
    if(code==0)return;
  }
  c.circle(x-12,y,13,White,true);c.circle(x-12,y,13,Black);
  c.circle(x,y-8,17,White,true);c.circle(x,y-8,17,Black);
  c.circle(x+14,y+1,12,White,true);c.circle(x+14,y+1,12,Black);
  c.rectangle(x-22,y,43,12,White);c.line(x-22,y+13,x+23,y+13,Black);
  if((code>=71 && code<=77)||code==85||code==86){for(int dx:{-12,0,12})c.circle(x+dx,y+21,2,Blue,true);}
  else if(code>=51 && code<90)for(int dx:{-12,0,12})c.line(x+dx,y+18,x+dx-4,y+25,Blue);
  if(code>=95){c.line(x+5,y+17,x-3,y+25,Red);c.line(x-3,y+25,x+4,y+25,Red);c.line(x+4,y+25,x-2,y+31,Red);}
}
std::pair<const char*,const char*> tip(const Weather& w,bool current) {
  if(!current)return {"今天也要元气满满","开心玩耍每一刻"};
  if((w.code>=51 && w.code<=67)||(w.code>=80 && w.code<=82)||w.code>=95)return {"出门带上小雨伞","踩水坑要穿雨靴"};
  if(w.high<5)return {"羽绒服裹成小粽子","手套帽子都戴好"};
  if(w.high<14)return {"出门记得穿小马甲","今天适合晒太阳"};
  if(w.high<21)return {"薄外套刚刚好","去公园跑两圈吧"};
  if(w.high<28)return {"短袖出发啦","记得多喝水哦"};
  return {"防晒帽戴起来","躲开大太阳"};
}
}
void drawSidebar(Canvas& canvas,frame::Date date,int weekday,const Weather& weather,bool anniversary,const ScreenStatus& status) {
  canvas.rectangle(config::kSidebarX,config::kSidebarY,config::kSidebarWidth,config::kSidebarHeight,White);
  char text[64];snprintf(text,sizeof text,"%04d · %02d",date.year,date.month);canvas.centered(16,text,font20,Black);
  canvas.line(612,46,742,46,Black);snprintf(text,sizeof text,"%02d",date.day);canvas.centered(52,text,font84,Red);
  const char* weekdays[]={"星期日 · SUN","星期一 · MON","星期二 · TUE","星期三 · WED","星期四 · THU","星期五 · FRI","星期六 · SAT"};
  canvas.rectangle(594,146,160,28,Red);canvas.centered(151,weekdays[weekday%7],font17,White);
  if(displayOptions.lunar)canvas.centered(183,frame::lunarText(date),font17,Black);
  if(displayOptions.lunar)canvas.centered(207,frame::solarTerm(date)+" · 宜开心玩耍",font14,Blue);
  if(anniversary)canvas.centered(229,"过去的今天",font14,Red);
  canvas.line(574,248,778,248,Black);
  if(displayOptions.weather){canvas.centered(255,std::string("今日天气 · ")+displayOptions.city,font14,Black);
  bool current=weather.available && weather.date==date.key();
  if(current){
    icon(canvas,weather.code,674,291);canvas.centered(323,weatherLabel(weather.code),font20,Black);
    snprintf(text,sizeof text,"%d° ~ %d°",weather.low,weather.high);canvas.centered(351,text,font26,Blue);
    if(weather.humidity>=0){snprintf(text,sizeof text,"湿度 %d%%",weather.humidity);canvas.centered(379,text,font14,Green);}
  }else canvas.centered(314,"天气未更新",font20,Black);
  bool tomorrowValid=current && weather.tomorrow.available && weather.tomorrow.date==frame::nextDate(date).key();
  if(tomorrowValid) {
    snprintf(text,sizeof text,"明日 %s %d°~%d°",weatherLabel(weather.tomorrow.code),weather.tomorrow.low,weather.tomorrow.high);
    canvas.centered(395,text,font14,Blue);
  }else canvas.centered(395,"明日天气未更新",font14,Black);
  }
  if(displayOptions.sensor){
    canvas.rectangle(570,375,212,20,White);
    if(displayOptions.sensorAvailable){snprintf(text,sizeof text,"室内 %.1f° %d%%",displayOptions.temperature,int(round(displayOptions.humidity)));canvas.centered(379,text,font14,Green);}
    else canvas.centered(379,"室内传感器未连接",font14,Black);
  }
  bool current=displayOptions.weather && weather.available && weather.date==date.key();
  canvas.rectangle(570,412,212,50,Yellow);
  bool batteryLow=frame::lowBattery(status.battery,displayOptions.lowBattery);
  bool photosLow=status.totalPhotos>0 && status.remainingPhotos>=0 && status.remainingPhotos<=displayOptions.reminder;
  if(batteryLow) {
    if(status.battery.percent>=0 && status.battery.percent<=100)snprintf(text,sizeof text,"电量 %d%%，请充电",status.battery.percent);
    else snprintf(text,sizeof text,"电量低，请充电");
    canvas.centered(415,text,font17,Red);
    if(photosLow){if(status.remainingPhotos==0)snprintf(text,sizeof text,"本轮已播完，请补充");else snprintf(text,sizeof text,"本轮剩 %d 张，请补充",status.remainingPhotos);canvas.centered(440,text,font14,Red);}
    else canvas.centered(440,"充电后继续欣赏照片",font14,Black);
  }else if(photosLow) {
    if(status.remainingPhotos==0)snprintf(text,sizeof text,"本轮已播完");else snprintf(text,sizeof text,"本轮剩 %d 张",status.remainingPhotos);
    canvas.centered(415,text,font17,Red);canvas.centered(440,"请向 NAS 补充新照片",font14,Black);
  }else {
    auto note=tip(weather,current);canvas.centered(418,note.first,font14,Black);canvas.centered(440,note.second,font14,Black);
  }
}
