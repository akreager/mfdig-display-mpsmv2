#pragma once
#include <cstdint>
#define MSBFIRST 1
#define SPI_MODE0 0
struct SpiStub {
  void begin();
  void setHwCs(bool);
  void setBitOrder(std::uint8_t);
  void setDataMode(std::uint8_t);
  void setFrequency(std::uint32_t);
};
extern SpiStub SPI;
