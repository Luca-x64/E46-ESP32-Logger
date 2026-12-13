#include "esp32_board.h"
#include "usb_host_runtime.h"
#include "ms42_monitor.h"
#include "display_gpio.h"
#include "ms42_oled.h"
#ifdef CAR_ENABLE_MS42_WIFI
#include "ms42_wifi_recovery.h"
#endif
namespace {
#ifdef CAR_ENABLE_MS42_WIFI
Ms42::Monitor monitor{true};
Ms42App::WifiRecovery recovery;
bool wifiCommand(Ms42::Monitor& controller, Ms42::Command request, uint32_t now) {
 return recovery.command(controller, request, now);
}
#else
Ms42::Monitor monitor;
#endif
Ms42::ConsoleCommands commands;
DisplayUi::Model display;
Ms42Oled oled;
Board::Button button;
bool configOk = false;
OledLayout::PageCycle pageCycle(DisplayConfig::oledRotateMs);
DisplayGpio::Digit digit;
void renderPage() {
 const auto view=display.view(monitor.snapshot());
 Serial.printf("UI_STATE config=%s pages=%s page=%s index=%u count=%u gear=%u\n",DisplayConfig::id,DisplayConfig::pagesId,view.page->id,
  unsigned(view.index+1),unsigned(view.count),view.gear);
 if constexpr (DisplayConfig::oledEnabled) oled.present(view);
}
void nextPage(){pageCycle.reset(millis());display.next();renderPage();}
uint32_t parserEpoch=0,published=0,reported=0;
bool consoleUsbReady=false, displayFresh=false;
void beginMonitor() {
 digit.begin();
 digit.showGear(display.gear());
 renderPage();
#ifdef CAR_ENABLE_MS42_WIFI
 constexpr const char* bootTx = "automatic_after_ftdi_ready";
#else
 constexpr const char* bootTx = "disabled";
#endif
 Serial.printf("MS42_MONITOR mode=main_usb_ds2 boot_tx=%s commands=READ_MS42,START_MS42,LIVE_MS42,STOP_MS42,STATUS_MS42 bounded_max_reads=10 live=until_stop_or_fault interval_ms=%lu stale_ms=3000\n",bootTx,(unsigned long)Ms42::requestIntervalMs);
 Serial.println("MS42_NOTICE reference=ADX oil_candidate=displayed_unvalidated radiator_candidate=displayed_unvalidated lambda_ratio=unavailable o2_voltage=unavailable oil_pressure=unavailable");
 UsbHostRuntime::begin();
#ifdef CAR_ENABLE_MS42_WIFI
 recovery.begin();
 Ms42Wifi::begin();
#endif
}
void renderStatus(uint32_t now) {
 renderPage();
 Serial.printf("MS42_MONITOR state=%s reason=%s ready=%s reads=%lu samples=%lu data=%s age_ms=%lu mode=%s gear=%u\n",
  monitor.state(),monitor.reason(),UsbHostRuntime::healthy()&&UsbHostRuntime::ftdi.ready()?"yes":"no",
  (unsigned long)monitor.attempts(),(unsigned long)monitor.samples(),monitor.dataStatus(now),
  (unsigned long)(monitor.hasSnapshot()?now-monitor.at():0),monitor.continuous()?"live":"bounded",display.gear());
 if(monitor.fresh(now)) {
  const auto& s=monitor.snapshot();
  Serial.printf("MS42_DATA rpm=%u speed_kph=%u coolant_c=%.2f intake_c=%.2f battery_v=%.3f oil_candidate_c=%.2f\n",unsigned(s.rpm),unsigned(s.speedKph),double(s.coolantC),double(s.intakeC),double(s.batteryV),double(s.oilCandidateC));
  Serial.printf("MS42_DATA maf_g_s=%.3f stft_b1_pct=%.3f stft_b2_pct=%.3f source=MS42_ADX\n",double(s.mafKgH / 3.6f),double(s.stftPercent[0]),double(s.stftPercent[1]));
  Serial.printf("MS42_DATA radiator_candidate_c=%.2f pedal_pct=%.2f throttle_pct=%.2f ignition_deg=%.3f injection_ms=%.3f\n",
   double(s.radiatorCandidateC),double(s.pedalPercent),double(s.throttlePercent),double(s.ignitionDeg),double(s.injectionMs));
  Serial.printf("MS42_DATA load_mg_stroke=%.3f idle_actuator_pct=%.3f idle_duty_pct=%.3f fan_raw=%u\n",
   double(s.loadMgStroke),double(s.idleActuatorPercent),double(s.idleDutyPercent),unsigned(s.fanRaw));
  Serial.printf("MS42_DATA heater_pre_b1_pct=%.3f heater_pre_b2_pct=%.3f heater_post_b1_pct=%.3f heater_post_b2_pct=%.3f\n",
   double(s.heaterPercent[0]),double(s.heaterPercent[1]),double(s.heaterPercent[2]),double(s.heaterPercent[3]));
 }
 const auto& h=UsbHostRuntime::ftdi;
 Serial.printf("FTDI_STATUS ready=%s rx=%lu tx=%lu errors=%lu malformed=%lu dropped=%lu baud=%lu ecu_baud=%lu\n",h.ready()?"yes":"no",(unsigned long)h.stats.bytes,(unsigned long)h.txBytes,(unsigned long)h.stats.lineErrors,(unsigned long)h.stats.malformed,(unsigned long)h.dropped,(unsigned long)h.baud(),(unsigned long)monitor.baud());
}
void pollMonitor() {
#ifdef CAR_ENABLE_MS42_WIFI
 recovery.pollUsb(monitor);
 const bool transportReady=recovery.transportReady();
#else
 UsbHostRuntime::poll();
 const bool transportReady=UsbHostRuntime::healthy();
#endif
 uint32_t now=millis();
 auto& host=UsbHostRuntime::ftdi;
 const bool ready=transportReady && host.ready();
 if(parserEpoch!=UsbHostRuntime::connectionEpoch || consoleUsbReady!=ready){
  commands.reset();
  parserEpoch=UsbHostRuntime::connectionEpoch;
  consoleUsbReady=ready;
 }
 monitor.poll(host,now,UsbHostRuntime::connectionEpoch,transportReady);
 const bool fresh=monitor.fresh(now);
 display.update(monitor.snapshot(),fresh,monitor.samples(),monitor.at(),UsbHostRuntime::connectionEpoch);
 const bool newSample = monitor.samples() != published;
 if constexpr (DisplayConfig::oledEnabled) {
  if (fresh != displayFresh || newSample) oled.present(display.view(monitor.snapshot()));
  displayFresh = fresh;
 }
 digit.showGear(display.gear());
 if (newSample) {
  published = monitor.samples();
#ifdef CAR_ENABLE_MS42_WIFI
  Ms42Wifi::publish(monitor,now,display.gear());
#endif
 }
#ifdef CAR_ENABLE_MS42_WIFI
 Ms42Wifi::settle(monitor);
 Ms42Wifi::processCommand(monitor,now,wifiCommand);
#endif
 if(monitor.results()!=reported){
  const auto& e=monitor.exchange();
  Serial.printf("MS42_FRAME status=%s reason=%s at=%lu echo=%s raw=",Ms42::name(e.result()),monitor.reason(),(unsigned long)monitor.at(),e.echoSeen()?"yes":"no");
  for(size_t i=0;i<e.size();++i)Serial.printf("%02X",e.frame()[i]);
  Serial.println();reported=monitor.results();
 }
 // Consume commands before any scheduled TX so STOP cancels future submissions.
 for(unsigned i=0;i<64 && Serial.available();++i) {
  auto command=commands.feed(char(Serial.read()));
  if(command==Ms42::Command::None)continue;
  if(command==Ms42::Command::Status){renderStatus(now);continue;}
  if(command==Ms42::Command::Next){nextPage();continue;}
  if(command==Ms42::Command::Previous){Serial.println("UI_NOTICE forward_only");continue;}
#ifdef CAR_ENABLE_MS42_WIFI
  bool accepted=wifiCommand(monitor,command,now);
#else
  bool accepted=monitor.command(command,now);
#endif
  Serial.printf("MS42_COMMAND accepted=%s state=%s reads=%lu; no_retry_or_rejected_command_queue\n",accepted?"yes":"no",monitor.state(),(unsigned long)monitor.attempts());
 }
 if constexpr (DisplayConfig::oledEnabled && Board::buttonPin < 0) {
  if (pageCycle.advance(millis(), fresh)) nextPage();
 }
#ifdef CAR_ENABLE_MS42_WIFI
 // Check again after console work, immediately before the next scheduled TX.
 Ms42Wifi::processCommand(monitor,now,wifiCommand);
 recovery.acquire(monitor,now);
#endif
 if(transportReady)monitor.schedule(host,now);
#ifdef CAR_ENABLE_MS42_WIFI
 Ms42Wifi::settle(monitor);
 Ms42Wifi::update(monitor,recovery.transportReady(),host.stats.bytes,
                  host.txBytes,host.stats.lineErrors,host.stats.malformed,host.dropped,recovery.status());
#endif
}
bool validateConfig() {
    Board::Pin pins[10];
    size_t count = 0;
    if (Board::buttonPin >= 0) pins[count++] = {Board::buttonPin, false};
    if constexpr (DisplayConfig::oledEnabled) {
        pins[count++] = {DisplayConfig::oledScl, true, DisplayConfig::oledScl == 3};
        pins[count++] = {DisplayConfig::oledSda, true};
    }
    if constexpr (DisplayConfig::digitEnabled) {
        for (size_t i = 0; i < std::size(DisplayConfig::segmentPins); ++i) {
            const int pin = DisplayConfig::segmentPins[i];
            pins[count++] = {pin, true, i == 4 && pin == 3};
        }
    }
    return Board::validPins(pins, count);
}
} // namespace

void setup() {
    Board::beginConsole();
    configOk = validateConfig();
    Serial.printf("CONFIG valid=%s CAN=disabled KLINE=disabled IBUS=disabled button=%d\n",
                  configOk ? "yes" : "no", Board::buttonPin);
    Serial.printf("DISPLAY_CONFIG id=%s button=%d oled=%u scl=%d sda=%d digit=%u\n",
                  DisplayConfig::id, Board::buttonPin, unsigned(DisplayConfig::oledEnabled),
                  DisplayConfig::oledScl, DisplayConfig::oledSda, unsigned(DisplayConfig::digitEnabled));
    if (!configOk) return;
    button.begin();
    beginMonitor();
}

void loop() {
    static uint32_t lastReport = 0;
    if (!configOk) {
        const auto now = millis();
        if (now - lastReport >= 1000) {
            Serial.println("ERROR configurazione GPIO non valida; interfacce ferme");
            lastReport = now;
        }
        delay(1);
        return;
    }

    pollMonitor();
    const auto now = millis();
    if constexpr (DisplayConfig::oledEnabled) {
        oled.poll(now);
#ifdef CAR_ENABLE_MS42_WIFI
        Ms42Wifi::updateOled(oled.status(), oled.address(), oled.wireError());
#endif
    }
    if (button.pressed(now)) nextPage();
    if (now - lastReport >= 1000) {
        renderStatus(now);
        lastReport = now;
    }
    delay(1);
}
