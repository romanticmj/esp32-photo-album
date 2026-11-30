#pragma once
#include "sidebar.h"
#include <cstring>

struct LegacyWeather {int date=0,code=-1,low=0,high=0,humidity=-1;bool available=false;};
struct StoredHeaderV2 {uint32_t magic=0x46524132,count=0,currentId=0;int32_t lastDaily=0,attemptedDate=0;LegacyWeather weather;};
struct StoredHeader {uint32_t magic=0x46524133,count=0,currentId=0;int32_t lastDaily=0,attemptedDate=0;Weather weather;};
static_assert(sizeof(LegacyWeather)==24 && sizeof(StoredHeaderV2)==44,"Legacy NVS layout must remain compatible");
inline bool decodeStoredHeader(const std::vector<uint8_t>& blob,StoredHeader& head,size_t& headerSize,size_t maxPhotos) {
  if(blob.size()<sizeof(StoredHeaderV2)+4)return false;
  uint32_t magic;std::memcpy(&magic,blob.data(),4);
  if(magic==0x46524132) {
    StoredHeaderV2 old;std::memcpy(&old,blob.data(),sizeof old);headerSize=sizeof old;
    head=StoredHeader{};head.count=old.count;head.currentId=old.currentId;head.lastDaily=old.lastDaily;head.attemptedDate=old.attemptedDate;
    head.weather.date=old.weather.date;head.weather.code=old.weather.code;head.weather.low=old.weather.low;head.weather.high=old.weather.high;
    head.weather.humidity=old.weather.humidity;head.weather.available=old.weather.available;
  }else if(magic==0x46524133) {
    if(blob.size()<sizeof head+4)return false;
    std::memcpy(&head,blob.data(),sizeof head);headerSize=sizeof head;
  }else return false;
  uint32_t crc;std::memcpy(&crc,blob.data()+blob.size()-4,4);
  return head.count<=maxPhotos && blob.size()==headerSize+head.count*4+(head.count+7)/8+4 && frame::fnv(blob.data(),blob.size()-4)==crc;
}
