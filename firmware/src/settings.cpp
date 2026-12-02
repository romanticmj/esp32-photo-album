#include "settings.h"
#include <LittleFS.h>
#include <SD_MMC.h>
#include <esp_system.h>
#include <Preferences.h>
#include <cmath>
Settings settings;
namespace {
bool valid(const Settings& s) {
 bool hours=s.refreshHours==1 || s.refreshHours==3 || s.refreshHours==6 || s.refreshHours==12 || s.refreshHours==24;
 bool url=s.davUrl.isEmpty() || ((s.davUrl.startsWith("http://") || s.davUrl.startsWith("https://")) && s.davUrl.endsWith("/") && s.davUrl.indexOf('@')<0 && s.davUrl.indexOf('?')<0 && s.davUrl.indexOf('#')<0);
 return hours && s.refreshHour>=0 && s.refreshHour<24 && s.reserveMiB>=8 && s.reserveMiB<=1024 && s.reminder>=0 && s.reminder<=2000 && s.lowBattery>=5 && s.lowBattery<=50 && s.wifiSsid.length()<=32 && s.wifiPassword.length()<=64 && s.setupPassword.length()>=8 && s.setupPassword.length()<=63 && s.davUrl.length()<=768 && url && (!s.webdav || !s.davUrl.isEmpty()) && s.davUsername.length()<=128 && s.davPassword.length()<=256 && s.city.length()<=48 && s.timezone.length()>0 && s.timezone.length()<=64 && s.weatherTimezone.length()>0 && s.weatherTimezone.length()<=64 && std::isfinite(s.latitude) && std::isfinite(s.longitude) && s.latitude>=-90 && s.latitude<=90 && s.longitude>=-180 && s.longitude<=180;
}
bool readFile(fs::FS& fs,const char* name,Settings& s) {
 File f=fs.open(name);if(!f || f.size()>8192)return false;
 DynamicJsonDocument doc(12288);return !deserializeJson(doc,f) && parseSettings(doc.as<JsonObjectConst>(),s);
}
}
void writeSettings(JsonObject o,const Settings& s,bool secrets) {
 o["version"]=2;o["wifi_ssid"]=s.wifiSsid;o["webdav_url"]=s.davUrl;o["webdav_username"]=s.davUsername;o["webdav"]=s.webdav;
 o["reserve_mb"]=s.reserveMiB;o["refresh_hours"]=s.refreshHours;o["refresh_hour"]=s.refreshHour;o["lunar"]=s.lunar;o["weather"]=s.weather;o["sensor"]=s.sensor;
 o["city"]=s.city;o["latitude"]=s.latitude;o["longitude"]=s.longitude;o["timezone"]=s.timezone;o["weather_timezone"]=s.weatherTimezone;o["reminder_remaining"]=s.reminder;o["low_battery_percent"]=s.lowBattery;
 if(secrets){o["wifi_password"]=s.wifiPassword;o["webdav_password"]=s.davPassword;o["setup_password"]=s.setupPassword;}
}
bool parseSettings(JsonObjectConst o,Settings& s,bool patch) {
 if(o.isNull())return false;
 const char* strings[]={"wifi_ssid","wifi_password","setup_password","webdav_url","webdav_username","webdav_password","city","timezone","weather_timezone"};
 for(auto key:strings)if(o.containsKey(key) && !o[key].is<const char*>())return false;
 const char* ints[]={"refresh_hours","refresh_hour","reserve_mb","reminder_remaining","low_battery_percent"};
 for(auto key:ints)if(o.containsKey(key) && !o[key].is<int>())return false;
 const char* bools[]={"lunar","weather","sensor","webdav","clear_wifi_password","clear_webdav_password"};
 for(auto key:bools)if(o.containsKey(key) && !o[key].is<bool>())return false;
 for(auto key:{"latitude","longitude"})if(o.containsKey(key) && !o[key].is<double>())return false;
 #define STR(key,field) if(o.containsKey(key))s.field=o[key].as<String>()
 STR("wifi_ssid",wifiSsid);STR("webdav_url",davUrl);STR("webdav_username",davUsername);STR("city",city);STR("timezone",timezone);STR("weather_timezone",weatherTimezone);
 #undef STR
 for(int i=0;i<3;++i){const char* key=i==0?"wifi_password":i==1?"webdav_password":"setup_password";String value=o[key].as<String>();if(o.containsKey(key) && (!patch || !value.isEmpty())){if(i==0)s.wifiPassword=value;else if(i==1)s.davPassword=value;else s.setupPassword=value;}}
 if(o["clear_wifi_password"]==true)s.wifiPassword="";if(o["clear_webdav_password"]==true)s.davPassword="";
 #define VAL(key,field,type) if(o.containsKey(key))s.field=o[key].as<type>()
 VAL("refresh_hours",refreshHours,int);VAL("refresh_hour",refreshHour,int);VAL("reserve_mb",reserveMiB,int);VAL("reminder_remaining",reminder,int);VAL("low_battery_percent",lowBattery,int);
 VAL("lunar",lunar,bool);VAL("weather",weather,bool);VAL("sensor",sensor,bool);VAL("webdav",webdav,bool);VAL("latitude",latitude,double);VAL("longitude",longitude,double);
 #undef VAL
 if(!s.davUrl.isEmpty() && !s.davUrl.endsWith("/"))s.davUrl+='/';
 if(!patch && !o.containsKey("webdav"))s.webdav=!s.davUrl.isEmpty();
 if(s.setupPassword.isEmpty()){char password[17];snprintf(password,sizeof password,"%08lx%08lx",(unsigned long)esp_random(),(unsigned long)esp_random());s.setupPassword=password;}
 return valid(s);
}
bool saveSettings(const Settings& s) {
 if(!valid(s))return false;
 DynamicJsonDocument doc(12288);writeSettings(doc.to<JsonObject>(),s,true);
 LittleFS.remove("/frame-config.json.tmp");File file=LittleFS.open("/frame-config.json.tmp",FILE_WRITE);if(!file)return false;
 bool ok=serializeJson(doc,file)>0;file.flush();file.close();Settings verify;
 if(!ok || !readFile(LittleFS,"/frame-config.json.tmp",verify))return false;
 LittleFS.remove("/frame-config.json.bak");bool old=LittleFS.exists("/frame-config.json");
 if(old && !LittleFS.rename("/frame-config.json","/frame-config.json.bak"))return false;
 if(!LittleFS.rename("/frame-config.json.tmp","/frame-config.json")){if(old)LittleFS.rename("/frame-config.json.bak","/frame-config.json");return false;}
 LittleFS.remove("/frame-config.json.bak");settings=s;return true;
}
bool loadSettings() {
 Settings next;
 if(readFile(LittleFS,"/frame-config.json",next) || readFile(LittleFS,"/frame-config.json.bak",next)){settings=next;return true;}
 return false;
}
bool initSettings() {
 // Never format a filesystem containing configuration automatically.
 Preferences marker;if(!marker.begin("album-fs",false))return false;
 bool initialized=marker.getBool("ready",false);
 if(!LittleFS.begin(false,"/littlefs",10,"settings")){if(initialized || !LittleFS.begin(true,"/littlefs",10,"settings")){marker.end();return false;}}
 marker.putBool("ready",true);marker.end();
 if(loadSettings())return true;
 Settings next;if(SD_MMC.exists("/frame-config.json")){if(!readFile(SD_MMC,"/frame-config.json",next))return false;return saveSettings(next);}
 DynamicJsonDocument doc(64);if(!parseSettings(doc.to<JsonObject>(),next))return false;
 return saveSettings(next);
}
