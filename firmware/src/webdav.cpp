#include "webdav.h"
#include "settings.h"
#include "webdav_core.h"
#include "tls_roots.h"
#include <HTTPClient.h>
#include <WiFiClientSecure.h>
#include <ArduinoJson.h>
#include <Preferences.h>
#include <esp_heap_caps.h>

namespace {
bool validConfig(const DavConfig& config) {
  return config.url.length()<=768 && (config.url.startsWith("http://") || config.url.startsWith("https://")) &&
         config.url.endsWith("/") && config.url.indexOf('@')<0 && config.url.indexOf('?')<0 && config.url.indexOf('#')<0 &&
         config.username.length()<=128 && config.password.length()<=256 && config.reserveMiB>=8 && config.reserveMiB<=1024;
}
bool beginHttp(HTTPClient& http,WiFiClient& plain,WiFiClientSecure& tls,const DavConfig& config,const String& url) {
  http.setConnectTimeout(8000);http.setTimeout(15000);http.useHTTP10(true);
  http.setFollowRedirects(HTTPC_DISABLE_FOLLOW_REDIRECTS);
  bool begun;
  if(url.startsWith("https://")){tls.setCACert(kWeatherRoots);begun=http.begin(tls,url);}
  else begun=http.begin(plain,url);
  if(begun && !config.username.isEmpty())http.setAuthorization(config.username.c_str(),config.password.c_str());
  return begun;
}
bool listing(const DavConfig& config,std::vector<frame::RemotePhoto>& photos) {
  WiFiClient plain;WiFiClientSecure tls;HTTPClient http;
  if(!beginHttp(http,plain,tls,config,config.url))return false;
  http.addHeader("Depth","1");http.addHeader("Content-Type","application/xml; charset=utf-8");
  String request="<?xml version=\"1.0\"?><d:propfind xmlns:d=\"DAV:\"><d:prop><d:resourcetype/><d:getcontentlength/></d:prop></d:propfind>";
  int status=http.sendRequest("PROPFIND",request);
  if(status!=207){Serial.printf("WebDAV listing HTTP %d; keeping cache\n",status);http.end();return false;}
  constexpr size_t Limit=2*1024*1024;
  int declared=http.getSize();if(declared>int(Limit)){http.end();return false;}
  auto buffer=static_cast<char*>(heap_caps_malloc(Limit+1,MALLOC_CAP_SPIRAM|MALLOC_CAP_8BIT));
  if(!buffer){http.end();return false;}
  size_t received=0;auto stream=http.getStreamPtr();uint32_t progress=millis();
  while((http.connected() || stream->available()) && received<Limit) {
    int available=stream->available();
    if(available>0){size_t count=std::min<size_t>(available,Limit-received);int read=stream->readBytes(buffer+received,count);if(read>0){received+=read;progress=millis();}}
    else{if(millis()-progress>15000)break;delay(5);}
    if(declared>=0 && received==size_t(declared))break;
  }
  http.end();buffer[received]=0;
  String path=config.url.substring(config.url.indexOf('/',config.url.indexOf("://")+3));
  bool ok=received>0 && (declared<0 || received==size_t(declared)) && frame::parseDavListing(buffer,received,path.c_str(),photos);
  free(buffer);return ok;
}
bool removeOldest() {
  Catalog catalog;loadCatalog(catalog);if(catalog.photos.empty())return false;
  const frame::Photo* smallest=nullptr;uint32_t minimum=UINT32_MAX;
  for(const auto& photo:catalog.photos) {uint32_t n;if(frame::sequence(photo.path.substr(photo.path.rfind('/')+1),n) && (!smallest || n<minimum)){minimum=n;smallest=&photo;}}
  if(!smallest)return false;
  Serial.printf("Rolling TF cache: removing %s\n",smallest->path.c_str());return SD_MMC.remove(smallest->path.c_str());
}
bool reserveSpace(uint64_t bytes,uint32_t reserveMiB) {
  uint64_t required=bytes+uint64_t(reserveMiB)*1024*1024;
  uint64_t totalBytes=SD_MMC.totalBytes(),usedBytes=SD_MMC.usedBytes();
  if(totalBytes==0 || usedBytes>totalBytes || totalBytes<required)return false;
  if(totalBytes-usedBytes<required) {
    Catalog reclaim;loadCatalog(reclaim);uint64_t possible=totalBytes-usedBytes;
    for(const auto& photo:reclaim.photos){File file=SD_MMC.open(photo.path.c_str());if(file){possible+=file.size();file.close();}}
    if(possible<required)return false; // Unrelated card files must not cause all photos to be deleted in vain.
  }
  for(int i=0;i<=config::kMaxPhotos;++i) {
    uint64_t total=SD_MMC.totalBytes(),used=SD_MMC.usedBytes();
    if(total==0 || total<required || used>total)return false;
    if(total-used>=required)return true;
    if(!removeOldest())return false;
  }
  return false;
}
bool download(const DavConfig& config,const frame::RemotePhoto& photo) {
  WiFiClient plain;WiFiClientSecure tls;HTTPClient http;
  String url=config.url+frame::percentEncode(photo.name).c_str();
  if(!beginHttp(http,plain,tls,config,url))return false;
  int status=http.GET();int expected=http.getSize();
  if(status!=200 || expected>config::kMaxJpegBytes){http.end();return false;}
  constexpr size_t Limit=config::kMaxJpegBytes;
  size_t capacity=expected>0?size_t(expected):Limit;
  auto buffer=static_cast<uint8_t*>(heap_caps_malloc(capacity,MALLOC_CAP_SPIRAM|MALLOC_CAP_8BIT));
  if(!buffer){http.end();return false;}
  size_t total=0;auto stream=http.getStreamPtr();uint32_t progress=millis();bool ok=true;
  while(http.connected() || stream->available()) {
    int count=stream->available();
    if(count>0){if(total==capacity){ok=false;break;}count=std::min<size_t>(count,capacity-total);int n=stream->readBytes(buffer+total,count);if(n>0){total+=n;progress=millis();}}
    else{if(millis()-progress>15000){ok=false;break;}delay(5);}
    if(expected>=0 && total==size_t(expected))break;
  }
  http.end();
  ok=ok && total>0 && (expected<0 || total==size_t(expected)) && (!photo.bytes || total==photo.bytes) && validateJpegBuffer(buffer,total);
  // Invalid or interrupted NAS images cannot evict old cache files. Validate in PSRAM first.
  if(ok)ok=reserveSpace(total,config.reserveMiB);
  if(ok) {
    Catalog sizeCheck;loadCatalog(sizeCheck);
    if(sizeCheck.photos.size()>=size_t(config::kMaxPhotos) && !SD_MMC.exists((String("/PIC/")+photo.name.c_str()).c_str()))ok=removeOldest();
  }
  if(ok) {
    SD_MMC.mkdir("/PIC");SD_MMC.remove("/PIC/.dav.tmp");File file=SD_MMC.open("/PIC/.dav.tmp",FILE_WRITE);
    ok=file && file.write(buffer,total)==total;if(file){file.flush();file.close();}
    if(ok) {
      File verify=SD_MMC.open("/PIC/.dav.tmp");uint32_t checksum=2166136261u;size_t count=0;uint8_t chunk[1024];
      if(verify){while(verify.available()){int n=verify.read(chunk,sizeof chunk);if(n<=0)break;count+=n;for(int i=0;i<n;++i)checksum=(checksum^chunk[i])*16777619u;}verify.close();}
      ok=count==total && checksum==frame::fnv(buffer,total);
    }
  }
  free(buffer);if(!ok)SD_MMC.remove("/PIC/.dav.tmp");return ok;
}
}
bool loadDavConfig(DavConfig& config) {
 config.url=settings.davUrl;config.username=settings.davUsername;config.password=settings.davPassword;config.reserveMiB=settings.reserveMiB;
 return settings.webdav && validConfig(config);
}
bool saveDavConfig(const DavConfig& config) {
 Settings next=settings;next.davUrl=config.url;next.davUsername=config.username;next.davPassword=config.password;next.reserveMiB=config.reserveMiB;next.webdav=!config.url.isEmpty();return saveSettings(next);
}
bool provisionConfigFromSerial() {
 Serial.println("FRAME_CONFIG_WAIT");uint32_t start=millis();
 while(millis()-start<15000) {
  if(Serial.available()) {
   String line=Serial.readStringUntil('\n');line.trim();if(!line.startsWith("FRAME_CONFIG ") || line.length()>8192)continue;
   DynamicJsonDocument doc(12288);Settings next=settings;
   bool ok=!deserializeJson(doc,line.substring(13)) && parseSettings(doc.as<JsonObjectConst>(),next) && saveSettings(next);
   Serial.println(ok?"FRAME_CONFIG_OK":"FRAME_CONFIG_ERROR");return ok;
  }delay(10);
 }
 return false;
}
bool syncNas(State& state,Catalog& catalog) {
  DavConfig config;if(!loadDavConfig(config))return false;
  std::vector<frame::RemotePhoto> remote;if(!listing(config,remote))return false;
  Preferences prefs;if(!prefs.begin("photo-frame",false))return false;
  String previous=prefs.getString("dav-source","");bool changed=!previous.isEmpty() && previous!=config.url;
  uint32_t maximum=0;
  if(!changed)for(const auto& photo:catalog.photos){uint32_t n;if(frame::sequence(photo.path.substr(photo.path.rfind('/')+1),n))maximum=std::max(maximum,n);}
  bool installed=false;
  if(!saveState(state,catalog)){prefs.end();return false;}
  for(const auto& photo:remote) {
    if(photo.sequence<=maximum)continue;
    // If one sequence fails, stop here. Advancing past it would permanently skip it.
    if(!download(config,photo)){Serial.printf("WebDAV photo failed: %s; stopping before advancing sequence\n",photo.name.c_str());break;}
    String destination=String("/PIC/")+photo.name.c_str(),backup=destination+".bak";
    SD_MMC.remove(backup);bool exists=SD_MMC.exists(destination);
    if(exists && !SD_MMC.rename(destination,backup)){SD_MMC.remove("/PIC/.dav.tmp");break;}
    if(!SD_MMC.rename("/PIC/.dav.tmp",destination)){if(exists)SD_MMC.rename(backup,destination);break;}
    SD_MMC.remove(backup);
    if(changed) {
      // First new image is validated and installed. Only now retire the old source cache.
      bool retired=true;
      for(const auto& old:catalog.photos)if(old.path!=destination.c_str() && SD_MMC.exists(old.path.c_str()) && !SD_MMC.remove(old.path.c_str()))retired=false;
      if(!retired){Serial.println("Source switch cache cleanup failed; source not committed");break;}
      state.currentId=0;state.used.clear();changed=false;previous=config.url;
      Catalog fresh;loadCatalog(fresh);state.used.assign((fresh.photos.size()+7)/8,0);catalog=std::move(fresh);
      saveState(state,catalog);prefs.putString("dav-source",config.url);
    }
    maximum=photo.sequence;installed=true;
    Serial.printf("NAS cache added %s\n",photo.name.c_str());
  }
  if(previous.isEmpty())prefs.putString("dav-source",config.url);
  prefs.end();
  Catalog fresh;loadCatalog(fresh);catalog=std::move(fresh);loadState(state,catalog);
  return installed;
}
