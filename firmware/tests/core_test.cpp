#include "core.h"
#include "webdav_core.h"
#include "calendar.h"
#include "sidebar.h"
#include "config.h"
#include "state_format.h"
#include <cassert>
#include <fstream>
#include <iostream>
#include <cstring>

int main(int argc,char** argv) {
  using namespace frame;
  Date d;assert(filenameDate("001_甲_2025-01-01.jpg",d) && d.key()==20250101);
  assert(filenameDate("9999_乙_2024-02-29.JPEG",d));
  assert(!filenameDate("001_甲_2025-02-29.jpg",d));assert(!filenameDate("x2025-01-01.jpg",d));
  assert(!filenameDate("001_甲_2025-01-01.jpg.tmp",d));
  assert(days({1970,1,1})==0);assert(days({2000,3,1})-days({2000,2,28})==2);
  assert(nextDate({2026,12,31}).key()==20270101);
  assert(nextDate({2024,2,28}).key()==20240229);
  assert(nextDate({2024,2,29}).key()==20240301);
  uint32_t n;assert(sequence("00012_甲_2025-01-01.jpg",n) && n==12);assert(!sequence("42949672960_x.jpg",n));
  std::vector<Photo> order={{"/photos/10_x.jpg",{}},{"/photos/2_x.jpg",{}},{"/photos/1_x.jpg",{}}};
  std::sort(order.begin(),order.end(),photoLess);assert(order[0].path=="/photos/1_x.jpg" && order[1].path=="/photos/2_x.jpg");
  std::vector<Photo> photos={{"001",{2025,10,1}},{"002",{2024,1,1}},{"003",{2023,10,1}}};
  std::vector<uint8_t> bits(1,0);Date today{2026,10,1};
  Choice a=choose(photos,bits,today);assert(a.index==0 && a.anniversary && !a.newRound);
  // A failed display never calls commit: retry is the same unread photo.
  assert(choose(photos,bits,today).index==0);commit(bits,a);
  assert(remaining(bits,photos.size())==2);
  Choice b=choose(photos,bits,today);assert(b.index==2 && b.anniversary);commit(bits,b);
  Choice c=choose(photos,bits,today);assert(c.index==1 && !c.anniversary);commit(bits,c);
  assert(remaining(bits,photos.size())==0);
  assert(choose(photos,bits,today).newRound);commit(bits,choose(photos,bits,today));
  assert(used(bits,0) && !used(bits,1) && !used(bits,2));
  assert(remaining(bits,photos.size())==2);
  assert(remaining({},9)==-1);
  // Alternating people overrides the global chronological order, without renaming files.
  std::vector<Photo> family={{"/PIC/001_甲_2020-01-01.jpg",{2020,1,1}},
    {"/PIC/002_甲_2020-01-02.jpg",{2020,1,2}},
    {"/PIC/003_甲_2020-01-03.jpg",{2020,1,3}},
    {"/PIC/004_乙_2021-12-01.jpg",{2021,12,1}},
    {"/PIC/005_乙_2021-12-03.jpg",{2021,12,3}}};
  assert(photoPerson(family[0])=="甲" && photoPerson(family[3])=="乙");
  std::vector<uint8_t> familyUsed(1,0);int previous=-1;
  const int expected[]={0,3,1,4,2};
  for(int want:expected){auto choice=choose(family,familyUsed,{2026,12,2},previous);assert(choice.index==want);commit(familyUsed,choice);previous=choice.index;}
  auto rollover=choose(family,familyUsed,{2026,12,2},previous);assert(rollover.newRound && rollover.index==3);
  familyUsed={1};auto birthday=choose(family,familyUsed,{2026,12,3},0);assert(birthday.index==4 && birthday.anniversary);
  familyUsed={0};auto otherPerson=choose(family,familyUsed,{2026,1,2},0);assert(otherPerson.index==3 && !otherPerson.anniversary);
  // A failed display does not consume the selected person's photograph.
  assert(choose(family,familyUsed,{2026,1,2},0).index==otherPerson.index);
  assert(photoPerson({"plain.jpg",{}}).empty());
  BatteryInfo battery;battery.present=true;battery.percent=20;battery.millivolts=3650;
  assert(lowBattery(battery));battery.percent=21;assert(!lowBattery(battery));
  battery.percent=20;battery.externalPower=true;assert(!lowBattery(battery));
  battery.externalPower=false;battery.charging=true;assert(!lowBattery(battery));
  battery.charging=false;battery.present=false;assert(!lowBattery(battery));
  battery.present=true;battery.percent=0;battery.millivolts=4100;assert(!lowBattery(battery));
  battery.percent=-1;battery.millivolts=3400;assert(lowBattery(battery));
  battery.millivolts=0;assert(!lowBattery(battery));
  assert(!dailyDue(today,0,0));assert(dailyDue(today,1,0));assert(!dailyDue(today,23,today.key()));
  auto restored=restoreUsage({10,20,30},{5},{20,30,40});assert(!used(restored,0) && used(restored,1) && !used(restored,2));
  StoredHeaderV2 old;old.count=3;old.currentId=20;old.lastDaily=20261001;old.weather.date=20261001;old.weather.available=true;
  std::vector<uint8_t> persisted(sizeof old+12+1+4);std::memcpy(persisted.data(),&old,sizeof old);
  uint32_t oldIds[]={10,20,30};std::memcpy(persisted.data()+sizeof old,oldIds,12);persisted[sizeof old+12]=5;
  uint32_t crc=fnv(persisted.data(),persisted.size()-4);std::memcpy(persisted.data()+persisted.size()-4,&crc,4);
  StoredHeader migrated;size_t headerSize=0;
  assert(decodeStoredHeader(persisted,migrated,headerSize,2000));
  assert(headerSize==sizeof old && migrated.currentId==20 && migrated.lastDaily==20261001 && migrated.weather.available && !migrated.weather.tomorrow.available);
  assert(persisted[headerSize+12]==5); // Read history is still at the correct old offset.
  migrated.weather.tomorrow={20261002,0,-2,16,true};
  std::vector<uint8_t> current(sizeof migrated+12+1+4);std::memcpy(current.data(),&migrated,sizeof migrated);
  std::memcpy(current.data()+sizeof migrated,persisted.data()+sizeof old,13);crc=fnv(current.data(),current.size()-4);std::memcpy(current.data()+current.size()-4,&crc,4);
  assert(decodeStoredHeader(current,migrated,headerSize,2000) && migrated.weather.tomorrow.date==20261002 && migrated.weather.tomorrow.available);
  current.back()^=1;assert(!decodeStoredHeader(current,migrated,headerSize,2000));
  assert(lunarText({2026,2,17})=="丙午年 正月初一");assert(lunarText({2025,7,25})=="乙巳年 闰六月初一");
  assert(solarTerm({2026,11,29})=="小雪");
  std::string base="/public/%E5%85%AC%E5%85%B1%E5%88%86%E7%BB%84/album/",name;
  assert(directPhoto(base,base+"006_%E7%94%B2_2025-01-01.jpg",name));assert(name=="006_甲_2025-01-01.jpg");
  assert(!directPhoto(base,base+"sub/006_x_2025-01-01.jpg",name));assert(!directPhoto(base,base+"..%2F006_x_2025-01-01.jpg",name));
  assert(percentDecode(percentEncode("001_乙_2025-01-01.jpg"))=="001_乙_2025-01-01.jpg");
  const char* xml=R"XML(<d:multistatus xmlns:d="DAV:">
    <d:response><d:href>/album/</d:href><d:propstat><d:prop><d:resourcetype><d:collection/></d:resourcetype></d:prop><d:status>HTTP/1.1 200 OK</d:status></d:propstat></d:response>
    <d:response><d:href>/album/010_%E7%94%B2_2025-01-01.jpg</d:href><d:propstat><d:prop><d:getcontentlength>42</d:getcontentlength></d:prop><d:status>HTTP/1.1 200 OK</d:status></d:propstat></d:response>
    <d:response><d:href>/album/002_x_2025-01-02.jpg</d:href><d:propstat><d:prop><d:getcontentlength>52</d:getcontentlength></d:prop><d:status>HTTP/1.1 200 OK</d:status></d:propstat></d:response>
    <d:response><d:href>/outside/003_x_2025-01-03.jpg</d:href></d:response>
    <d:response><d:href>/album/004_x_2025-01-04.jpg</d:href><d:status>HTTP/1.1 404 Not Found</d:status></d:response>
  </d:multistatus>)XML";
  std::vector<RemotePhoto> remote;assert(parseDavListing(xml,strlen(xml),"/album/",remote));assert(remote.size()==2 && remote[0].sequence==2 && remote[1].sequence==10);
  assert(!parseDavListing("<broken",7,"/album/",remote));assert(remote.size()==2);
  std::vector<uint8_t> pixels(800*480/2,0x11);Canvas canvas(pixels.data());
  Weather w;w.available=true;w.date=20261001;w.code=2;w.low=5;w.high=14;w.humidity=45;
  w.tomorrow={20261002,0,-2,16,true};
  drawSidebar(canvas,{2026,10,1},4,w,true);
  // Exercise both reminders at their boundaries; alerts must stay inside the sidebar.
  ScreenStatus alert;alert.totalPhotos=730;alert.remainingPhotos=7;
  alert.battery.present=true;alert.battery.percent=20;alert.battery.millivolts=3650;
  drawSidebar(canvas,{2026,10,1},4,w,true,alert);
  for(int y=0;y<480;++y)for(int x=0;x<800;++x) {
    int xx=config::kRotate180?799-x:x,yy=config::kRotate180?479-y:y;
    int color=(pixels[yy*400+xx/2]>>(xx%2?0:4))&15;
    if(x<557 || x>=790 || y<16 || y>=464)assert(color==White);
  }
  if(argc>1) {
    std::ofstream out(argv[1],std::ios::binary);out<<"P6\n800 480\n255\n";
    const uint8_t colors[][3]={{28,28,32},{236,236,228},{232,210,40},{180,30,30},{0,0,0},{40,80,170},{50,110,60}};
    for(int y=0;y<480;++y)for(int x=0;x<800;++x){int xx=799-x,yy=479-y;int color=(pixels[yy*400+xx/2]>>(xx%2?0:4))&15;out.write(reinterpret_cast<const char*>(colors[color]),3);}
  }
  std::cout<<"PASS: filename dates, numeric order, read-once cycles, anniversary priority, failed-display retry, daily gate, remapped history, lunar leap month, WebDAV paths, remaining-photo count, battery validity/USB checks and alert boundaries\n";
}
