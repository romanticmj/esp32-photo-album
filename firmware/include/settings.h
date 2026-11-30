#pragma once
#include <Arduino.h>
#include <ArduinoJson.h>
struct Settings {
 String wifiSsid,wifiPassword,setupPassword;
 String davUrl,davUsername,davPassword;
 String city="北京",timezone="CST-8",weatherTimezone="Asia/Shanghai";
 double latitude=39.9,longitude=116.4;
 int refreshHours=24,refreshHour=1,reserveMiB=32,reminder=7,lowBattery=20;
 bool lunar=true,weather=true,sensor=false,webdav=false;
};
extern Settings settings;
bool initSettings();
bool loadSettings();
bool saveSettings(const Settings& next);
bool parseSettings(JsonObjectConst object,Settings& next,bool patch=false);
void writeSettings(JsonObject object,const Settings& value,bool secrets=false);
