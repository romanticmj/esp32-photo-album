#pragma once
#include "core.h"
#include <vector>
#include <string>
#include <limits>

namespace frame {
struct RemotePhoto {uint32_t sequence=0;std::string name;uint64_t bytes=0;};
inline bool sequence(const std::string& name,uint32_t& value) {
  uint64_t n=0;size_t i=0;
  while(i<name.size() && name[i]>='0' && name[i]<='9') {n=n*10+(name[i++]-'0');if(n>std::numeric_limits<uint32_t>::max())return false;}
  if(i==0 || i>=name.size() || name[i]!='_')return false;value=uint32_t(n);return true;
}
inline bool photoLess(const Photo& a,const Photo& b) {
  uint32_t x=0,y=0;bool ax=sequence(a.path.substr(a.path.rfind('/')+1),x),by=sequence(b.path.substr(b.path.rfind('/')+1),y);
  if(ax!=by)return ax;
  if(ax && x!=y)return x<y;
  return a.path<b.path;
}
inline std::string percentDecode(const std::string& text) {
  auto hex=[](char c)->int{if(c>='0' && c<='9')return c-'0';if(c>='a' && c<='f')return c-'a'+10;if(c>='A' && c<='F')return c-'A'+10;return -1;};
  std::string out;
  for(size_t i=0;i<text.size();++i) {
    if(text[i]=='%' && i+2<text.size()) {int a=hex(text[i+1]),b=hex(text[i+2]);if(a<0 || b<0)return {};out+=char(a*16+b);i+=2;}
    else out+=text[i];
  }
  return out;
}
inline std::string percentEncode(const std::string& text) {
  const char* digits="0123456789ABCDEF";std::string out;
  for(unsigned char c:text){if((c>='a'&&c<='z')||(c>='A'&&c<='Z')||(c>='0'&&c<='9')||c=='_'||c=='-'||c=='.'||c=='~')out+=c;else{out+='%';out+=digits[c>>4];out+=digits[c&15];}}
  return out;
}
inline bool directPhoto(const std::string& basePath,const std::string& href,std::string& name) {
  std::string base=percentDecode(basePath),path=percentDecode(href);
  if(base.empty() || path.size()<=base.size() || path.compare(0,base.size(),base)!=0)return false;
  name=path.substr(base.size());
  if(name.empty() || name.size()>180 || name[0]=='.' || name.find('/')!=std::string::npos || name.find('\\')!=std::string::npos || name.find("..")!=std::string::npos)return false;
  for(unsigned char c:name)if(c<32)return false;
  Date date{};uint32_t number;return filenameDate(name,date) && sequence(name,number);
}
bool parseDavListing(const char* xml,size_t len,const std::string& basePath,std::vector<RemotePhoto>& photos);
}
