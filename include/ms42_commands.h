#pragma once
#include <cstddef>
#include <cstring>

namespace Ms42 {
enum class Command { None, Read, Start, Live, Stop, Status, Next, Previous, Invalid, RetryLink, RestartMonitor };

// The console parser recognizes whole lines. The monitor decides which commands it allows.
// No partial command, overlong line or CRLF can trigger a second request.
class ConsoleCommands {
 char line_[32]{};
 size_t used_=0;
 bool invalid_=false;

 Command decode() const {
  if(invalid_)return Command::Invalid;
  if(!used_)return Command::None;
  if(!std::strcmp(line_,"READ_MS42"))return Command::Read;
  if(!std::strcmp(line_,"START_MS42"))return Command::Start;
  if(!std::strcmp(line_,"LIVE_MS42"))return Command::Live;
  if(!std::strcmp(line_,"STOP_MS42"))return Command::Stop;
  if(!std::strcmp(line_,"STATUS_MS42"))return Command::Status;
  if(!std::strcmp(line_,"n"))return Command::Next;
  if(!std::strcmp(line_,"p"))return Command::Previous;
  return Command::Invalid;
 }

public:
 Command feed(char c) {
  if(c=='\r' || c=='\n') {
   line_[used_]=0;
   const Command result=decode();
   reset();
   return result;
  }
  if(static_cast<unsigned char>(c)<32 || static_cast<unsigned char>(c)>126 || used_==sizeof(line_)-1)
   invalid_=true;
  else
   line_[used_++]=c;
  return Command::None;
 }
 void reset(){used_=0;invalid_=false;}
};
} // namespace Ms42
