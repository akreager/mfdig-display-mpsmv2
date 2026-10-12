#include <Arduino.h>
#include <ESP8266WiFi.h>
extern "C" {
#include <user_interface.h>
}
#include "esp8266_arduino.hpp"
#include "ui.hpp"
#include "painter.hpp"
#include "bridge_client.hpp"
#include "update_manager.hpp"
#include "recovery_gesture.hpp"
#include "maintenance_paint.hpp"
#include "maintenance_surface.hpp"
#include "usb_uart_entry.hpp"
#ifdef MPSM_APPROVED_UI
#include "approved_ui.hpp"
#include "boot_splash.hpp"
#include "esp_filament_journal.hpp"
#include "esp_network.hpp"
#include "esp_remote.hpp"
#endif

// This marker and referenced UI/ISR symbols are checked before any flash/upload.
const char FullApplicationMarker[] PROGMEM = "MPSM_UI1_FULL_APPLICATION_0.1.0";

namespace {
class SerialIo final : public mpsm_app::LinkIo {
 public:
  int read() override { return Serial.available() ? Serial.read() : -1; }
  std::size_t write(const char* data,std::size_t count) override {
    return Serial.write(reinterpret_cast<const std::uint8_t*>(data),count);
  }
};

class Application final : public mpsm_ui::ActionSink, public mpsm_app::LinkEvents {
 public:
  Application() : display_(displayIo_),painter_(display_),bridge_(serial_,*this),ui_(*this),
                  updates_(safePoll,updateReply,this) {}
  void begin() {
    Serial.setRxBufferSize(2048);
    Serial.begin(115200,SERIAL_8N1,SERIAL_FULL,1);
    Serial.setDebugOutput(false);
    // Approved40MHz qualification is opt-in; keep recovery baseline at10MHz.
    #ifndef MPSM_DISPLAY_SPI_HZ
      #define MPSM_DISPLAY_SPI_HZ 10000000UL
    #endif
    displayOk_=display_.begin(MPSM_DISPLAY_SPI_HZ);
#ifdef MPSM_APPROVED_UI
    // Visible feedback BEFORE radio shutdown/profile inspection, without a
    // framebuffer or a second boot-time full-frame raster pass.
    if(displayOk_&&display_.fill({0,0,854,480},mpsm::Display::rgb565(17,28,39))){
      approved_.backgroundPainted(mpsm_ui::Theme::Dark);
      const auto splash=mpsm_ui::bootSplash();
      for(unsigned rows=0;rows<1000&&display_.ready();++rows){if(approved_.paintScene(spanSink_,splash))break;yield();}
      displayOk_=display_.ready();if(displayOk_)displayOk_=display_.setEnabled(true);
    }
#endif
    WiFi.persistent(false); WiFi.mode(WIFI_OFF);
    #ifdef MPSM_APPROVED_UI
      // Normal-page erasure previously retired the startup header immediately.
      // Keep the enabled, complete splash visible; radio is already off.
      if(displayOk_)delay(mpsm_ui::BootSplashVisibleMs);
    #endif
    inputs_.begin();
#ifdef MPSM_APPROVED_UI
    if(profileStore_.open()){approved_.restoreFilaments();approved_.restoreAppearance();} // read only; no first-boot erase/save
    else ui_.setStatusText("Profile storage blocked; unknown content preserved");
#endif
    if(displayOk_) {
#ifdef MPSM_APPROVED_UI
      approved_.paint(spanSink_,millis());
#else
      ui_.paint(painter_,millis());
#endif
      display_.setEnabled(true);
    }
    // Reference the marker without sending debug text onto the motion UART.
    if(pgm_read_byte(FullApplicationMarker)==0)displayOk_=false;
  }
  void loop() {
    const auto now=millis(); bridge_.pump(now);
#ifdef MPSM_APPROVED_UI
    if(!updates_.exclusive())network_.tick(now);
    else network_.poll(); // discard late scan results without touching updater radio
    remote_.tick(now,updates_.exclusive());
#endif
    const auto input=inputs_.poll();
    if(updates_.commitPending()) {
      if(input.button & mpsm::Click) { Serial.flush(); ESP.restart(); }
      showMaintenance(now,"UPDATE VERIFIED - CLICK TO REBOOT");
    } else if(updates_.exclusive()) {
      if(input.button & mpsm::LongPress) {
        updates_.cancel(); bench_=false;recoveryGesture_.reset(); bridge_.suspend(false); ui_.setUpdating(false);
        ui_.setStatusText("Update cancelled; waiting for fresh motion state"); ui_.invalidatePaint();
      } else { updates_.tick(now); showMaintenance(now,"MAINTENANCE - LONG PRESS CANCEL"); }
    } else {
      maintenanceVisible_=false;
      // Local recovery AFTER normal boot: 8sec prompt offers isolated bench UART;
      // 12sec hold+release authorizes recovery AP after independent idle/heat-off
      // checks. It works without display rendering or the UI1 peer. This is an
      // operator attestation, never a fabricated telemetry snapshot.
      const bool buttonLow=digitalRead(0)==LOW;
      const bool localRecoveryEligible=(!ui_.linkFresh(now) || ui_.maintenanceStateSafe(now))
        #ifdef MPSM_APPROVED_UI
          && approved_.allowsRecoveryHold()
        #endif
      ;
      const auto recovery=recoveryGesture_.update(buttonLow,localRecoveryEligible,now);
      if(recovery==mpsm_app::RecoveryEvent::Prompt) { benchPrompt_=true;lastBenchSelection_=-1; }
      if(recovery==mpsm_app::RecoveryEvent::Qualified) {
          if(displayOk_)painter_.row(10,"RELEASE TO ENABLE RECOVERY AP: IDLE/HEAT-OFF CONFIRMED",mpsm_ui::RowStyle::Warning);
      }
      if(recovery==mpsm_app::RecoveryEvent::Activate) {
          if(ui_.linkFresh(now) && !ui_.maintenanceStateSafe(now)) {
            ui_.setStatusText("Recovery refused: known motion/heating/job active");benchPrompt_=false;ui_.invalidatePaint();
          } else {
#ifdef MPSM_APPROVED_UI
           suspendNetwork();
#endif
          bench_=true;operatorOta_=true;bridge_.suspend(true);
          // Local physical gesture attests independent idle/heat-off checks.
          // No fake telemetry and no automatic request is sent to motion.
          if(updates_.beginOta(now,otaInfo)) { ui_.setUpdating(true);benchPrompt_=false;ui_.invalidatePaint(); }
          else {bench_=false;operatorOta_=false;bridge_.suspend(false);ui_.setStatusText("Recovery OTA refused - check private credentials");}
          }
      }
      if(benchPrompt_) {
        if(input.rotation)benchSelection_=benchSelection_?0:1;
        if((input.button & mpsm::LongPress) && !recoveryGesture_.prompted()) {
          benchPrompt_=false;recoveryGesture_.reset();ui_.invalidatePaint();
        }
        if(input.button & mpsm::Click) {
          if(benchSelection_==1) {
#ifdef MPSM_APPROVED_UI
             suspendNetwork();
#endif
            bench_=true; operatorOta_=false; bridge_.suspend(true);
            if(updates_.beginUart(now)){recoveryGesture_.reset();ui_.setUpdating(true); benchPrompt_=false; ui_.invalidatePaint();}
            else {bench_=false;bridge_.suspend(false);ui_.setStatusText("Bench update initialization refused");}
          } else {benchPrompt_=false;ui_.invalidatePaint();}
        }
        showBenchPrompt();
      } else {
        prepareMaintenanceSurface(mpsm_app::MaintenanceSurface::Mode::Normal);
        ui_.tick(now);
#ifdef MPSM_APPROVED_UI
        approved_.input(input.rotation,input.button,now);
        approved_.tickWork(now);
        if(displayOk_){
          const auto desired=approved_.scene(now);const auto start=micros();
          // More than one scanline per turn, bounded by elapsed time and count.
          // Return to UART/input/watchdog service every4ms (or one slow line).
          for(unsigned rows=0;rows<32;++rows){if(approved_.paintScene(spanSink_,desired))break;if(std::uint32_t(micros()-start)>=4000)break;}
        }
#else
        ui_.onEncoder(input.rotation,input.button,now);
        if(displayOk_)ui_.paint(painter_,now);
#endif
      }
      if(updates_.exclusive())ui_.setUpdating(true);
    }
    if(!updates_.exclusive() && ui_.updating()) {
      bench_=false;recoveryGesture_.reset();bridge_.suspend(false);ui_.setUpdating(false);ui_.invalidatePaint();
      char error[71];
      if(updates_.otaErrorCode()>=0) {
        std::snprintf(error,sizeof(error),"OTA error %d / flash %u; re-enter maintenance",updates_.otaErrorCode(),updates_.otaUpdateError());
        ui_.setStatusText(error);
      } else if(updates_.uart().lastError()[0]) {
        std::snprintf(error,sizeof(error),"UART update stopped: %s",updates_.uart().lastError());ui_.setStatusText(error);
      }
      maintenanceVisible_=false;apSsid_[0]=apPassword_[0]=apAddress_[0]=0;
    }
    yield();
  }
  bool submit(const char* verb,const char* payload) override {
    const auto now=millis();
    if(!std::strcmp(verb,"LOCAL_UART_UPDATE")) {
      if(!ui_.maintenanceAllowed(now))return false;
#ifdef MPSM_APPROVED_UI
      suspendNetwork();
#endif
      return updates_.beginUart(now);
    }
    if(!std::strcmp(verb,"LOCAL_OTA_UPDATE")) {
      if(!ui_.maintenanceAllowed(now))return false;
#ifdef MPSM_APPROVED_UI
      suspendNetwork();
#endif
      return updates_.beginOta(now,otaInfo);
    }
    if(updates_.exclusive() && std::strcmp(verb,"STATE") && std::strcmp(verb,"HELLO") && std::strcmp(verb,"INFO"))return false;
    return bridge_.send(verb,payload,now);
  }
  void received(const ui1::Packet& packet,std::uint32_t now) override {
    ui_.ingest(packet.verb,packet.payload,now);
  }
  bool motionIntent(char (&token)[33]) override {
    std::uint8_t bytes[16];
    if (os_get_random(bytes,sizeof(bytes))!=0) return false;
    static const char hex[]="0123456789abcdef";
    for (unsigned i=0;i<16;++i) { token[i*2]=hex[bytes[i]>>4]; token[i*2+1]=hex[bytes[i]&15]; }
    token[32]=0; return Ui1Extruder::token(token);
  }
  void uncertain(const char* text) override { ui_.transportUncertain(text); }
  bool special(const ui1::Packet& packet,std::uint32_t now) override {
    if(std::strncmp(packet.verb,"UPDATE_",7))return false;
    if(!std::strcmp(packet.verb,"UPDATE_ENTER")){
      const auto& model=ui_.model();
      const char* refusal=mpsm_app::usbUartEntryRefusal(packet.payload,updates_.exclusive(),
        ui_.maintenanceAllowed(now)&&!bridge_.pending(),model.hot,model.bed);
      if(refusal){updateReply(this,packet.seq,"UPDATE_ERROR",refusal);return true;}
      #ifdef MPSM_APPROVED_UI
        suspendNetwork();
      #endif
      if(!updates_.beginUart(now)){updateReply(this,packet.seq,"UPDATE_ERROR","INIT");return true;}
      ui_.setUpdating(true);
      updateReply(this,packet.seq,"UPDATE_ENTER_ACK","1,MPSMV2,1,UART");return true;
    }
    // Other updater traffic cannot enter maintenance or become printer actions.
    if(updates_.exclusive())updates_.feed(packet.verb,packet.payload,packet.seq,now);
    return true;
  }
 private:
  mpsm::Esp8266DisplayIo displayIo_;
  mpsm::Display display_;
  mpsm_ui::DisplayPainter painter_;
  mpsm::Esp8266Inputs inputs_;
  SerialIo serial_;
  mpsm_app::BridgeClient bridge_;
    mpsm_ui::UiController ui_;
#ifdef MPSM_APPROVED_UI
    mpsm_ui::EspJournalIo profileIo_{profileSafe,this};
    mpsm_ui::FilamentJournal profileStore_{profileIo_};
    mpsm_ui::EspNetworkIo networkIo_;
    mpsm_ui::NetworkManager network_{networkIo_};
    mpsm_ui::PanelSpanSink spanSink_{display_};
    mpsm_ui::ApprovedUi approved_{ui_,&profileStore_,&network_,WEB_USERNAME,WEB_PASSWORD};
    mpsm_ui::RemoteApi remoteApi_{ui_,approved_,network_};
    mpsm_ui::EspRemote remote_{remoteApi_,network_};
#endif
  mpsm::EspUpdateService updates_;
  bool displayOk_=false,bench_=false,benchPrompt_=false,operatorOta_=false;
  unsigned benchSelection_=0;
  int lastBenchSelection_=-1;
  std::uint32_t maintenancePaintAt_=0;
  mpsm_app::MaintenancePaint maintenancePaint_;
  mpsm_app::MaintenanceSurface maintenanceSurface_;
  bool maintenanceVisible_=false;
  char maintenanceProgress_[71]{};
  mpsm_app::RecoveryGesture recoveryGesture_;
  char apSsid_[40]{},apPassword_[40]{},apAddress_[40]{};
#ifdef MPSM_APPROVED_UI
  void suspendNetwork(){remote_.stop();network_.suspend();}
  static bool profileSafe(void* context){
    auto* app=static_cast<Application*>(context);const auto now=millis();app->bridge_.pump(now);
    const auto& model=app->ui_.model();
    return !app->updates_.exclusive()&&!app->bridge_.pending()&&!app->ui_.pending()&&!app->ui_.pidExclusive()&&!app->ui_.extruderExclusive()&&
      app->ui_.linkFresh(now)&&model.state==mpsm_ui::PrintState::Idle&&!model.moving;
  }
#endif
  static bool safePoll(void* context,std::uint32_t now) {
    auto* app=static_cast<Application*>(context);
    if(app->bench_) {
      if(app->ui_.linkFresh(now) && !app->ui_.maintenanceStateSafe(now))return false;
      // Waiting is operator-controlled; only active transfers have deadlines.
      return true;
    }
    // Called also during blocking OTA progress/readback: actively service only
    // queries/telemetry, never heat/motion. Do not recurse into updates.tick.
    app->bridge_.tick(now);
    return app->ui_.maintenanceStateSafe(now) && !app->bridge_.pending();
  }
  static void updateReply(void*,std::uint16_t seq,const char* verb,const char* payload) {
    char buffer[ui1::max_line];const auto size=ui1::encode(seq,verb,payload,buffer,sizeof(buffer));
    if(size)Serial.write(reinterpret_cast<const std::uint8_t*>(buffer),size);
  }
  static void otaInfo(void* context,const char* ssid,const char* password,const char* address) {
    auto* app=static_cast<Application*>(context);
    std::snprintf(app->apSsid_,sizeof(app->apSsid_),"%s",ssid?ssid:"");
    std::snprintf(app->apPassword_,sizeof(app->apPassword_),"%s",password?password:"");
    std::snprintf(app->apAddress_,sizeof(app->apAddress_),"%s",address?address:"");
    app->maintenancePaintAt_=0;
  }
  void showMaintenance(std::uint32_t now,const char* title) {
    prepareMaintenanceSurface(updates_.commitPending()?mpsm_app::MaintenanceSurface::Mode::Verified:updates_.otaTransport()?mpsm_app::MaintenanceSurface::Mode::Ota:mpsm_app::MaintenanceSurface::Mode::Uart);
    if(!displayOk_)return;
    if(!maintenanceVisible_) {maintenancePaint_.reset();maintenanceVisible_=true;maintenanceProgress_[0]=0;}
    mpsm_app::MaintenancePaint::View view;
    view.set(0,title,mpsm_ui::RowStyle::Title);
    if(!maintenanceProgress_[0] || updates_.commitPending() || std::uint32_t(now-maintenancePaintAt_)>=250u) {
      maintenancePaintAt_=now;
      const bool ota=updates_.otaTransport();
      std::snprintf(maintenanceProgress_,sizeof(maintenanceProgress_),"%s %lu / %lu bytes %s",ota?"OTA":"UART",
        static_cast<unsigned long>(ota?updates_.otaReceived():updates_.uart().received()),
        static_cast<unsigned long>(ota?updates_.otaExpected():updates_.uart().declaredSize()),updates_.uart().lastError());
    }
    view.set(2,maintenanceProgress_);
    if(updates_.otaEnabled() && apSsid_[0]) {
      view.set(4,apSsid_);view.set(5,apPassword_);view.set(6,apAddress_);
    }
    view.set(8,bench_ ? (operatorOta_?"LOCAL RECOVERY: INDEPENDENT IDLE/HEAT-OFF CONFIRMATION":"BENCH ONLY: MOTION/HEATERS UNPOWERED, TX ISOLATED") :
      "LIVE MOTION IDLE/HEAT-OFF STATE MUST REMAIN FRESH",mpsm_ui::RowStyle::Warning);
    view.set(10,updates_.commitPending()?"CLICK TO REBOOT; NO AUTOMATIC REBOOT":"WAITING HAS NO TIMEOUT; LONG PRESS TO EXIT");
    maintenancePaint_.paint(painter_,view);
  }
  void showBenchPrompt() {
    prepareMaintenanceSurface(mpsm_app::MaintenanceSurface::Mode::Entry);
    if(!displayOk_)return;
    if(lastBenchSelection_==static_cast<int>(benchSelection_))return;
    lastBenchSelection_=static_cast<int>(benchSelection_);
    painter_.row(0,"ISOLATED UI BENCH UART UPDATE",mpsm_ui::RowStyle::Title);
    painter_.row(2,"Printer motion/heater power MUST be OFF",mpsm_ui::RowStyle::Warning);
    painter_.row(3,"UI powered separately; motion UART TX disconnected",mpsm_ui::RowStyle::Warning);
    painter_.row(5,"This is your physical-isolation confirmation",mpsm_ui::RowStyle::Warning);
    painter_.row(7,"CANCEL",benchSelection_==0?mpsm_ui::RowStyle::Selected:mpsm_ui::RowStyle::Normal);
    painter_.row(8,"CONFIRM ISOLATED - ENABLE AUTH UART",benchSelection_==1?mpsm_ui::RowStyle::Selected:mpsm_ui::RowStyle::Normal);
  }
  void prepareMaintenanceSurface(mpsm_app::MaintenanceSurface::Mode mode){
    if(!maintenanceSurface_.enter(mode))return;
#ifdef MPSM_APPROVED_UI
    approved_.invalidatePaint();
#endif
    ui_.invalidatePaint();maintenancePaint_.reset();maintenanceVisible_=false;
    maintenanceProgress_[0]=0;lastBenchSelection_=-1;
    if(displayOk_&&!painter_.fill(0,0,854,480,0))displayOk_=false;
  }
};
Application application;
} // namespace
void setup(){application.begin();}
void loop(){application.loop();}
