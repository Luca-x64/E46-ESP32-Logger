#pragma once
#include "usb_host_runtime.h"
#include "ms42_monitor.h"
namespace Ms42App {
Ms42::Monitor monitor;
Ms42::MonitorCommands commands;
uint32_t parserEpoch=0,published=0,reported=0;
void begin() {
 Serial.println("MS42_MONITOR mode=main_usb_ds2 boot_tx=disabled commands=READ_MS42,START_MS42,LIVE_MS42,STOP_MS42,STATUS_MS42 bounded_max_reads=10 live=until_stop_or_fault interval_ms=1000 stale_ms=3000");
 Serial.println("MS42_NOTICE reference=ADX candidate_oil_radiator=not_published lambda_ratio=unavailable o2_voltage=unavailable oil_pressure=unavailable");
 UsbHostRuntime::begin(true);
}
void render(const car::Store& store,uint32_t now) {
 Serial.printf("MS42_MONITOR state=%s reason=%s ready=%s reads=%lu samples=%lu data=%s age_ms=%lu mode=%s\n",
  monitor.state(),monitor.reason(),UsbHostRuntime::healthy()&&UsbHostRuntime::ftdi.ready()?"yes":"no",
  (unsigned long)monitor.attempts(),(unsigned long)monitor.samples(),monitor.dataStatus(now),
  (unsigned long)(monitor.hasSnapshot()?now-monitor.at():0),monitor.continuous()?"live":"bounded");
 if(monitor.fresh(now)) {
  const auto& s=monitor.snapshot();
  Serial.printf("MS42_DATA rpm=%u speed_kph=%u coolant_c=%.2f intake_c=%.2f battery_v=%.3f\n",unsigned(s.rpm),unsigned(s.speedKph),double(s.coolantC),double(s.intakeC),double(s.batteryV));
  Serial.printf("MS42_DATA maf_g_s=%.3f stft_b1_pct=%.3f stft_b2_pct=%.3f source=MS42_ADX\n",double(store.values[size_t(car::Metric::Maf)].value),double(s.stftPercent[0]),double(s.stftPercent[1]));
 }
 const auto& h=UsbHostRuntime::ftdi;
 Serial.printf("FTDI_STATUS ready=%s rx=%lu tx=%lu errors=%lu malformed=%lu dropped=%lu\n",h.ready()?"yes":"no",(unsigned long)h.stats.bytes,(unsigned long)h.txBytes,(unsigned long)h.stats.lineErrors,(unsigned long)h.stats.malformed,(unsigned long)h.dropped);
}
void poll(car::Store& store) {
 UsbHostRuntime::poll();
 uint32_t now=millis();
 if(parserEpoch!=UsbHostRuntime::connectionEpoch){commands.reset();parserEpoch=UsbHostRuntime::connectionEpoch;}
 auto& host=UsbHostRuntime::ftdi;
 monitor.poll(host,now,UsbHostRuntime::connectionEpoch,UsbHostRuntime::healthy());
 if(!monitor.linkValid())Ms42::invalidateMs42(store);
 if(monitor.samples()!=published){Ms42::publishSnapshot(monitor.snapshot(),store,monitor.at());published=monitor.samples();}
 if(monitor.results()!=reported){
  const auto& e=monitor.exchange();
  Serial.printf("MS42_FRAME status=%s reason=%s at=%lu echo=%s raw=",Ms42::name(e.result()),monitor.reason(),(unsigned long)monitor.at(),e.echoSeen()?"yes":"no");
  for(size_t i=0;i<e.size();++i)Serial.printf("%02X",e.frame()[i]);
  Serial.println();reported=monitor.results();
 }
 // Consume commands before any scheduled TX so STOP cancels future submissions.
 for(unsigned i=0;i<64 && Serial.available();++i) {
  auto command=commands.feed(char(Serial.read()));
  if(command==Ms42::MonitorCommand::None)continue;
  if(command==Ms42::MonitorCommand::Status){render(store,now);continue;}
  if(command==Ms42::MonitorCommand::Next || command==Ms42::MonitorCommand::Previous){
   Serial.println("MS42_NOTICE compact_monitor_has_one_page");continue;
  }
  bool accepted=monitor.command(command,now);
  Serial.printf("MS42_COMMAND accepted=%s state=%s reads=%lu; no_retry_or_rejected_command_queue\n",accepted?"yes":"no",monitor.state(),(unsigned long)monitor.attempts());
 }
 if(!UsbHostRuntime::healthy() || !host.ready())commands.reset();
 monitor.schedule(host,now);
}
} // namespace Ms42App
