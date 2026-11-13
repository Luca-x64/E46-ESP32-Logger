#include "ms42_ds2.h"
#include "ms42_commands.h"
#include <cstdio>
#include <cstdlib>
#include <vector>
static int checks=0;
#define CHECK(x) do {if(!(x)){std::fprintf(stderr,"FAIL %d: %s\n",__LINE__,#x);std::exit(1);}++checks;}while(0)
using namespace Ms42;
void feed(Exchange& e,const std::vector<uint8_t>& data,uint32_t now=10){for(auto b:data)e.feed(b,now);}
std::vector<uint8_t> frame(uint8_t status=0xa0){std::vector<uint8_t> d={0x12,6,status,0x55,0xaa};uint8_t x=0;for(auto b:d)x^=b;d.push_back(x);return d;}
int main(){
 Exchange e;CHECK(e.result()==Result::Idle);e.feed(0,0);CHECK(e.result()==Result::Idle);
 uint8_t x=0;for(auto b:request)x^=b;CHECK(x==0);
 e.start(0);feed(e,frame());e.tick(150);CHECK(e.waiting());e.txCompleted();e.tick(150);CHECK(e.result()==Result::PositiveFrame && !e.echoSeen());
 e.start(0);feed(e,{request,request+sizeof(request)});CHECK(e.waiting()&&e.echoSeen()&&e.size()==0);
 auto f=frame();for(size_t i=0;i<f.size();++i){e.feed(f[i],20+uint32_t(i));CHECK(e.waiting());}
 e.txCompleted();e.tick(124);CHECK(e.waiting());e.tick(125);CHECK(e.result()==Result::PositiveFrame);
 e.start(0);feed(e,frame(0xa1));e.txCompleted();e.tick(110);CHECK(e.result()==Result::EcuStatus);
 e.start(0);e.feed(0x13,1);CHECK(e.result()==Result::Address);
 for(uint8_t n : std::vector<uint8_t>{0,1,2,3,129,255}){e.start(0);e.feed(0x12,0);e.feed(n,0);CHECK(e.result()==Result::Length);}
 e.start(0);f=frame();f.back()^=1;feed(e,f);CHECK(e.result()==Result::Checksum);
 e.start(0);feed(e,frame());e.feed(0x12,11);CHECK(e.result()==Result::ExtraData);
 e.start(0);feed(e,{request,request+sizeof(request)});feed(e,{request,request+sizeof(request)});CHECK(e.result()==Result::ExtraData);
 e.start(0);feed(e,{request,request+sizeof(request)});e.txCompleted();e.tick(2000);CHECK(e.result()==Result::Timeout);
 e.start(0);feed(e,{0x12,6,0xa0});e.tick(2000);CHECK(e.result()==Result::Timeout);
 e.start(0);e.feed(0x12,2000);CHECK(e.result()==Result::Timeout);
 e.start(0);e.abort();CHECK(e.result()==Result::Transport);e.tick(3000);CHECK(e.result()==Result::Transport);
 e.start(0xfffffff0u);e.tick(0x7c0);CHECK(e.result()==Result::Timeout);
 // Max bounded frame and payload containing request bytes are legal.
 f.assign(128,0);f[0]=0x12;f[1]=128;f[2]=0xa0;for(size_t i=0;i<sizeof(request);++i)f[i+3]=request[i];x=0;for(size_t i=0;i<127;++i)x^=f[i];f[127]=x;
 e.start(0);feed(e,f);e.txCompleted();e.tick(110);CHECK(e.result()==Result::PositiveFrame && e.size()==128);
 // First real vehicle capture; provenance in docs/evidenze/ms42-analog-2026-11-12.json.
 const std::vector<uint8_t> captured={0x12,0x26,0xa0,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x5b,0x5c,0x54,0x5b,0xb0,0x00,0x00,0x15,0xc4,0x8f,0xed,0xa0,0x78,0x71,0x80,0x00,0x80,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x08,0x08,0x00,0x36};
 e.start(0);feed(e,{request,request+sizeof(request)},10);
 for(size_t i=0;i<captured.size();++i)e.feed(captured[i],20+uint32_t(i));
 e.txCompleted();e.tick(157);
 CHECK(e.result()==Result::PositiveFrame && e.echoSeen() && e.size()==38);
 CHECK(!std::memcmp(e.frame(),captured.data(),captured.size()));
 ConsoleCommands c;int commands=0;
 for(char b:std::vector<char>{'R','E','A','D','_','M','S','4','2'}){CHECK(c.feed(b)==Command::None);}
 CHECK(c.feed('\r')==Command::Read);CHECK(c.feed('\n')==Command::None);
 // The standalone probe accepts only Read even though the parser is shared.
 for(const char* text:{"READ_MS42x\n","xREAD_MS42\n","READ_MS4\n","READ_MS42","xxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxREAD_MS42\n",
                       "START_MS42\n","LIVE_MS42\n","STOP_MS42\n","STATUS_MS42\n","n\np\n"}) {
  c.reset();for(const char* b=text;*b;++b)commands+=c.feed(*b)==Command::Read;
 }
 CHECK(commands==0);c.reset();for(const char* b="READ_MS42\nREAD_MS42\n";*b;++b)commands+=c.feed(*b)==Command::Read;CHECK(commands==2);
 CHECK(!requestTimingReady(299,0,0,0));CHECK(requestTimingReady(300,0,0,0));
 CHECK(!requestTimingReady(1299,1,300,320));CHECK(requestTimingReady(1300,1,300,320));
 CHECK(!requestTimingReady(1300,1,300,1001));
 const uint32_t base=0xfffffff0u;
 CHECK(!requestTimingReady(base+999,1,base,base));CHECK(requestTimingReady(base+1000,1,base,base));
 std::printf("PASS %d DS2 checks (synthetic frames plus recorded vehicle response)\n",checks);
}
