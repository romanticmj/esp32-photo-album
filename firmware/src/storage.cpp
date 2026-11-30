#include "app.h"
#include "webdav_core.h"
#include "state_format.h"
#include <ArduinoJson.h>
#include <Preferences.h>
#include <map>
#include <cstring>

bool loadCatalog(Catalog& catalog) {
  std::map<std::string,frame::Date> dates;
  File index=SD_MMC.open("/photos.json");
  if(index && index.size()<=512*1024) {
    DynamicJsonDocument doc(index.size()*2+2048);
    if(!deserializeJson(doc,index)) {
      for(JsonObject row:doc["photos"].as<JsonArray>()) {
        const char* file=row["file"], *date=row["date"];
        if(!file || !date) continue;
        frame::Date d{};
        if(frame::filenameDate(std::string("_")+date+".jpg",d)) dates[file]=d;
      }
    }
  }
  index.close();
  File directory=SD_MMC.open("/PIC");
  if(!directory || !directory.isDirectory()) return false;
  Catalog next;
  for(File file=directory.openNextFile();file;file=directory.openNextFile()) {
    if(file.isDirectory()) { file.close(); continue; }
    std::string name=file.name();
    size_t slash=name.rfind('/'); if(slash!=std::string::npos) name=name.substr(slash+1);
    std::string lower=name; for(char& c:lower)c=char(tolower(static_cast<unsigned char>(c)));
    if(name.empty() || name[0]=='.' || (lower.size()<4) ||
       !(lower.substr(lower.size()-4)==".jpg" || (lower.size()>5 && lower.substr(lower.size()-5)==".jpeg"))) {file.close();continue;}
    frame::Date captured{};
    if(!frame::filenameDate(name,captured)) {
      auto found=dates.find(name); if(found!=dates.end()) captured=found->second;
    }
    if(!frame::valid(captured)) Serial.printf("No capture date for %s: sequential selection only\n",name.c_str());
    next.photos.push_back({"/PIC/"+name,captured});
    file.close();
    if(next.photos.size()>config::kMaxPhotos) {Serial.println("Too many photos");return false;}
  }
  directory.close();
  std::sort(next.photos.begin(),next.photos.end(),frame::photoLess);
  for(const auto& photo:next.photos) {
    uint32_t id=frame::fnv(reinterpret_cast<const uint8_t*>(photo.path.data()),photo.path.size());
    if(std::find(next.ids.begin(),next.ids.end(),id)!=next.ids.end()) { Serial.println("Duplicate photo ID");return false; }
    next.ids.push_back(id);
  }
  catalog=std::move(next);return !catalog.photos.empty();
}
bool loadState(State& state,const Catalog& catalog) {
  state=State{}; state.used.assign((catalog.photos.size()+7)/8,0);
  Preferences prefs; if(!prefs.begin("photo-frame",true)) return false;
  size_t n=prefs.getBytesLength("state");
  if(n<sizeof(StoredHeaderV2)+4 || n>20000) {prefs.end();return true;}
  std::vector<uint8_t> blob(n); prefs.getBytes("state",blob.data(),n); prefs.end();
  StoredHeader head;size_t headerSize=0;
  if(!decodeStoredHeader(blob,head,headerSize,config::kMaxPhotos))return false;
  state.currentId=head.currentId; state.lastDaily=head.lastDaily; state.attemptedDate=head.attemptedDate;state.weather=head.weather;
  const uint8_t* oldUsed=blob.data()+headerSize+head.count*4;
  // Adding files preserves history for existing filenames; new photos start unused.
  std::vector<uint32_t> oldIds(head.count);std::memcpy(oldIds.data(),blob.data()+headerSize,head.count*4);
  std::vector<uint8_t> oldBits(oldUsed,oldUsed+(head.count+7)/8);
  state.used=frame::restoreUsage(oldIds,oldBits,catalog.ids);
  return true;
}
bool saveState(const State& state,const Catalog& catalog) {
  StoredHeader head{};head.count=catalog.photos.size();head.currentId=state.currentId;
  head.lastDaily=state.lastDaily;head.attemptedDate=state.attemptedDate;head.weather=state.weather;
  size_t len=sizeof head+catalog.ids.size()*4+state.used.size()+4;
  std::vector<uint8_t> blob(len);
  std::memcpy(blob.data(),&head,sizeof head);
  std::memcpy(blob.data()+sizeof head,catalog.ids.data(),catalog.ids.size()*4);
  std::memcpy(blob.data()+sizeof head+catalog.ids.size()*4,state.used.data(),state.used.size());
  uint32_t crc=frame::fnv(blob.data(),len-4);std::memcpy(blob.data()+len-4,&crc,4);
  Preferences prefs;if(!prefs.begin("photo-frame",false))return false;
  size_t written=prefs.putBytes("state",blob.data(),len);prefs.end();return written==len;
}
