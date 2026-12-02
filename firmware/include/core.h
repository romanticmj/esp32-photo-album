#pragma once
#include <algorithm>
#include <cstdint>
#include <string>
#include <vector>
#include <cstdlib>
#include <cctype>

namespace frame {
struct BatteryInfo {
  bool present=false, externalPower=false, charging=false;
  int percent=-1, millivolts=0;
};
inline bool lowBattery(const BatteryInfo& battery,int threshold=20) {
  if(!battery.present || battery.externalPower || battery.charging || battery.millivolts<2500 || battery.millivolts>4500)return false;
  // An uninitialized gauge may report 0% on a well-charged cell. Do not create a false alert.
  if(battery.percent==0 && battery.millivolts>3700)return false;
  if(battery.percent>=0 && battery.percent<=100)return battery.percent<=threshold;
  return battery.millivolts<=3500;
}
struct Date {
  int year = 0, month = 0, day = 0;
  int key() const { return year * 10000 + month * 100 + day; }
};
inline bool leap(int y) { return y % 4 == 0 && (y % 100 != 0 || y % 400 == 0); }
inline bool valid(Date d) {
  static const int lengths[] = {0,31,28,31,30,31,30,31,31,30,31,30,31};
  return d.year >= 2000 && d.year <= 2099 && d.month >= 1 && d.month <= 12 &&
         d.day >= 1 && d.day <= lengths[d.month] + (d.month == 2 && leap(d.year));
}
inline Date nextDate(Date d) {
  static const int lengths[] = {0,31,28,31,30,31,30,31,31,30,31,30,31};
  if(!valid(d))return {};
  if(++d.day>lengths[d.month]+(d.month==2 && leap(d.year))) {d.day=1;if(++d.month>12){d.month=1;++d.year;}}
  return d;
}
inline int days(Date d) {
  int y = d.year - (d.month <= 2);
  int era = (y >= 0 ? y : y - 399) / 400;
  unsigned yoe = unsigned(y - era * 400);
  unsigned doy = (153 * (d.month + (d.month > 2 ? -3 : 9)) + 2) / 5 + d.day - 1;
  unsigned doe = yoe * 365 + yoe / 4 - yoe / 100 + doy;
  return era * 146097 + int(doe) - 719468;
}
struct Photo { std::string path; Date captured; };
inline bool filenameDate(const std::string& filename, Date& date) {
  size_t dot=filename.rfind('.');
  if(dot==std::string::npos || dot<11) return false;
  std::string ext=filename.substr(dot);
  for(char& ch:ext) ch=char(std::tolower(static_cast<unsigned char>(ch)));
  if(ext!=".jpg" && ext!=".jpeg") return false;
  size_t start=dot-10;
  if(filename[start-1]!='_' || filename[start+4]!='-' || filename[start+7]!='-') return false;
  for(size_t i=0;i<10;++i) if(i!=4 && i!=7 && !std::isdigit(static_cast<unsigned char>(filename[start+i]))) return false;
  Date parsed{std::atoi(filename.substr(start,4).c_str()),std::atoi(filename.substr(start+5,2).c_str()),std::atoi(filename.substr(start+8,2).c_str())};
  if(!valid(parsed)) return false;
  date=parsed; return true;
}
struct Choice { int index = -1; bool anniversary = false; bool newRound = false; };
inline bool anniversary(const Photo& p, Date today) {
  return valid(p.captured) && p.captured.year <= today.year &&
         p.captured.month == today.month && p.captured.day == today.day;
}
inline bool used(const std::vector<uint8_t>& bits, size_t i) {
  return (bits[i / 8] & (1u << (i % 8))) != 0;
}
inline void mark(std::vector<uint8_t>& bits, size_t i) { bits[i / 8] |= 1u << (i % 8); }
inline int remaining(const std::vector<uint8_t>& bits,size_t count) {
  if(bits.size()!=(count+7)/8)return -1;
  int n=0;for(size_t i=0;i<count;++i)if(!used(bits,i))++n;return n;
}
inline std::string photoPerson(const Photo& photo) {
  size_t slash=photo.path.rfind('/');std::string name=photo.path.substr(slash==std::string::npos?0:slash+1);
  size_t first=name.find('_'),last=name.rfind('_');Date captured;
  if(first==std::string::npos || first==last || !filenameDate(name,captured))return {};
  return name.substr(first+1,last-first-1);
}
// Pure selection: do not consume a photo until the hardware refresh succeeds.
inline Choice choose(const std::vector<Photo>& photos, const std::vector<uint8_t>& bits, Date today, int previousIndex=-1) {
  Choice c;
  if (photos.empty() || bits.size() != (photos.size() + 7) / 8) return c;
  bool all = true;
  for (size_t i = 0; i < photos.size(); ++i) if (!used(bits, i)) { all = false; break; }
  c.newRound = all;
  std::string previous=previousIndex>=0 && size_t(previousIndex)<photos.size()?photoPerson(photos[previousIndex]):std::string{};
  bool alternate=false;
  if(!previous.empty())for(size_t i=0;i<photos.size();++i) {
    std::string person=photoPerson(photos[i]);
    if((all || !used(bits,i)) && !person.empty() && person!=previous){alternate=true;break;}
  }
  auto eligible=[&](size_t i){return (all || !used(bits,i)) && (!alternate || (!photoPerson(photos[i]).empty() && photoPerson(photos[i])!=previous));};
  for (size_t i = 0; i < photos.size(); ++i)
    if (eligible(i) && anniversary(photos[i], today)) {
      c.index = int(i); c.anniversary = true; return c;
    }
  for (size_t i = 0; i < photos.size(); ++i) if (eligible(i)) { c.index = int(i); return c; }
  return c;
}
inline void commit(std::vector<uint8_t>& bits, Choice c) {
  if (c.index < 0) return;
  if (c.newRound) std::fill(bits.begin(), bits.end(), 0);
  mark(bits, size_t(c.index));
}
inline std::vector<uint8_t> restoreUsage(const std::vector<uint32_t>& oldIds,const std::vector<uint8_t>& oldBits,const std::vector<uint32_t>& newIds) {
  std::vector<uint8_t> result((newIds.size()+7)/8,0);
  if(oldBits.size()!=(oldIds.size()+7)/8)return result;
  for(size_t i=0;i<newIds.size();++i)for(size_t j=0;j<oldIds.size();++j)
    if(newIds[i]==oldIds[j] && used(oldBits,j))mark(result,i);
  return result;
}
inline bool dailyDue(Date today, int hour, int lastDaily, int refreshHour = 1) {
  return valid(today) && hour >= refreshHour && today.key() != lastDaily;
}
inline uint32_t fnv(const uint8_t* data, size_t len) {
  uint32_t hash = 2166136261u;
  for (size_t i = 0; i < len; ++i) hash = (hash ^ data[i]) * 16777619u;
  return hash;
}
}
