#pragma once
#include "core.h"
#include "graphics.h"
struct Forecast {
  int date=0, code=-1, low=0, high=0;
  bool available=false;
};
struct Weather {
  int date=0, code=-1, low=0, high=0, humidity=-1;
  bool available=false;
  Forecast tomorrow;
};
struct DisplayOptions {
 bool lunar=true,weather=true,sensor=false,sensorAvailable=false;
 float temperature=0,humidity=0;
 int reminder=7,lowBattery=20;
 std::string city="北京";
};
extern DisplayOptions displayOptions;
struct ScreenStatus {
  int totalPhotos=0, remainingPhotos=-1;
  frame::BatteryInfo battery;
};
void drawSidebar(Canvas& canvas,frame::Date date,int weekday,const Weather& weather,bool anniversary,const ScreenStatus& status={});
