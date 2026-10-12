#pragma once
#include <ESP8266WiFi.h>
extern "C" {
#include <lwip/dns.h>
}
#include "network.hpp"
namespace mpsm_ui {
class EspNetworkIo final : public NetworkIo {
public:
  bool scan()override{if(WiFi.scanComplete()==WIFI_SCAN_RUNNING)return false;discardScan_=false;WiFi.persistent(false);WiFi.mode(WIFI_STA);WiFi.setAutoConnect(false);WiFi.setAutoReconnect(false);WiFi.scanDelete();return WiFi.scanNetworks(true,true)==WIFI_SCAN_RUNNING;}
  int scanResult()override{return WiFi.scanComplete();}
  bool scanRow(unsigned index,ScanNetwork& row)override{
    const auto ssid=WiFi.SSID(index);if(ssid.length()>32)return false;ssid.toCharArray(row.ssid,sizeof(row.ssid));row.rssi=WiFi.RSSI(index);
    const auto kind=WiFi.encryptionType(index);row.open=kind==ENC_TYPE_NONE;row.supported=row.open||kind==ENC_TYPE_TKIP||kind==ENC_TYPE_CCMP||kind==ENC_TYPE_AUTO;return true;
  }
  void releaseScan()override{discardScan_=WiFi.scanComplete()==WIFI_SCAN_RUNNING;WiFi.scanDelete();}
  bool connect(const NetworkDraft& draft)override{
    if(WiFi.scanComplete()==WIFI_SCAN_RUNNING)return false;
    WiFi.persistent(false);WiFi.mode(WIFI_STA);WiFi.setAutoConnect(false);WiFi.setAutoReconnect(false);WiFi.hostname("mpsm");
    if(!eventsKnown_){
      owner()=this;
      // One public lifetime C callback avoids two captured std::function/shared
      // handlers. It preserves core fan-out; do NOT override the SDK callback.
      #pragma GCC diagnostic push
      #pragma GCC diagnostic ignored "-Wdeprecated-declarations"
      WiFi.onEvent(event);
      #pragma GCC diagnostic pop
      eventsKnown_=true;
    }
    associated_=false;event_=-1;
    IPAddress a,b;
    if(draft.manualDns&&(!a.fromString(draft.dns1)||!b.fromString(draft.dns2)))return false;
    if(!WiFi.config(IPAddress(0U),IPAddress(0U),IPAddress(0U),a,b))return false;
    manual_=draft.manualDns;dns1_=a;dns2_=b;
    WiFi.begin(draft.ssid,draft.open?"":draft.password);return true;
  }
  bool connected(const char* ssid,char (&address)[16])override{
    if(WiFi.status()!=WL_CONNECTED||WiFi.SSID()!=ssid||WiFi.localIP()==0U)return false;
    // Core config() returns early for DHCP, ignoring supplied DNS arguments.
    // Apply RAM DNS after binding (and renewals), without converting to static IP.
    if(manual_){dns_setserver(0,dns1_);dns_setserver(1,dns2_);}
    WiFi.localIP().toString().toCharArray(address,sizeof(address));return true;
  }
  void off()override{associated_=false;releaseScan();WiFi.disconnect(true,true);WiFi.mode(WIFI_OFF);}
  void poll()override{if(discardScan_&&WiFi.scanComplete()!=WIFI_SCAN_RUNNING){WiFi.scanDelete();discardScan_=false;}}
  int status()const override{return int(WiFi.status());}
  bool associated()const override{return associated_;}
  int eventCode()const override{return event_;}
  NetworkDiagnostics diagnostics()const override{NetworkDiagnostics result;result.heap=ESP.getFreeHeap();result.largestBlock=ESP.getMaxFreeBlockSize();std::uint8_t mac[6];WiFi.macAddress(mac);std::snprintf(result.mac,sizeof(result.mac),"%02X:%02X:%02X:%02X:%02X:%02X",mac[0],mac[1],mac[2],mac[3],mac[4],mac[5]);return result;}
private:
  bool manual_=false,discardScan_=false;IPAddress dns1_,dns2_;
  bool eventsKnown_=false,associated_=false;int event_=-1;
  static EspNetworkIo*& owner(){static EspNetworkIo* value=nullptr;return value;}
  static void event(WiFiEvent_t code){
    auto* self=owner();if(!self)return;self->event_=int(code);
    if(code==WIFI_EVENT_STAMODE_CONNECTED)self->associated_=true;
    else if(code==WIFI_EVENT_STAMODE_DISCONNECTED)self->associated_=false;
  }
};
}
