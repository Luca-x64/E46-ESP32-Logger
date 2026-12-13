#pragma once
#include <cstddef>
#include <cstdint>
#include <cstring>
namespace Ms42 {
constexpr uint8_t request[]={0x12,0x05,0x0b,0x03,0x1f};
// MS42 TunerPro ADX: request the new UART rate at the current rate.
constexpr uint32_t standardBaud=9600, fastBaud=125000, baudProbeTimeoutMs=500;
constexpr uint8_t raiseBaud[]={0x12,0x08,0x91,0x01,0xe8,0x48,0x00,0x2a};
constexpr uint8_t restoreBaud[]={0x12,0x08,0x91,0x00,0x25,0x80,0x00,0x2e};
constexpr uint32_t timeoutMs=2000, quietMs=100;
constexpr uint32_t requestIntervalMs=600, requestQuietMs=300;
constexpr uint8_t maxBoundedReads=10;

inline bool requestTimingReady(uint32_t now,uint32_t attempts,uint32_t lastAttempt,uint32_t lastRx) {
 return (!attempts || uint32_t(now-lastAttempt)>=requestIntervalMs) &&
        uint32_t(now-lastRx)>=requestQuietMs;
}
enum class Result { Idle, Waiting, PositiveFrame, EcuStatus, Timeout, Address, Length, Checksum, ExtraData, Transport };
// Single bounded exchange. No scan, resynchronization, retries or signal decoding.
class Exchange {
 uint8_t frame_[128]{}; size_t used_=0; uint32_t started_=0,last_=0;
 const uint8_t* outgoing_=request;
 size_t outgoingSize_=sizeof(request);
 uint32_t timeout_=timeoutMs;
 bool candidate_=false,echo_=false,txDone_=false;
 Result result_=Result::Idle;
 public:
 Result result() const {return result_;}
 bool waiting() const {return result_==Result::Waiting;}
 bool echoSeen() const {return echo_;}
 const uint8_t* frame() const {return frame_;}
 size_t size() const {return used_;}
 size_t outgoingSize() const {return outgoingSize_;}
 void start(uint32_t now, const uint8_t* outgoing=request, size_t count=sizeof(request), uint32_t timeout=timeoutMs) {
  outgoing_=outgoing;outgoingSize_=count;timeout_=timeout;
  used_=0;started_=last_=now;candidate_=echo_=txDone_=false;result_=Result::Waiting;
 }
 void abort() {if(waiting())result_=Result::Transport;}
 void txCompleted() {txDone_=true;}
 void feed(uint8_t b,uint32_t now) {
  if(!waiting())return;
  if(uint32_t(now-started_)>=timeout_){result_=Result::Timeout;return;}
  if(candidate_){result_=Result::ExtraData;return;}
  last_=now;frame_[used_++]=b;
  if(used_==1 && b!=0x12){result_=Result::Address;return;}
  if(used_==2 && (b<4 || b>sizeof(frame_))){result_=Result::Length;return;}
  if(used_<2 || used_!=frame_[1])return;
  uint8_t sum=0;for(size_t i=0;i<used_;++i)sum^=frame_[i];
  if(sum){result_=Result::Checksum;return;}
  if(used_==outgoingSize_ && !std::memcmp(frame_,outgoing_,outgoingSize_)) {
   if(echo_){result_=Result::ExtraData;return;}
   echo_=true;used_=0;return;
  }
  candidate_=true;
 }
 void tick(uint32_t now) {
  if(!waiting())return;
  if(uint32_t(now-started_)>=timeout_){result_=Result::Timeout;return;}
  if(candidate_ && txDone_ && uint32_t(now-last_)>=quietMs)
   result_=frame_[2]==0xa0?Result::PositiveFrame:Result::EcuStatus;
 }
};
inline const char* name(Result r) {
 switch(r) {
 case Result::Idle:return "idle";case Result::Waiting:return "waiting";
 case Result::PositiveFrame:return "positive_frame_layout_unverified";
 case Result::EcuStatus:return "ecu_status_not_positive";
 case Result::Timeout:return "timeout";case Result::Address:return "wrong_address";
 case Result::Length:return "invalid_length";case Result::Checksum:return "bad_checksum";
 case Result::ExtraData:return "unexpected_extra_data";default:return "transport_error";
 }
}
}
