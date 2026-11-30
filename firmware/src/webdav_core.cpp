#include "config.h"
#include "webdav_core.h"
#include "tinyxml2.h"
#include <cstring>

namespace frame {
namespace {
const char* localName(const char* name) {const char* colon=strchr(name,':');return colon?colon+1:name;}
const tinyxml2::XMLElement* find(const tinyxml2::XMLElement* root,const char* name) {
  if(!root)return nullptr;
  if(strcmp(localName(root->Name()),name)==0)return root;
  for(auto child=root->FirstChildElement();child;child=child->NextSiblingElement())if(auto match=find(child,name))return match;
  return nullptr;
}
}
bool parseDavListing(const char* xml,size_t len,const std::string& basePath,std::vector<RemotePhoto>& photos) {
  tinyxml2::XMLDocument doc;if(doc.Parse(xml,len)!=tinyxml2::XML_SUCCESS)return false;
  auto root=doc.RootElement();if(!root || strcmp(localName(root->Name()),"multistatus")!=0)return false;
  std::vector<RemotePhoto> found;
  for(auto response=root->FirstChildElement();response;response=response->NextSiblingElement()) {
    if(strcmp(localName(response->Name()),"response")!=0 || find(response,"collection"))continue;
    auto href=find(response,"href");if(!href || !href->GetText())continue;
    auto status=find(response,"status");if(status && status->GetText() && !strstr(status->GetText()," 200 "))continue;
    std::string path=href->GetText();
    // PROPFIND may return an absolute URL; it must still resolve to this exact directory.
    size_t scheme=path.find("://");if(scheme!=std::string::npos){size_t slash=path.find('/',scheme+3);if(slash==std::string::npos)continue;path=path.substr(slash);}
    std::string name;if(!directPhoto(basePath,path,name))continue;
    RemotePhoto photo;photo.name=name;sequence(name,photo.sequence);
    auto size=find(response,"getcontentlength");if(size && size->GetText())photo.bytes=strtoull(size->GetText(),nullptr,10);
    if(photo.bytes>config::kMaxJpegBytes)continue;
    found.push_back(std::move(photo));
    if(found.size()>10000)return false;
  }
  std::sort(found.begin(),found.end(),[](const RemotePhoto&a,const RemotePhoto&b){return a.sequence==b.sequence?a.name<b.name:a.sequence<b.sequence;});
  photos=std::move(found);return true;
}
}
