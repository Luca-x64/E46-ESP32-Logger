#pragma once
#include <cstddef>
#include <cstdint>
#include <cstring>
namespace Ms42 {
constexpr uint8_t request[]={0x12,0x05,0x0b,0x03,0x1f};
constexpr uint32_t timeoutMs=2000, quietMs=100;
enum class Result { Idle, Waiting, PositiveFrame, EcuStatus, Timeout, Address, Length, Checksum, ExtraData, Transport };
// Single bounded exchange. No scan, resynchronization, retries or signal decoding.
class Exchange {
 uint8_t frame_[128]{}; size_t used_=0; uint32_t started_=0,last_=0;
 bool candidate_=false,echo_=false,txDone_=false;
 Result result_=Result::Idle;
 public:
 Result result() const {return result_;}
 bool waiting() const {return result_==Result::Waiting;}
 bool echoSeen() const {return echo_;}
 const uint8_t* frame() const {return frame_;}
 size_t size() const {return used_;}
 void start(uint32_t now) {used_=0;started_=last_=now;candidate_=echo_=txDone_=false;result_=Result::Waiting;}
 void abort() {if(waiting())result_=Result::Transport;}
 void txCompleted() {txDone_=true;}
 void feed(uint8_t b,uint32_t now) {
  if(!waiting())return;
  if(uint32_t(now-started_)>=timeoutMs){result_=Result::Timeout;return;}
  if(candidate_){result_=Result::ExtraData;return;}
  last_=now;frame_[used_++]=b;
  if(used_==1 && b!=0x12){result_=Result::Address;return;}
  if(used_==2 && (b<4 || b>sizeof(frame_))){result_=Result::Length;return;}
  if(used_<2 || used_!=frame_[1])return;
  uint8_t sum=0;for(size_t i=0;i<used_;++i)sum^=frame_[i];
  if(sum){result_=Result::Checksum;return;}
  if(used_==sizeof(request) && !std::memcmp(frame_,request,sizeof(request))) {
   if(echo_){result_=Result::ExtraData;return;}
   echo_=true;used_=0;return;
  }
  candidate_=true;
 }
 void tick(uint32_t now) {
  if(!waiting())return;
  if(uint32_t(now-started_)>=timeoutMs){result_=Result::Timeout;return;}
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
// Exact complete command only. Long lines cannot trigger via a matching suffix.
class Command {
 char line[24]{};size_t used=0;bool overflow=false;
 public:
 void reset(){used=0;overflow=false;}
 bool feed(char c) {
  if(c=='\r'||c=='\n') {bool yes=!overflow && used==9 && !std::memcmp(line,"READ_MS42",9);reset();return yes;}
  if(used==sizeof(line)){overflow=true;return false;}line[used++]=c;return false;
 }
};
}
