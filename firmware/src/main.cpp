#include "app.h"
#include "webdav.h"
#include "settings.h"
#include <Preferences.h>
#include "font_assets.h"
#include <esp_sleep.h>
#include <esp_heap_caps.h>
#include <sys/time.h>
#include <ctime>

namespace {
Board board;
time_t lastPhotoTime=0;
void options() {
 displayOptions.lunar=settings.lunar;displayOptions.weather=settings.weather;displayOptions.sensor=settings.sensor;
 displayOptions.city=settings.city.c_str();displayOptions.reminder=settings.reminder;displayOptions.lowBattery=settings.lowBattery;
 displayOptions.sensorAvailable=settings.sensor && board.readEnvironment(displayOptions.temperature,displayOptions.humidity);
}
void rememberPhoto() {lastPhotoTime=time(nullptr);Preferences p;if(p.begin("album-timing",false)){p.putLong64("photo",lastPhotoTime);p.end();}}

frame::Date currentDate(tm& local) {
  time_t now=time(nullptr);localtime_r(&now,&local);
  return {local.tm_year+1900,local.tm_mon+1,local.tm_mday};
}
void sleepUntilNext() {
  disconnectWifi();SD_MMC.end();board.peripheralsOff();
  tm local{};frame::Date date=currentDate(local);uint64_t seconds=3600;
  if(frame::valid(date)) {
    time_t now=time(nullptr);tm next=local;next.tm_hour=settings.refreshHour;next.tm_min=0;next.tm_sec=0;next.tm_isdst=-1;
    time_t target=mktime(&next);if(target<=now){next.tm_mday+=1;target=mktime(&next);}
    seconds=static_cast<uint64_t>(target-now);
    time_t photoTarget=lastPhotoTime+settings.refreshHours*3600;
    if(settings.refreshHours<24 && lastPhotoTime>0 && photoTarget>now)seconds=std::min<uint64_t>(seconds,photoTarget-now);
    if(settings.sensor)seconds=std::min<uint64_t>(seconds,3600-(now%3600));
  }
  uint32_t start=millis();while(!digitalRead(config::kKeyPin) && millis()-start<30000)delay(20);
  if(digitalRead(config::kKeyPin)) {
    esp_sleep_enable_ext0_wakeup(static_cast<gpio_num_t>(config::kKeyPin),0);
  }else seconds=std::min<uint64_t>(seconds,60); // Held button must not cause a render/wake storm.
  esp_sleep_enable_timer_wakeup(std::max<uint64_t>(seconds,1)*1000000ULL);
  Serial.printf("Sleeping for %llu seconds; KEY wakes for next photo\n",seconds);
  Serial.flush();esp_deep_sleep_start();
}
bool longPress() {
  if(digitalRead(config::kKeyPin))return false;
  uint32_t start=millis();
  while(!digitalRead(config::kKeyPin) && millis()-start<3000)delay(20);
  return !digitalRead(config::kKeyPin);
}
int currentPhoto(const Catalog& catalog,const State& state) {
  for(size_t i=0;i<catalog.ids.size();++i)if(catalog.ids[i]==state.currentId)return int(i);
  return -1;
}
bool nextPhoto(Canvas& canvas,State& state,const Catalog& catalog,frame::Date date,int weekday) {
  frame::Choice first=frame::choose(catalog.photos,state.used,date,currentPhoto(catalog,state));if(first.index<0)return false;
  std::vector<uint8_t> candidates=state.used;if(first.newRound)std::fill(candidates.begin(),candidates.end(),0);
  for(size_t attempt=0;attempt<catalog.photos.size();++attempt) {
    frame::Choice choice=frame::choose(catalog.photos,candidates,date,currentPhoto(catalog,state));
    if(choice.index<0 || choice.newRound)return false; // Remaining unread files failed validation.
    const auto& photo=catalog.photos[choice.index];
    if(decodeJpeg(photo.path,canvas)) {
      choice.newRound=first.newRound;
      auto prospective=state.used;frame::commit(prospective,choice);
      ScreenStatus status;status.totalPhotos=catalog.photos.size();status.remainingPhotos=frame::remaining(prospective,catalog.photos.size());status.battery=board.batteryInfo();
      drawSidebar(canvas,date,weekday,state.weather,choice.anniversary,status);
      if(!board.refresh(canvas.buffer())){Serial.println("Display refresh timeout; photo remains unread");return false;}
      choice.newRound=first.newRound;frame::commit(state.used,choice);state.currentId=catalog.ids[choice.index];rememberPhoto();
      Serial.printf("Displayed %s%s\n",photo.path.c_str(),choice.anniversary?" [past today]":"");return true;
    }
    Serial.printf("Invalid photo, not consumed: %s\n",photo.path.c_str());frame::mark(candidates,choice.index);
  }
  return false;
}
}
void setup() {
 Serial.setRxBufferSize(10000);Serial.begin(115200);delay(150);
 setenv("TZ",config::kTimezone,1);tzset();
 if(!board.begin()){Serial.println("Board initialization failed");sleepUntilNext();}
 if(psramFound())heap_caps_malloc_extmem_enable(4096);
 bool upload=longPress();auto wake=esp_sleep_get_wakeup_cause();bool button=wake==ESP_SLEEP_WAKEUP_EXT0;
 SD_MMC.setPins(config::kSdClk,config::kSdCmd,config::kSdD0);bool card=SD_MMC.begin("/sdcard",true,false,SDMMC_FREQ_DEFAULT);
 if(!initSettings()){Serial.println("Configuration storage unavailable; preserving files");sleepUntilNext();}
 bool provisioned=false;
 if(wake!=ESP_SLEEP_WAKEUP_TIMER && !button)provisioned=provisionConfigFromSerial();
 setenv("TZ",settings.timezone.c_str(),1);tzset();
 time_t rtc;if(board.clockRead(rtc)){timeval tv{rtc,0};settimeofday(&tv,nullptr);}
 Preferences timing;if(timing.begin("album-timing",true)){lastPhotoTime=timing.getLong64("photo",0);timing.end();}
 Catalog catalog;if(card){SD_MMC.mkdir("/PIC");loadCatalog(catalog);}
 State state;loadState(state,catalog);
 uint8_t* pixels=static_cast<uint8_t*>(heap_caps_malloc(config::kFramebufferBytes,MALLOC_CAP_SPIRAM|MALLOC_CAP_8BIT));
 if(!pixels){Serial.println("PSRAM framebuffer unavailable");sleepUntilNext();}
 memset(pixels,0x11,config::kFramebufferBytes);Canvas canvas(pixels);
 tm local{};frame::Date date=currentDate(local);
 bool portal=upload || settings.wifiSsid.isEmpty();
 if(portal){while(!digitalRead(config::kKeyPin))delay(20);uploadWindow(board,canvas,state,catalog,date,local.tm_wday);}
 setenv("TZ",settings.timezone.c_str(),1);tzset();date=currentDate(local);
 bool daily=frame::dailyDue(date,local.tm_hour,state.lastDaily,settings.refreshHour);
 bool needNetwork=daily || state.attemptedDate==0 || !frame::valid(date) || portal || provisioned;
 if(needNetwork) {
  bool connected=connectWifi();
  // On initial/power-on failure, show recoverable pairing instructions. Timer failures retain the photo.
  if(!connected && !portal && wake!=ESP_SLEEP_WAKEUP_TIMER && !button){uploadWindow(board,canvas,state,catalog,date,local.tm_wday);portal=true;setenv("TZ",settings.timezone.c_str(),1);tzset();connected=connectWifi();}
  if(connected){syncClock(board);date=currentDate(local);if(frame::valid(date)){
   if(settings.weather){Weather w;if(fetchWeather(w,date.key()))state.weather=w;}
   if(card && settings.webdav)syncNas(state,catalog);
  }}
 }
 disconnectWifi();date=currentDate(local);
 if(!frame::valid(date)){Serial.println("No trusted date; complete Wi-Fi setup with KEY");free(pixels);sleepUntilNext();}
 if(needNetwork)state.attemptedDate=date.key();
 daily=frame::dailyDue(date,local.tm_hour,state.lastDaily,settings.refreshHour);
 if(daily)state.lastDaily=date.key();
 if(!saveState(state,catalog)){Serial.println("State persistence failed");free(pixels);sleepUntilNext();}
 options();int current=currentPhoto(catalog,state);time_t now=time(nullptr);
 bool interval=settings.refreshHours<24 && (lastPhotoTime==0 || now<lastPhotoTime || now-lastPhotoTime>=settings.refreshHours*3600);
 if(!catalog.photos.empty()) {
  if(daily || button || interval || current<0)nextPhoto(canvas,state,catalog,date,local.tm_wday);
  else if(portal || provisioned || (settings.sensor && wake==ESP_SLEEP_WAKEUP_TIMER)) {
   if(decodeJpeg(catalog.photos[current].path,canvas)){
    ScreenStatus status;status.totalPhotos=catalog.photos.size();status.remainingPhotos=frame::remaining(state.used,catalog.photos.size());status.battery=board.batteryInfo();
    drawSidebar(canvas,date,local.tm_wday,state.weather,frame::anniversary(catalog.photos[current],date),status);board.refresh(canvas.buffer());
   }
  }
 }else{
  canvas.beginUi();canvas.rectangle(0,0,800,480,White);canvas.text(40,120,std::string("Add ")+std::to_string(config::kWidth)+" x "+std::to_string(config::kHeight)+" JPG to TF /PIC",font20,Black);
  canvas.text(40,180,"Hold KEY 3s for Wi-Fi upload",font20,Black);canvas.endUi();board.refresh(canvas.buffer());
 }
 saveState(state,catalog);free(pixels);sleepUntilNext();
}
void loop() {}
