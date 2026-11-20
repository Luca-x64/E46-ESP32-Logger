#pragma once
#include "usb_host_runtime.h"
#include "ms42_monitor.h"
#include "display_ui.h"
#include "ms42_wifi.h"
#ifdef CAR_ENABLE_MS42_WIFI
#include "ms42_wifi_recovery.h"
#endif
namespace Ms42App {
Ms42::Monitor monitor;
#ifdef CAR_ENABLE_MS42_WIFI
WifiRecovery recovery;
bool wifiCommand(Ms42::Monitor& controller, Ms42::Command request, uint32_t now) {
 return recovery.command(controller, request, now);
}
#endif
Ms42::ConsoleCommands commands;
DisplayUi::Model display;
DisplayUi::Renderer* physicalRenderer=nullptr;
// Attach a physical page renderer here; acquisition and navigation stay unchanged.
void setPageRenderer(DisplayUi::Renderer* renderer){physicalRenderer=renderer;}
void renderPage() {
 const auto view=display.view();
 Serial.printf("UI_STATE config=%s page=%s index=%u count=%u gear=%u\n",DisplayConfig::id,view.page->id,
  unsigned(view.index+1),unsigned(view.count),view.gear);
 if(physicalRenderer)physicalRenderer->present(view);
}
void nextPage(){display.next();renderPage();}
void renderDigit() {
 if(!DisplayConfig::digitEnabled)return;
 static unsigned previous=999;
 const unsigned gear=display.gear();
 if(previous==gear)return;
 // Clear all segments first, then apply the new digit.
 for(int pin:DisplayConfig::segmentPins)digitalWrite(pin,DisplayConfig::commonAnode?HIGH:LOW);
 for(unsigned i=0;i<7;++i)digitalWrite(DisplayConfig::segmentPins[i],DisplayUi::segmentLevel(gear,i,DisplayConfig::commonAnode)?HIGH:LOW);
 previous=gear;
}
uint32_t parserEpoch=0,published=0,reported=0;
void begin() {
 if(DisplayConfig::digitEnabled)for(int pin:DisplayConfig::segmentPins){
  digitalWrite(pin,DisplayConfig::commonAnode?HIGH:LOW);pinMode(pin,OUTPUT);
 }
 renderDigit();renderPage();
#ifdef CAR_ENABLE_MS42_WIFI
 constexpr const char* bootTx = "automatic_after_ftdi_ready";
#else
 constexpr const char* bootTx = "disabled";
#endif
 Serial.printf("MS42_MONITOR mode=main_usb_ds2 boot_tx=%s commands=READ_MS42,START_MS42,LIVE_MS42,STOP_MS42,STATUS_MS42 bounded_max_reads=10 live=until_stop_or_fault interval_ms=1000 stale_ms=3000\n",bootTx);
 Serial.println("MS42_NOTICE reference=ADX oil_candidate=displayed_unvalidated radiator_candidate=displayed_unvalidated lambda_ratio=unavailable o2_voltage=unavailable oil_pressure=unavailable");
 UsbHostRuntime::begin(true);
#ifdef CAR_ENABLE_MS42_WIFI
 recovery.begin();
 Ms42Wifi::begin();
#endif
}
void render(const car::Store& store,uint32_t now) {
 renderPage();
 Serial.printf("MS42_MONITOR state=%s reason=%s ready=%s reads=%lu samples=%lu data=%s age_ms=%lu mode=%s gear=%u\n",
  monitor.state(),monitor.reason(),UsbHostRuntime::healthy()&&UsbHostRuntime::ftdi.ready()?"yes":"no",
  (unsigned long)monitor.attempts(),(unsigned long)monitor.samples(),monitor.dataStatus(now),
  (unsigned long)(monitor.hasSnapshot()?now-monitor.at():0),monitor.continuous()?"live":"bounded",display.gear());
 if(monitor.fresh(now)) {
  const auto& s=monitor.snapshot();
  Serial.printf("MS42_DATA rpm=%u speed_kph=%u coolant_c=%.2f intake_c=%.2f battery_v=%.3f oil_candidate_c=%.2f\n",unsigned(s.rpm),unsigned(s.speedKph),double(s.coolantC),double(s.intakeC),double(s.batteryV),double(s.oilCandidateC));
  Serial.printf("MS42_DATA maf_g_s=%.3f stft_b1_pct=%.3f stft_b2_pct=%.3f source=MS42_ADX\n",double(store.values[size_t(car::Metric::Maf)].value),double(s.stftPercent[0]),double(s.stftPercent[1]));
  Serial.printf("MS42_DATA radiator_candidate_c=%.2f pedal_pct=%.2f throttle_pct=%.2f ignition_deg=%.3f injection_ms=%.3f\n",
   double(s.radiatorCandidateC),double(s.pedalPercent),double(s.throttlePercent),double(s.ignitionDeg),double(s.injectionMs));
  Serial.printf("MS42_DATA load_mg_stroke=%.3f idle_actuator_pct=%.3f idle_duty_pct=%.3f fan_raw=%u\n",
   double(s.loadMgStroke),double(s.idleActuatorPercent),double(s.idleDutyPercent),unsigned(s.fanRaw));
  Serial.printf("MS42_DATA heater_pre_b1_pct=%.3f heater_pre_b2_pct=%.3f heater_post_b1_pct=%.3f heater_post_b2_pct=%.3f\n",
   double(s.heaterPercent[0]),double(s.heaterPercent[1]),double(s.heaterPercent[2]),double(s.heaterPercent[3]));
 }
 const auto& h=UsbHostRuntime::ftdi;
 Serial.printf("FTDI_STATUS ready=%s rx=%lu tx=%lu errors=%lu malformed=%lu dropped=%lu\n",h.ready()?"yes":"no",(unsigned long)h.stats.bytes,(unsigned long)h.txBytes,(unsigned long)h.stats.lineErrors,(unsigned long)h.stats.malformed,(unsigned long)h.dropped);
}
void poll(car::Store& store) {
#ifdef CAR_ENABLE_MS42_WIFI
 recovery.pollUsb(monitor);
 const bool transportReady=recovery.transportReady();
#else
 UsbHostRuntime::poll();
 const bool transportReady=UsbHostRuntime::healthy();
#endif
 uint32_t now=millis();
 if(parserEpoch!=UsbHostRuntime::connectionEpoch){commands.reset();parserEpoch=UsbHostRuntime::connectionEpoch;}
 auto& host=UsbHostRuntime::ftdi;
 monitor.poll(host,now,UsbHostRuntime::connectionEpoch,transportReady);
 display.update(monitor.snapshot(),monitor.fresh(now)&&monitor.linkValid(),monitor.samples(),monitor.at(),UsbHostRuntime::connectionEpoch);
 renderDigit();
 if(!monitor.linkValid())Ms42::invalidateMs42(store);
 if(monitor.samples()!=published){
  Ms42::publishSnapshot(monitor.snapshot(),store,monitor.at());published=monitor.samples();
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
  if(command==Ms42::Command::Status){render(store,now);continue;}
  if(command==Ms42::Command::Next){nextPage();continue;}
  if(command==Ms42::Command::Previous){Serial.println("UI_NOTICE forward_only");continue;}
#ifdef CAR_ENABLE_MS42_WIFI
  bool accepted=wifiCommand(monitor,command,now);
#else
  bool accepted=monitor.command(command,now);
#endif
  Serial.printf("MS42_COMMAND accepted=%s state=%s reads=%lu; no_retry_or_rejected_command_queue\n",accepted?"yes":"no",monitor.state(),(unsigned long)monitor.attempts());
 }
 if(!UsbHostRuntime::healthy() || !host.ready())commands.reset();
#ifdef CAR_ENABLE_MS42_WIFI
 // Check again after console work, immediately before the next scheduled TX.
 Ms42Wifi::processCommand(monitor,now,wifiCommand);
#endif
#ifdef CAR_ENABLE_MS42_WIFI
 recovery.acquire(monitor,now);
#endif
 if(transportReady)monitor.schedule(host,now);
#ifdef CAR_ENABLE_MS42_WIFI
 Ms42Wifi::settle(monitor);
 Ms42Wifi::update(monitor,recovery.transportReady(),host.stats.bytes,
                  host.txBytes,host.stats.lineErrors,host.stats.malformed,host.dropped,recovery.status());
#endif
}
} // namespace Ms42App
