#pragma once
#include "core.h"
#include "calendar_assets.h"
#include <string>

namespace frame {
inline std::string lunarText(Date date) {
  int day=days(date), yi=-1;
  for(size_t i=0;i<sizeof(kLunarYears)/sizeof(kLunarYears[0]);++i) {
    if(kLunarYears[i].start>day) break; yi=int(i);
  }
  if(yi<0 || !valid(date)) return "农历未更新";
  int offset=day-kLunarYears[yi].start;
  const auto& row=kLunarYears[yi];
  int count=row.leap?13:12, slot=0;
  for(;slot<count;++slot) { int n=29+((row.months>>slot)&1); if(offset<n) break; offset-=n; }
  if(slot==count) return "农历未更新";
  bool isLeap=row.leap && slot==row.leap;
  int month=slot+1-(row.leap && slot>=row.leap);
  const char* stems[]={"甲","乙","丙","丁","戊","己","庚","辛","壬","癸"};
  const char* branches[]={"子","丑","寅","卯","辰","巳","午","未","申","酉","戌","亥"};
  const char* months[]={"正","二","三","四","五","六","七","八","九","十","冬","腊"};
  const char* nums[]={"一","二","三","四","五","六","七","八","九","十"};
  int year=yi+kFirstLunarYear, n=offset+1;
  std::string out=std::string(stems[(year-4)%10])+branches[(year-4)%12]+"年 "+(isLeap?"闰":"")+months[month-1]+"月";
  if(n==10) out+="初十";
  else if(n==20) out+="二十";
  else if(n==30) out+="三十";
  else out+=std::string(n<10?"初":n<20?"十":"廿")+nums[(n-1)%10];
  return out;
}
inline std::string solarTerm(Date date) {
  int day=days(date), index=-1;
  for(const auto& term:kSolarTerms) { if(term.day>day) break; index=term.index; }
  return index<0?"":kTermNames[index];
}
}
