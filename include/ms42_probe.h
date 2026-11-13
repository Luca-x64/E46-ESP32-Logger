#pragma once
#include "ms42_ds2.h"
#include "ms42_analog.h"
#include "ms42_commands.h"
// Explicit reads only, up to 10 attempts per connection; any error locks further requests.
class Ms42Probe {
 Ms42::Exchange exchange;
 Ms42::ConsoleCommands command;
 uint8_t attempts=0;
 uint32_t lastAttempt=0;
 bool used=false,wasReady=false,reported=false;
 uint32_t lastRx=0,txBefore=0,errorBefore=0,dropBefore=0,malformedBefore=0;
 void report() {
  if(reported || exchange.result()==Ms42::Result::Idle || exchange.waiting())return;
  reported=true;
  Serial.printf("MS42_RESULT status=%s echo=%s size=%u raw=",Ms42::name(exchange.result()),exchange.echoSeen()?"yes":"no",unsigned(exchange.size()));
  for(size_t i=0;i<exchange.size();++i)Serial.printf("%02X",exchange.frame()[i]);
  Serial.printf("; attempt=%u\n",unsigned(attempts));
  if(exchange.result()==Ms42::Result::PositiveFrame) {
   Ms42::AnalogSnapshot snapshot;
   const auto result=Ms42::decodeAnalog(exchange.frame(),exchange.size(),snapshot);
   if(result==Ms42::AnalogResult::Ok) {
    used=false; // A new explicit command may follow after the rate limit.
    Serial.printf("MS42_SNAPSHOT interpretation=MS42_ADX_reference rpm=%u coolant_raw=%u coolant_c=%.2f independent_measurement_verified=no\n",unsigned(snapshot.rpm),unsigned(snapshot.coolantRaw),double(snapshot.coolantC));
    Serial.printf("MS42_TEMPS intake_c=%.2f oil_candidate_c=%.2f radiator_candidate_c=%.2f battery_v=%.3f\n",double(snapshot.intakeC),double(snapshot.oilCandidateC),double(snapshot.radiatorCandidateC),double(snapshot.batteryV));
    Serial.printf("MS42_FUEL stft_b1_pct=%.3f stft_b2_pct=%.3f heater_pre_b1_pct=%.2f heater_pre_b2_pct=%.2f heater_post_b1_pct=%.2f heater_post_b2_pct=%.2f lambda_ratio=unavailable o2_voltage=unavailable\n",double(snapshot.stftPercent[0]),double(snapshot.stftPercent[1]),double(snapshot.heaterPercent[0]),double(snapshot.heaterPercent[1]),double(snapshot.heaterPercent[2]),double(snapshot.heaterPercent[3]));
    Serial.printf("MS42_ENGINE speed_kph=%u pedal_pct=%.2f throttle_pct=%.2f maf_kg_h=%.2f ignition_deg=%.2f injection_ms=%.3f load_mg_stroke=%.3f idle_actuator_pct=%.2f idle_duty_pct=%.2f fan_raw=%u\n",unsigned(snapshot.speedKph),double(snapshot.pedalPercent),double(snapshot.throttlePercent),double(snapshot.mafKgH),double(snapshot.ignitionDeg),double(snapshot.injectionMs),double(snapshot.loadMgStroke),double(snapshot.idleActuatorPercent),double(snapshot.idleDutyPercent),unsigned(snapshot.fanRaw));
   } else Serial.printf("MS42_DECODE_REJECTED reason=%s\n",Ms42::analogResultName(result));
  }
 }
 public:
 void disconnected(){exchange.abort();report();command.reset();used=false;attempts=0;wasReady=false;exchange=Ms42::Exchange{};}
 void poll(FtdiHost& host,uint32_t now) {
  if(!host.ready()) {exchange.abort();report();wasReady=false;command.reset();return;}
  if(!wasReady){wasReady=true;lastRx=now;Serial.println("MS42_READY command=READ_MS42+newline max_reads=10 min_interval_ms=1000 error_locks_tx=yes baud=9600 format=8E1");}
  if(exchange.waiting() && (host.stats.lineErrors!=errorBefore || host.dropped!=dropBefore || host.stats.malformed!=malformedBefore))exchange.abort();
  int b;while((b=host.read())>=0){lastRx=now;exchange.feed(uint8_t(b),now);}
  if(exchange.waiting() && uint32_t(host.txBytes-txBefore)==sizeof(Ms42::request))exchange.txCompleted();
  exchange.tick(now);report();
 }
 void console(char c,FtdiHost& host,uint32_t now) {
  if(command.feed(c)!=Ms42::Command::Read)return;
  if(!host.ready()||!wasReady||used||attempts>=Ms42::maxBoundedReads||
     !Ms42::requestTimingReady(now,attempts,lastAttempt,lastRx)) {
   Serial.println("MS42_REJECTED not_ready_or_busy_or_rate_limit_or_locked; no_request_queued");return;
  }
  ++attempts;lastAttempt=now;
  used=true;reported=false;txBefore=host.txBytes;errorBefore=host.stats.lineErrors;dropBefore=host.dropped;malformedBefore=host.stats.malformed;
  exchange.start(now);
  if(host.write(Ms42::request,sizeof(Ms42::request))!=sizeof(Ms42::request)){exchange.abort();report();return;}
  Serial.println("MS42_TX_ACCEPTED hex=12050B031F; awaiting_USB_completion_and_response");
 }
};
