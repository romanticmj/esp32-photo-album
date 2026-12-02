#pragma once
#include "app.h"
#include <Arduino.h>

struct DavConfig {String url,username,password;uint32_t reserveMiB=32;};
bool loadDavConfig(DavConfig& config);
bool saveDavConfig(const DavConfig& config);
bool syncNas(State& state,Catalog& catalog);
bool validateJpeg(const std::string& path);
bool validateJpegBuffer(uint8_t* data,size_t size);
bool provisionConfigFromSerial();
