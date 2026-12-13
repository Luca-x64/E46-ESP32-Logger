#pragma once
#include "ms42_ds2.h"
#include "ms42_analog.h"
#include "ms42_commands.h"

namespace Ms42 {
constexpr uint32_t monitorStaleMs=3000;

// Pure controller: USB events are serviced by the caller before poll().
// poll() never submits TX; schedule() runs AFTER console STOP processing.
class Monitor {
 enum class LinkPhase { Data, RequestFast, CheckFast, RequestStandard, CheckStandard };
 const bool autoBaud_;
 LinkPhase phase_=LinkPhase::Data;
 uint32_t activeBaud_=standardBaud,hostBaud_=standardBaud;
 bool speedConsidered_=false,restoreOnFailure_=false,uartError_=false;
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
  phase_=LinkPhase::Data;activeBaud_=hostBaud_=standardBaud;
  speedConsidered_=restoreOnFailure_=uartError_=false;
 }
 uint32_t desiredBaud()const {
  switch(phase_) {
   case LinkPhase::RequestFast:case LinkPhase::CheckStandard:return standardBaud;
   case LinkPhase::CheckFast:case LinkPhase::RequestStandard:return fastBaud;
   case LinkPhase::Data:return activeBaud_;
  }
  return standardBaud;
 }
 void finishBaudCommand() {
  if(phase_==LinkPhase::RequestFast) {
   // The ACK is 12 04 A0 B6 at the old rate. A lost ACK can still leave the DME at 125 kbaud.
   restoreOnFailure_=!uartError_ && exchange_.result()==Result::PositiveFrame && exchange_.size()==4;
   const bool refused=!uartError_ && exchange_.result()==Result::EcuStatus;
   phase_=refused?LinkPhase::Data:LinkPhase::CheckFast;
  } else {
   phase_=LinkPhase::CheckStandard;
  }
  handled_=true;
  if(!running_)state_="stopped";
 }
 void readFailed(const char* why) {
  linkValid_=false;
  if(phase_==LinkPhase::CheckFast) {
   phase_=restoreOnFailure_?LinkPhase::RequestStandard:LinkPhase::CheckStandard;
  } else if(phase_==LinkPhase::Data && autoBaud_ && continuous_ && hostBaud_==fastBaud) {
   // The DME can reset to 9600 while the USB adapter stays at 125 kbaud.
   speedConsidered_=false;
   phase_=LinkPhase::CheckStandard;
  } else if(phase_==LinkPhase::Data && autoBaud_ && continuous_ && !speedConsidered_) {
   // An ESP32 restart can leave the DME at the previously negotiated rate.
   restoreOnFailure_=false;
   phase_=LinkPhase::CheckFast;
  } else {
   phase_=LinkPhase::Data;
   activeBaud_=standardBaud;
   fault(why);
   return;
  }
  handled_=true;
  if(!running_)state_="stopped";
 }
public:
 explicit Monitor(bool autoBaud=false):autoBaud_(autoBaud) {}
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
 uint32_t baud()const{return linkValid_?activeBaud_:0;}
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
  if(host.baudChanging()) return;
  if(host.baud()!=hostBaud_) {
   hostBaud_=host.baud();lastRx_=now;lineBefore_=host.stats.lineErrors;
  }
  const bool lineError=host.stats.lineErrors!=lineBefore_;
  lineBefore_=host.stats.lineErrors;
  const bool changingLink=autoBaud_ && (phase_!=LinkPhase::Data || hostBaud_==fastBaud || (continuous_ && !speedConsidered_));
  if(host.dropped!=dropBefore_ || host.stats.malformed!=malformedBefore_ || (lineError && !changingLink))
   fault("transport_counters");
  if(lineError && waiting()) uartError_=true;
  for(unsigned i=0;i<512;++i) {
   int b=host.read();if(b<0)break;
   lastRx_=now;exchange_.feed(uint8_t(b),now);
  }
  if(waiting()) {
   uint32_t sent=host.txBytes-txBefore_;
   if(sent==exchange_.outgoingSize())exchange_.txCompleted();
   else if(sent>exchange_.outgoingSize())fault("unexpected_tx_count");
  }
  exchange_.tick(now);
  if(!handled_ && !waiting()) {
   if(exchange_.result()==Result::Timeout && host.txBytes-txBefore_!=exchange_.outgoingSize()) {
    fault("tx_timeout");
    return;
   }
   if(phase_==LinkPhase::RequestFast || phase_==LinkPhase::RequestStandard) {finishBaudCommand();return;}
   if(uartError_ || exchange_.result()!=Result::PositiveFrame) {
    readFailed(uartError_?"uart_line_error":name(exchange_.result()));return;
   }
   AnalogSnapshot decoded;
   const auto result=decodeAnalog(exchange_.frame(),exchange_.size(),decoded);
   if(result!=AnalogResult::Ok){readFailed(analogResultName(result));return;}
   phase_=LinkPhase::Data;activeBaud_=hostBaud_;
   // Check on the first valid reading of a live session, before another request can be sent.
   if(autoBaud_ && continuous_ && running_ && !speedConsidered_) {
    speedConsidered_=true;
    if(activeBaud_==standardBaud && decoded.rpm==0)phase_=LinkPhase::RequestFast;
   }
   snapshot_=decoded;at_=lastRx_;haveSnapshot_=linkValid_=true;++samples_;++results_;handled_=true;
   if(remaining_)--remaining_;
   if(!continuous_ && attempts_>=maxBoundedReads){running_=false;state_="limit";}
   else if(!continuous_ && !remaining_){running_=false;state_="stopped";}
   else if(!running_)state_="stopped";
  }
 }
 // Only the Wi-Fi recovery controller uses these to resume automatic acquisition.
 void retryEcu() {
  if (ready_ && locked_ && !waiting()) {locked_=false;speedConsidered_=false;}
 }
 bool usbFault() const {
  return locked_ && (!std::strcmp(reason_, "transport_counters") ||
      !std::strcmp(reason_, "write_not_accepted") ||
      !std::strcmp(reason_, "unexpected_tx_count") ||
      !std::strcmp(reason_, "tx_timeout"));
 }
 void interruptTransport() { fault("transport_lost"); }
 bool command(Command command,uint32_t now) {
  if(command==Command::Stop) {
   continuous_=false;running_=false;remaining_=0;
   if(!locked_)state_=waiting()?"stopping":(attempts_>=maxBoundedReads?"limit":"stopped");
   return true;
  }
  if(command!=Command::Start && command!=Command::Read && command!=Command::Live)return false;
  if(!ready_ || locked_ || running_ || waiting() || (command!=Command::Live && attempts_>=maxBoundedReads) ||
     !requestTimingReady(now,attempts_,lastAttempt_,lastRx_))return false;
  continuous_=command==Command::Live;
  remaining_=continuous_?0:(command==Command::Read?1:uint8_t(maxBoundedReads-attempts_));
  running_=true;state_="running";reason_="none";return true;
 }
 template<class Host> void schedule(Host& host,uint32_t now) {
  if(!running_ || !ready_ || locked_ || waiting() || (!continuous_ && (!remaining_ || attempts_>=maxBoundedReads)))return;
  if(!requestTimingReady(now,attempts_,lastAttempt_,lastRx_))return;
  if(!host.ready()){fault("transport_lost");return;}
  if(host.baudChanging())return;
  if(!continuous_ && phase_==LinkPhase::RequestFast)phase_=LinkPhase::Data;
  const auto baud=desiredBaud();
  if(baud!=host.baud()) {
   if(!host.setBaud(baud))fault("write_not_accepted");
   return;
  }
  const uint8_t* frame=request;
  size_t size=sizeof(request);
  if(phase_==LinkPhase::RequestFast) {frame=raiseBaud;size=sizeof(raiseBaud);}
  else if(phase_==LinkPhase::RequestStandard) {frame=restoreBaud;size=sizeof(restoreBaud);}
  else if(attempts_!=UINT32_MAX)++attempts_; // Saturate: never wrap back into the bounded budget.
  lastAttempt_=now;txBefore_=host.txBytes;handled_=false;uartError_=false;
  exchange_.start(now,frame,size,phase_==LinkPhase::Data?timeoutMs:baudProbeTimeoutMs);
  if(host.write(frame,size)!=size)fault("write_not_accepted");
 }
};

} // namespace Ms42
