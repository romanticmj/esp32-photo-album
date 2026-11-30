#include "app.h"
#include "webdav.h"
#include "font_assets.h"
#include "settings.h"
#include "portal_page.h"
#include <esp_system.h>
#include <WebServer.h>
#include <ESPmDNS.h>
#include <WiFi.h>
#include <ArduinoJson.h>

namespace {
bool validName(const String& name) {
  if(name.isEmpty() || name.length()>180 || name[0]=='.' || name.indexOf('/')>=0 || name.indexOf('\\')>=0 || name.indexOf("..")>=0)return false;
  for(unsigned i=0;i<name.length();++i)if(static_cast<uint8_t>(name[i])<32)return false;
  frame::Date date{};return frame::filenameDate(name.c_str(),date);
}
}
void uploadWindow(Board& board,Canvas& canvas,State& state,Catalog& catalog,frame::Date date,int weekday) {
  WiFi.persistent(false);WiFi.mode(WIFI_AP_STA);
  char suffix[13];snprintf(suffix,sizeof suffix,"%06lx",(unsigned long)(ESP.getEfuseMac()&0xffffff));String apName=String("PhotoAlbum-")+suffix;
  if(!WiFi.softAP(apName.c_str(),settings.setupPassword.c_str(),1,false,1))return;
  canvas.beginUi();canvas.rectangle(0,0,800,480,White);
  canvas.text(40,40,"PHOTO ALBUM / SETUP",font26,Black);
  canvas.text(40,110,"1. Connect your phone to Wi-Fi:",font20,Black);
  canvas.text(40,150,apName.c_str(),font26,Blue);
  canvas.text(40,200,std::string("Password: ")+settings.setupPassword.c_str(),font20,Black);
  canvas.text(40,270,"2. Open http://192.168.4.1",font26,Black);
  canvas.text(40,330,"3. Save settings and finish",font20,Black);
  canvas.text(40,400,"KEY: exit / Hold 3s: setup",font17,Black);
  canvas.endUi();board.refresh(canvas.buffer());
  SD_MMC.mkdir("/PIC");
  // Recover any interrupted replace; never remove the old file before a new upload validates.
  File directory=SD_MMC.open("/PIC");
  for(File f=directory.openNextFile();f;f=directory.openNextFile()) {
    String path=f.path();f.close();
    if(path.endsWith(".bak")) {String original=path.substring(0,path.length()-4);if(!SD_MMC.exists(original))SD_MMC.rename(path,original);else SD_MMC.remove(path);}
  }
  directory.close();
  WebServer server(80);File incoming;String destination,error;size_t bytes=0;bool done=false;uint32_t lastActivity=millis();
  char tokenBuffer[17];snprintf(tokenBuffer,sizeof tokenBuffer,"%08lx%08lx",(unsigned long)esp_random(),(unsigned long)esp_random());String token=tokenBuffer;
  const char* headers[]={"X-Album-Token"};server.collectHeaders(headers,1);
  auto localClient=[&](){IPAddress ip=server.client().remoteIP(),ap=WiFi.softAPIP();return ip[0]==ap[0] && ip[1]==ap[1] && ip[2]==ap[2];};
  auto authorized=[&](){return localClient() && server.header("X-Album-Token")==token;};
  server.on("/",HTTP_GET,[&](){if(!localClient()){server.send(403);return;}lastActivity=millis();server.send_P(200,"text/html; charset=utf-8",Page);});
  server.on("/finish",HTTP_POST,[&](){if(!authorized()){server.send(403);return;}server.send(200,"text/plain; charset=utf-8","设置已保存，正在恢复相框。");done=true;});
  server.on("/settings",HTTP_GET,[&](){
    if(!localClient()){server.send(403);return;}lastActivity=millis();DynamicJsonDocument doc(8192);writeSettings(doc.to<JsonObject>(),settings);doc["token"]=token;doc["width"]=config::kWidth;doc["height"]=config::kHeight;doc["max_jpeg_bytes"]=config::kMaxJpegBytes;doc["profile"]=config::kProfile;
    String body;serializeJson(doc,body);server.sendHeader("Cache-Control","no-store");server.send(200,"application/json; charset=utf-8",body);
  });
  server.on("/settings",HTTP_POST,[&](){
    if(!authorized()){server.send(403);return;}lastActivity=millis();DynamicJsonDocument doc(12288);Settings next=settings;
    bool ok=server.arg("plain").length()<=8192 && !deserializeJson(doc,server.arg("plain")) && parseSettings(doc.as<JsonObjectConst>(),next,true) && saveSettings(next);
    if(ok){state.attemptedDate=0;state.lastDaily=0;state.weather=Weather{};saveState(state,catalog);}
    server.send(ok?200:400,"text/plain; charset=utf-8",ok?"已保存到设备配置文件。":"保存失败，请检查字段范围和设备存储。");
  });
  server.on("/connect",HTTP_POST,[&](){
    if(!authorized()){server.send(403);return;}lastActivity=millis();WiFi.disconnect(false);WiFi.begin(settings.wifiSsid.c_str(),settings.wifiPassword.c_str());uint32_t start=millis();
    while(WiFi.status()!=WL_CONNECTED && millis()-start<20000)delay(50);
    server.send(WiFi.status()==WL_CONNECTED?200:400,"text/plain; charset=utf-8",WiFi.status()==WL_CONNECTED?"Wi-Fi 已连接。可以完成并恢复相框。":"连接失败，请检查 Wi-Fi 名称、密码和 2.4 GHz 网络。");
  });
  server.on("/upload",HTTP_POST,[&](){server.send(!authorized()?403:error.isEmpty()?200:400,"text/plain; charset=utf-8",error.isEmpty()?"已保存":error);},[&](){
    HTTPUpload& upload=server.upload();lastActivity=millis();
    if(!authorized()){error="Unauthorized";return;}
    if(upload.status==UPLOAD_FILE_START) {
      error="";bytes=0;destination="";
      if(!validName(upload.filename)){error="文件名需包含有效的 _YYYY-MM-DD.jpg 拍摄日期";return;}
      destination="/PIC/"+upload.filename;
      if(catalog.photos.size()>=config::kMaxPhotos && !SD_MMC.exists(destination)){error="照片数量已到上限";return;}
      SD_MMC.remove("/PIC/.upload.tmp");incoming=SD_MMC.open("/PIC/.upload.tmp",FILE_WRITE);
      if(!incoming)error="TF 卡无法写入";
    } else if(upload.status==UPLOAD_FILE_WRITE) {
      if(!error.isEmpty())return;bytes+=upload.currentSize;
      if(bytes>config::kMaxJpegBytes || incoming.write(upload.buf,upload.currentSize)!=upload.currentSize){error="文件过大或 TF 卡写入失败";incoming.close();}
    } else if(upload.status==UPLOAD_FILE_END) {
      if(incoming){incoming.flush();incoming.close();}
      if(error.isEmpty() && !decodeJpeg("/PIC/.upload.tmp",canvas))error=String("JPEG size required: ")+config::kWidth+"x"+config::kHeight;
      if(error.isEmpty()) {
        String backup=destination+".bak";SD_MMC.remove(backup);
        bool existed=SD_MMC.exists(destination);
        if(existed && !SD_MMC.rename(destination,backup))error="旧照片备份失败";
        if(error.isEmpty() && !SD_MMC.rename("/PIC/.upload.tmp",destination)) {
          error="照片保存失败";if(existed)SD_MMC.rename(backup,destination);
        }
        if(error.isEmpty()){SD_MMC.remove(backup);Catalog fresh;if(loadCatalog(fresh))catalog=std::move(fresh);}
      }
      SD_MMC.remove("/PIC/.upload.tmp");
    } else if(upload.status==UPLOAD_FILE_ABORTED){incoming.close();SD_MMC.remove("/PIC/.upload.tmp");error="上传中断";}
  });
  server.begin();
  while(!done && millis()-lastActivity<5*60*1000) {
    server.handleClient();
    if(!digitalRead(config::kKeyPin)) {delay(40);if(!digitalRead(config::kKeyPin)){while(!digitalRead(config::kKeyPin))delay(20);done=true;}}
    delay(5);
  }
  server.stop();WiFi.softAPdisconnect(true);
  if(incoming)incoming.close();SD_MMC.remove("/PIC/.upload.tmp");
  loadCatalog(catalog);loadState(state,catalog);
  // Manual update mode also allows an immediate NAS sync without re-fetching weather.
  disconnectWifi();
}
