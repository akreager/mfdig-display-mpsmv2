#pragma once
#include <cstring>
namespace mpsm_app {
// USB-led UART entry is explicitly authorized. Network/AP entry is not.
inline const char* usbUartEntryRefusal(const char* payload,bool exclusive,bool safe,float hot,float bed){
  if(!payload||std::strcmp(payload,"1,USB_UART"))return "FORMAT";
  if(exclusive)return "BUSY";
  if(!safe||!(hot>=0&&hot<=35)||!(bed>=0&&bed<=35))return "UNSAFE";
  return nullptr;
}
}
