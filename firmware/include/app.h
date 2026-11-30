#pragma once
#include "core.h"
#include "board.h"
#include "graphics.h"
#include "sidebar.h"
#include <Arduino.h>
#include <SD_MMC.h>
#include <vector>

struct State {
  int lastDaily=0, attemptedDate=0;
  uint32_t currentId=0;
  Weather weather;
  std::vector<uint8_t> used;
};
struct Catalog {
  std::vector<frame::Photo> photos;
  std::vector<uint32_t> ids;
};
bool loadCatalog(Catalog& catalog);
bool loadState(State& state,const Catalog& catalog);
bool saveState(const State& state,const Catalog& catalog);
bool connectWifi();
bool syncClock(Board& board);
bool fetchWeather(Weather& weather,int date);
void disconnectWifi();
bool decodeJpeg(const std::string& path,Canvas& canvas);
void uploadWindow(Board& board,Canvas& canvas,State& state,Catalog& catalog,frame::Date date,int weekday);
