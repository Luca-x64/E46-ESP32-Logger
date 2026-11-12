#pragma once
#include "ms42_ds2.h"
#include "ms42_analog.h"
#include <CarCore.h>

namespace Ms42 {
constexpr uint32_t monitorIntervalMs=1000, monitorQuietMs=300, monitorStaleMs=3000;
constexpr uint8_t monitorMaxReads=10;
enum class MonitorCommand { None, Read, Start, Live, Stop, Status, Next, Previous, Invalid };
// Whole lines only: a malformed prefix/suffix, long line or CRLF cannot start twice.
class MonitorCommands {
 char line_[32]{}; size_t used_=0; bool overflow_=false;
public:
 MonitorCommand feed(char c) {
  if(c!='\n' && c!='\r') {
   if(static_cast<unsigned char>(c)<32 || static_cast<unsigned char>(c)>126){overflow_=true;return MonitorCommand::None;}
   if(used_<sizeof(line_)-1)line_[used_++]=c;else overflow_=true;
   return MonitorCommand::None;
  }
  line_[used_]=0;
  MonitorCommand out=MonitorCommand::Invalid;
  if(!overflow_) {
   if(!used_)out=MonitorCommand::None;
   else if(!std::strcmp(line_,"READ_MS42"))out=MonitorCommand::Read;
   else if(!std::strcmp(line_,"START_MS42"))out=MonitorCommand::Start;
   else if(!std::strcmp(line_,"LIVE_MS42"))out=MonitorCommand::Live;
   else if(!std::strcmp(line_,"STOP_MS42"))out=MonitorCommand::Stop;
   else if(!std::strcmp(line_,"STATUS_MS42"))out=MonitorCommand::Status;
   else if(!std::strcmp(line_,"n"))out=MonitorCommand::Next;
   else if(!std::strcmp(line_,"p"))out=MonitorCommand::Previous;
  }
  reset();return out;
 }
 void reset(){used_=0;overflow_=false;}
};

// Pure controller: USB events are serviced by the caller before poll().
// poll() never submits TX; schedule() runs AFTER console STOP processing.
class Monitor {
 Exchange exchange_;
 AnalogSnapshot snapshot_{};
 uint32_t epoch_=0,lastRx_=0,lastAttempt_=0,at_=0;
 uint32_t txBefore_=0,lineBefore_=0,dropBefore_=0,malformedBefore_=0;
 uint32_t samples_=0,results_=0;
 uint32_t attempts_=0;
 uint8_t remaining_=0;
 bool continuous_=false;
 bool epochKnown_=false,ready_=false,running_=false,locked_=false;
 bool haveSnapshot_=false,linkValid_=false,handled_=true;
 const char* state_="disconnected";
 const char* reason_="none";
 void fault(const char* why) {
  continuous_=false;exchange_.abort();locked_=true;running_=false;remaining_=0;linkValid_=false;
  state_="fault";reason_=why;
  if(!handled_){handled_=true;++results_;}
 }
 void newConnection(uint32_t epoch,uint32_t now) {
  exchange_=Exchange{};epoch_=epoch;epochKnown_=true;ready_=running_=locked_=false;
  continuous_=false;attempts_=remaining_=0;lastRx_=now;handled_=true;linkValid_=false;
  state_="connecting";reason_="none";
 }
public:
 const char* state()const{return state_;}
 const char* reason()const{return reason_;}
 bool running()const{return running_;}
 bool waiting()const{return exchange_.waiting();}
 bool locked()const{return locked_;}
 bool continuous()const{return continuous_;}
 uint32_t attempts()const{return attempts_;}
 uint32_t samples()const{return samples_;}
 uint32_t results()const{return results_;}
 uint32_t at()const{return at_;}
 bool hasSnapshot()const{return haveSnapshot_;}
 bool linkValid()const{return linkValid_;}
 bool fresh(uint32_t now)const{return haveSnapshot_ && linkValid_ && uint32_t(now-at_)<=monitorStaleMs;}
 const char* dataStatus(uint32_t now)const {
  if(!haveSnapshot_)return "unavailable";
  if(!linkValid_)return "disconnected_or_error";
  return fresh(now)?"fresh":"stale";
 }
 const AnalogSnapshot& snapshot()const{return snapshot_;}
 const Exchange& exchange()const{return exchange_;}

 template<class Host> void poll(Host& host,uint32_t now,uint32_t epoch,bool healthy=true) {
  if(!epochKnown_ || epoch!=epoch_)newConnection(epoch,now);
  if(!healthy || !host.ready()) {
   if(ready_ || waiting())fault("transport_lost");
   ready_=false;running_=false;linkValid_=false;
   if(!locked_)state_="disconnected";
   return;
  }
  if(!ready_) {
   ready_=true;lastRx_=now;
   lineBefore_=host.stats.lineErrors;dropBefore_=host.dropped;malformedBefore_=host.stats.malformed;
   if(!locked_)state_="idle";
  }
  if(host.stats.lineErrors!=lineBefore_ || host.dropped!=dropBefore_ || host.stats.malformed!=malformedBefore_)
   fault("transport_counters");
  for(unsigned i=0;i<512;++i) {
   int b=host.read();if(b<0)break;
   lastRx_=now;exchange_.feed(uint8_t(b),now);
  }
  if(waiting()) {
   uint32_t sent=host.txBytes-txBefore_;
   if(sent==sizeof(request))exchange_.txCompleted();
   else if(sent>sizeof(request))fault("unexpected_tx_count");
  }
  exchange_.tick(now);
  if(!handled_ && !waiting()) {
   if(exchange_.result()!=Result::PositiveFrame){fault(name(exchange_.result()));return;}
   AnalogSnapshot decoded;
   const auto result=decodeAnalog(exchange_.frame(),exchange_.size(),decoded);
   if(result!=AnalogResult::Ok){fault(analogResultName(result));return;}
   snapshot_=decoded;at_=lastRx_;haveSnapshot_=linkValid_=true;++samples_;++results_;handled_=true;
   if(remaining_)--remaining_;
   if(!continuous_ && attempts_>=monitorMaxReads){running_=false;state_="limit";}
   else if(!continuous_ && !remaining_){running_=false;state_="stopped";}
   else if(!running_)state_="stopped";
  }
 }
 bool command(MonitorCommand command,uint32_t now) {
  if(command==MonitorCommand::Stop) {
   continuous_=false;running_=false;remaining_=0;
   if(!locked_)state_=waiting()?"stopping":(attempts_>=monitorMaxReads?"limit":"stopped");
   return true;
  }
  if(command!=MonitorCommand::Start && command!=MonitorCommand::Read && command!=MonitorCommand::Live)return false;
  if(!ready_ || locked_ || running_ || waiting() || (command!=MonitorCommand::Live && attempts_>=monitorMaxReads) ||
     (attempts_ && uint32_t(now-lastAttempt_)<monitorIntervalMs) || uint32_t(now-lastRx_)<monitorQuietMs)return false;
  continuous_=command==MonitorCommand::Live;
  remaining_=continuous_?0:(command==MonitorCommand::Read?1:uint8_t(monitorMaxReads-attempts_));
  running_=true;state_="running";reason_="none";return true;
 }
 template<class Host> void schedule(Host& host,uint32_t now) {
  if(!running_ || !ready_ || locked_ || waiting() || (!continuous_ && (!remaining_ || attempts_>=monitorMaxReads)))return;
  if((attempts_ && uint32_t(now-lastAttempt_)<monitorIntervalMs) || uint32_t(now-lastRx_)<monitorQuietMs)return;
  if(!host.ready()){fault("transport_lost");return;}
  if(attempts_!=UINT32_MAX)++attempts_; // Saturate: never wrap back into the bounded budget.
  lastAttempt_=now;txBefore_=host.txBytes;handled_=false;exchange_.start(now);
  if(host.write(request,sizeof(request))!=sizeof(request))fault("write_not_accepted");
 }
};

// Publish only compatible, named metrics. Candidate temperatures and mg/stroke
// must not be mistaken for validated oil temperature or OBD load percent.
inline void publishSnapshot(const AnalogSnapshot& s,car::Store& store,uint32_t at) {
 using car::Metric;using car::Source;
 store.put(Metric::Rpm,float(s.rpm),at,Source::Ms42);
 store.put(Metric::Speed,float(s.speedKph),at,Source::Ms42);
 store.put(Metric::Coolant,s.coolantC,at,Source::Ms42);
 store.put(Metric::Intake,s.intakeC,at,Source::Ms42);
 store.put(Metric::Voltage,s.batteryV,at,Source::Ms42);
 store.put(Metric::Maf,s.mafKgH/3.6f,at,Source::Ms42);
 store.put(Metric::Stft1,s.stftPercent[0],at,Source::Ms42);
 store.put(Metric::Stft2,s.stftPercent[1],at,Source::Ms42);
}
inline void invalidateMs42(car::Store& store) {
 for(auto& sample:store.values)if(sample.source==car::Source::Ms42)sample.valid=false;
}
} // namespace Ms42
