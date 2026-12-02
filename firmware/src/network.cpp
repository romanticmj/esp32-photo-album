#include "app.h"
#include "settings.h"
#include "webdav_core.h"
#include "tls_roots.h"
#include <WiFi.h>
#include <WiFiClientSecure.h>
#include <HTTPClient.h>
#include <ArduinoJson.h>
#include <esp_sntp.h>
#include <sys/time.h>
#include <atomic>

namespace {std::atomic<bool> synced{false};void timeReady(timeval*){synced=true;}}
bool connectWifi() {
  if(WiFi.status()==WL_CONNECTED)return true;
  if(settings.wifiSsid.isEmpty())return false;
  WiFi.persistent(false); WiFi.mode(WIFI_STA);WiFi.begin(settings.wifiSsid.c_str(),settings.wifiPassword.c_str());
  uint32_t start=millis();
  while(WiFi.status()!=WL_CONNECTED && millis()-start<config::kWifiTimeoutMs)delay(100);
  if(WiFi.status()!=WL_CONNECTED){Serial.println("Wi-Fi connection failed");return false;}
  Serial.printf("Wi-Fi connected; address %s\n",WiFi.localIP().toString().c_str());return true;
}
bool syncClock(Board& board) {
  synced=false;sntp_set_time_sync_notification_cb(timeReady);
  configTzTime(settings.timezone.c_str(),"ntp.aliyun.com","cn.pool.ntp.org","time.cloudflare.com");
  uint32_t start=millis();while(!synced && millis()-start<config::kTimeTimeoutMs)delay(100);
  sntp_stop();
  time_t now=time(nullptr);tm local{};localtime_r(&now,&local);
  if(!synced || !frame::valid({local.tm_year+1900,local.tm_mon+1,local.tm_mday}))return false;
  if(!board.clockWrite(now))Serial.println("RTC write failed; ESP32 RTC retains synchronized time");
  return true;
}
bool fetchWeather(Weather& weather,int date) {
  WiFiClient client;client.setTimeout(12); // Public forecast endpoint; TLS 1.2 stalls on this network.
  HTTPClient http;http.setConnectTimeout(8000);http.setTimeout(12000);http.useHTTP10(true);
  String url="http://api.open-meteo.com/v1/forecast?latitude="+String(settings.latitude,5)+"&longitude="+String(settings.longitude,5)+"&daily=weather_code,temperature_2m_max,temperature_2m_min,relative_humidity_2m_mean&timezone="+String(frame::percentEncode(settings.weatherTimezone.c_str()).c_str())+"&forecast_days=2";
  if(!http.begin(client,url))return false;
  int status=http.GET();if(status!=200){Serial.printf("Weather HTTP %d\n",status);http.end();return false;}
  DynamicJsonDocument doc(12288);
  auto error=deserializeJson(doc,http.getStream());http.end();if(error)return false;
  char expected[11];snprintf(expected,sizeof expected,"%04d-%02d-%02d",date/10000,(date/100)%100,date%100);
  JsonArray dates=doc["daily"]["time"].as<JsonArray>();int selected=-1;
  for(size_t i=0;i<dates.size();++i)if(dates[i].is<const char*>() && strcmp(dates[i],expected)==0){selected=int(i);break;}
  if(selected<0)return false;
  JsonVariant code=doc["daily"]["weather_code"][selected],lo=doc["daily"]["temperature_2m_min"][selected],hi=doc["daily"]["temperature_2m_max"][selected];
  if(code.isNull() || lo.isNull() || hi.isNull())return false;
  Weather next{};next.date=date;next.code=code.as<int>();next.low=int(round(lo.as<float>()));next.high=int(round(hi.as<float>()));
  JsonVariant humidity=doc["daily"]["relative_humidity_2m_mean"][selected];
  next.humidity=humidity.isNull()?-1:int(round(humidity.as<float>()));next.available=true;
  frame::Date tomorrow=frame::nextDate({date/10000,(date/100)%100,date%100});
  snprintf(expected,sizeof expected,"%04d-%02d-%02d",tomorrow.year,tomorrow.month,tomorrow.day);
  for(size_t i=0;i<dates.size();++i) {
    if(!dates[i].is<const char*>() || strcmp(dates[i],expected)!=0)continue;
    JsonVariant forecastCode=doc["daily"]["weather_code"][i],forecastLow=doc["daily"]["temperature_2m_min"][i],forecastHigh=doc["daily"]["temperature_2m_max"][i];
    if(forecastCode.isNull() || forecastLow.isNull() || forecastHigh.isNull())break;
    next.tomorrow.date=tomorrow.key();next.tomorrow.code=forecastCode.as<int>();
    next.tomorrow.low=int(round(forecastLow.as<float>()));next.tomorrow.high=int(round(forecastHigh.as<float>()));next.tomorrow.available=true;break;
  }
  weather=next;Serial.printf("Weather updated for %s (%.5f, %.5f): %d, %d~%d C; tomorrow %d~%d C\n",settings.city.c_str(),settings.latitude,settings.longitude,next.date,next.low,next.high,next.tomorrow.low,next.tomorrow.high);return true;
}
void disconnectWifi(){sntp_stop();WiFi.disconnect(true);WiFi.mode(WIFI_OFF);}
