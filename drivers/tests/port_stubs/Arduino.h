#pragma once
#include <cstdint>
#include <cstddef>
#define IRAM_ATTR
#define OUTPUT 1
#define INPUT_PULLUP 2
#define FALLING 2
#define CHANGE 3
#define SPECIAL 0xf8
#define SERIAL_8N1 0x1c
#define SERIAL_FULL 0
void pinMode(std::uint8_t, int);
void delay(unsigned long);
void delayMicroseconds(unsigned int);
void yield();
unsigned long micros();
unsigned long millis();
void attachInterruptArg(std::uint8_t, void (*)(void*), void*, int);
void detachInterrupt(std::uint8_t);
struct SerialStub {
  void begin(std::uint32_t, int, int, std::uint8_t);
  void setDebugOutput(bool);
  std::size_t write(const std::uint8_t*, std::size_t);
  int available();
  int read();
};
extern SerialStub Serial;
