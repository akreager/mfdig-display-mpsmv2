#ifndef LWIP_OPEN_SRC
#define LWIP_OPEN_SRC
#endif
// Modified local bounded-transfer fork; see ../SOURCES.md and ../LICENSE.
#include <functional>
#include <limits.h>
#include <WiFiUdp.h>
#include "MPSMArduinoOTA.h"
#include "MPSMOtaTransfer.h"
#include "MD5Builder.h"
#include "StreamString.h"

extern "C" {
  #include "osapi.h"
  #include "ets_sys.h"
  #include "user_interface.h"
}

#include "lwip/opt.h"
#include "lwip/udp.h"
#include "lwip/inet.h"
#include "lwip/igmp.h"
#include "lwip/mem.h"
#include "include/UdpContext.h"

#if !defined(NO_GLOBAL_INSTANCES) && !defined(NO_GLOBAL_MDNS)
#include <ESP8266mDNS.h>
#endif

#ifdef DEBUG_ESP_OTA
#ifdef DEBUG_ESP_PORT
#define OTA_DEBUG DEBUG_ESP_PORT
#endif
#endif

ArduinoOTAClass::ArduinoOTAClass()
{
}

ArduinoOTAClass::~ArduinoOTAClass(){
  if(_udp_ota){
    _udp_ota->unref();
    _udp_ota = 0;
  }
}

void ArduinoOTAClass::onStart(THandlerFunction fn) {
    _start_callback = fn;
}

void ArduinoOTAClass::onEnd(THandlerFunction fn) {
    _end_callback = fn;
}

void ArduinoOTAClass::onProgress(THandlerFunction_Progress fn) {
    _progress_callback = fn;
}

void ArduinoOTAClass::onError(THandlerFunction_Error fn) {
    _error_callback = fn;
}

void ArduinoOTAClass::setPort(uint16_t port) {
  if (!_initialized && !_port && port) {
    _port = port;
  }
}

void ArduinoOTAClass::setHostname(const char * hostname) {
  if (!_initialized && !_hostname.length() && hostname) {
    _hostname = hostname;
  }
}

String ArduinoOTAClass::getHostname() {
  return _hostname;
}

void ArduinoOTAClass::setPassword(const char * password) {
  if (!_initialized && !_password.length() && password) {
    MD5Builder passmd5;
    passmd5.begin();
    passmd5.add(password);
    passmd5.calculate();
    _password = passmd5.toString();
  }
}

void ArduinoOTAClass::setPasswordHash(const char * password) {
  if (!_initialized && !_password.length() && password) {
    _password = password;
  }
}

void ArduinoOTAClass::setRebootOnSuccess(bool reboot){
  (void)reboot;
  _rebootOnSuccess = false;
}

void ArduinoOTAClass::begin(bool useMDNS) {
  if (_initialized)
    return;
  // Explicit physically armed AP recovery may use Wi-Fi authentication only.
  // There is no station/LAN no-password fallback. Owner validation still runs.
  if (!_admitted() || !_start_callback || !_progress_callback)
    return;

  _useMDNS = useMDNS;

  if (!_hostname.length()) {
    char tmp[15];
    sprintf(tmp, "esp8266-%06x", ESP.getChipId());
    _hostname = tmp;
  }
  if (!_port) {
    _port = 8266;
  }

  if(_udp_ota){
    _udp_ota->unref();
    _udp_ota = 0;
  }

  _udp_ota = new UdpContext;
  _udp_ota->ref();

  if(!_udp_ota->listen(IP_ADDR_ANY, _port))
    return;
  _udp_ota->onRx(std::bind(&ArduinoOTAClass::_onRx, this));
  
#if !defined(NO_GLOBAL_INSTANCES) && !defined(NO_GLOBAL_MDNS)
  if(_useMDNS) {
    MDNS.begin(_hostname.c_str());

    if (_password.length()) {
      MDNS.enableArduino(_port, true);
    } else {
      MDNS.enableArduino(_port);
    }
  }
#endif
  _initialized = true;
  _state = OTA_IDLE;
#ifdef OTA_DEBUG
  OTA_DEBUG.printf("OTA server at: %s.local:%u\n", _hostname.c_str(), _port);
#endif
}

int ArduinoOTAClass::parseInt(){
  while(_udp_ota->peek() == ' ') _udp_ota->read();
  int result = 0;
  bool any = false;
  for (unsigned index = 0; index < 10; ++index) {
    int value = _udp_ota->peek();
    if (value < '0' || value > '9') return any ? result : -1;
    int digit = _udp_ota->read() - '0';
    if (result > (INT_MAX - digit) / 10) return -1;
    result = result * 10 + digit;
    any = true;
  }
  int value = _udp_ota->peek();
  return value >= '0' && value <= '9' ? -1 : result;
}

String ArduinoOTAClass::readStringUntil(char end){
  String res;
  int value;
  while(true){
    value = _udp_ota->read();
    if(value < 0 || value == '\0' || value == end){
      return res;
    }
    if (res.length() >= 128) { _udp_ota->flush(); return String(); }
    res += static_cast<char>(value);
  }
  return res;
}

void ArduinoOTAClass::_onRx(){
  if (!_initialized || !_udp_ota || !_admitted()) return;
  if(!_udp_ota->next()) return;
  const IPAddress peer=_udp_ota->getRemoteAddress();
  if(!mpsm_ota::peerAllowed(_localApOnly,peer[0],peer[1],peer[2],peer[3]))return;
  IPAddress ota_ip;

  if (_state == OTA_IDLE) {
    int cmd = parseInt();
    if (cmd != U_FLASH)
      return;
    _ota_ip = _udp_ota->getRemoteAddress();
    _cmd  = cmd;
    int port = parseInt();
    if (port < 1 || port > 65535) return;
    _ota_port = uint16_t(port);
    _ota_udp_port = _udp_ota->getRemotePort();
    _size = parseInt();
    if (!_ota_port || _size <= 36 || _size >= 0x100000) return;
    _udp_ota->read();
    _md5 = readStringUntil('\n');
    _md5.trim();
    if(_md5.length() != 32)
      return;

    ota_ip = _ota_ip;

    if (!_localApOnly && _password.length()){
      uint8_t random[16];
      char nonce[33];
      if (os_get_random(random, sizeof(random)) != 0) return;
      for (unsigned i = 0; i < sizeof(random); ++i)
        snprintf(nonce + 2 * i, 3, "%02x", random[i]);
      _nonce = nonce;

      char auth_req[38];
      sprintf(auth_req, "AUTH %s", _nonce.c_str());
      _udp_ota->append((const char *)auth_req, strlen(auth_req));
      _udp_ota->send(ota_ip, _ota_udp_port);
      _state = OTA_WAITAUTH;
      _authStarted = millis();
      return;
    }
  } else if (_state == OTA_WAITAUTH) {
    if (_udp_ota->getRemoteAddress() != _ota_ip ||
        _udp_ota->getRemotePort() != _ota_udp_port) return;
    int cmd = parseInt();
    if (cmd != U_AUTH) {
      _state = OTA_IDLE;
      return;
    }
    _udp_ota->read();
    String cnonce = readStringUntil(' ');
    String response = readStringUntil('\n');
    if (cnonce.length() != 32 || response.length() != 32) {
      _state = OTA_IDLE;
      return;
    }

    String challenge = _password + ':' + String(_nonce) + ':' + cnonce;
    MD5Builder _challengemd5;
    _challengemd5.begin();
    _challengemd5.add(challenge);
    _challengemd5.calculate();
    String result = _challengemd5.toString();

    ota_ip = _ota_ip;
    if(result.equalsConstantTime(response)) {
      _state = OTA_RUNUPDATE;
    } else {
      _udp_ota->append("Authentication Failed", 21);
      _udp_ota->send(ota_ip, _ota_udp_port);
      if (_error_callback) _error_callback(OTA_AUTH_ERROR);
      _state = OTA_IDLE;
    }
  }

  while(_udp_ota->next()) _udp_ota->flush();
}

void ArduinoOTAClass::_runUpdate() {
  IPAddress ota_ip = _ota_ip;
  auto fail = [this](ota_error_t error) {
    mpsm_ota::abortUpdate(Update);
    if (_error_callback) _error_callback(error);
    // The UdpContext listener remains active until the owning service closes
    // maintenance. No receive-error branch falls through into another write.
    _state = OTA_IDLE;
  };
  auto udpError = [this, ota_ip]() {
    StreamString message;
    Update.printError(message);  // Preserve actual SDK/flash error text.
    _udp_ota->append("ERR: ", 5);
    _udp_ota->append(message.c_str(), message.length());
    _udp_ota->send(ota_ip, _ota_udp_port);
  };
  if (_cmd != U_FLASH || !_admitted() || _size <= 36 ||
      _size >= 0x100000 || !Update.begin(_size, U_FLASH)) {
    udpError(); fail(OTA_BEGIN_ERROR); return;
  }
  if (!Update.setMD5(_md5.c_str())) {
    udpError(); fail(OTA_BEGIN_ERROR); return;
  }
  if (_start_callback) _start_callback();
  if (_progress_callback) _progress_callback(0, _size);
  if (!Update.isRunning() || Update.hasError()) {
    udpError(); fail(OTA_BEGIN_ERROR); return;
  }
  _udp_ota->append("OK", 2);
  _udp_ota->send(ota_ip, _ota_udp_port);
  WiFiClient client;
  client.setTimeout(5000);  // Numeric-IP TCP connect/write wait is finite.
  if (!client.connect(_ota_ip, _ota_port)) {
    client.stop(1000); fail(OTA_CONNECT_ERROR); return;
  }
  client.setNoDelay(true);
  struct Clock {
    uint32_t now() { return millis(); }
    void pause(uint32_t ms) { delay(ms); }
  } clock;
  auto progress = [this](uint32_t done, uint32_t size) {
    if (_progress_callback) _progress_callback(done, size);
  };
  const auto result = mpsm_ota::receive(client, Update, clock, progress, uint32_t(_size));
  if (result != mpsm_ota::Result::Ok) {
    // An SDK write error is already retained by Update; never clear it before
    // forwarding the error to the host and owner's GUI/status callback.
    client.print("ERR: ");
    Update.printError(client);
    client.flush(1000);
    client.stop(1000);
    fail(result == mpsm_ota::Result::EndError || result == mpsm_ota::Result::UpdateError
         ? OTA_END_ERROR : OTA_RECEIVE_ERROR);
    return;
  }
  // Commit already happened. Record that even if the final TCP ACK is lost;
  // no transport error can safely undo the RTC command after Update.end(false).
  if (_end_callback) _end_callback();
  client.flush(1000);
  client.print("OK");
  client.flush(1000);
  client.stop(1000);
  _state = OTA_IDLE;
}

void ArduinoOTAClass::end() {
    _initialized = false;
    _localApOnly = false;
    if (_udp_ota) _udp_ota->unref();
    _udp_ota = 0;
#if !defined(NO_GLOBAL_INSTANCES) && !defined(NO_GLOBAL_MDNS)
    if(_useMDNS){
        MDNS.end();
    }
#endif
    _state = OTA_IDLE;
    #ifdef OTA_DEBUG
    OTA_DEBUG.printf("OTA server stopped.\n");
    #endif    
}
//this needs to be called in the loop()
void ArduinoOTAClass::handle() {
  if (!_initialized || !_udp_ota || !_admitted()) return;
  if (_state == OTA_WAITAUTH && uint32_t(millis() - _authStarted) >= 30000)
    _state = OTA_IDLE;
  if (_state == OTA_RUNUPDATE) {
    _runUpdate();
    _state = OTA_IDLE;
  }

#if !defined(NO_GLOBAL_INSTANCES) && !defined(NO_GLOBAL_MDNS)
  if(_useMDNS)
    MDNS.update(); //handle MDNS update as well, given that ArduinoOTA relies on it anyways
#endif
}

int ArduinoOTAClass::getCommand() {
  return _cmd;
}

#if !defined(NO_GLOBAL_INSTANCES) && !defined(NO_GLOBAL_ARDUINOOTA)
ArduinoOTAClass ArduinoOTA;
#endif
