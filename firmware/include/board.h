#pragma once
#include <Arduino.h>
#include <SPI.h>
#include <Wire.h>
#define XPOWERS_CHIP_AXP2101
#include <XPowersLib.h>
#include "config.h"
#include "core.h"

class Board {
 public:
  bool begin();
  bool clockRead(time_t& epoch);
  bool clockWrite(time_t epoch);
  bool refresh(const uint8_t* pixels);
  frame::BatteryInfo batteryInfo();
  bool readEnvironment(float& temperature,float& humidity);
  void peripheralsOff();
 private:
  XPowersPMU pmu;
  SPIClass spi{FSPI};
  bool pmuOk = false;
  void command(uint8_t c);
  void data(const uint8_t* bytes, size_t len);
  void reg(uint8_t c, std::initializer_list<uint8_t> bytes);
  bool ready(uint32_t timeoutMs = 60000);
};
