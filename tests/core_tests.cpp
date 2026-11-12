#include <CarCore.h>
#include <KLine.h>
#include <cstdlib>
#include <cstdio>
#include <deque>
#include <vector>
#include <algorithm>
using namespace car;
int checks=0;
#define CHECK(x) do {++checks;if(!(x)){std::fprintf(stderr,"FAIL line %d: %s\n",__LINE__,#x);std::exit(1);}}while(false)
bool close(float a,float b){return std::abs(a-b)<0.001f;}
struct Wire:KWire {
  std::deque<uint8_t> input;std::vector<uint8_t> output;std::vector<bool> levels;
  bool high=true,uart=false,echo=true;
  void gpioMode()override{uart=false;}
  void level(bool h)override{levels.push_back(h);}
  bool rxHigh()override{return high;}
  void uartMode(uint32_t baud)override{CHECK(baud==10400);uart=true;}
  int read()override{if(input.empty())return -1;int b=input.front();input.pop_front();return b;}
  void write(uint8_t b)override{output.push_back(b);if(echo)input.push_back(b);}
  void clear()override{input.clear();}
  void inject(std::initializer_list<uint8_t> bytes){for(auto b:bytes)input.push_back(b);}
};
uint32_t handshake(KLine& k,Wire& w,uint32_t base=0,uint8_t keyword=8){
  k.begin(base);k.tick(base+3000);CHECK(k.state()==KLine::State::Slow);
  for(uint32_t t=base+3200;t<=base+5000;t+=200)k.tick(t);
  CHECK(k.state()==KLine::State::Sync);
  w.inject({0x55,keyword,keyword});k.tick(base+5001);k.tick(base+5002);k.tick(base+5003);
  if(keyword!=8 && keyword!=0x94)return base+5003;
  k.tick(base+5028);k.tick(base+5029);w.inject({0xCC});k.tick(base+5030);
  CHECK(k.state()==KLine::State::Ready);return base+5030;
}
uint32_t request(KLine& k,Wire& w,uint32_t t,uint8_t pid){
  size_t start=w.output.size();t+=150;k.tick(t);
  for(int i=0;i<100 && k.state()!=KLine::State::Reply;++i)k.tick(++t);
  CHECK(k.state()==KLine::State::Reply);CHECK(w.output.size()==start+6);
  CHECK(w.output[start]==0x68 && w.output[start+3]==1 && w.output[start+4]==pid);
  CHECK(sum(w.output.data()+start,5)==w.output[start+5]);return t;
}
void reply(KLine& k,Wire& w,uint32_t t,uint8_t pid,std::initializer_list<uint8_t> payload,uint8_t src=0x12){
  std::vector<uint8_t> b={0x48,0x6B,src,0x41,pid};b.insert(b.end(),payload);b.push_back(sum(b.data(),b.size()));
  for(auto x:b)w.input.push_back(x);k.tick(t);
}
int main(){
  Store s;uint8_t rpm[]={0x1F,0x40};CHECK(decodePid(0x0C,rpm,2,s,10));CHECK(close(s.values[0].value,2000));
  CHECK(!decodePid(0x0C,rpm,1,s,10));CHECK(!decodePid(0xFF,rpm,2,s,10));
  uint8_t temp[]={130};decodePid(5,temp,1,s,10);CHECK(close(s.values[2].value,90));
  uint8_t o2[]={180,128};decodePid(0x14,o2,2,s,10);CHECK(close(s.values[size_t(Metric::O2_1)].value,.9f));
  uint8_t lambda[]={0x80,0,0,0};decodePid(0x24,lambda,4,s,10);CHECK(close(s.values[size_t(Metric::Lambda1)].value,1));
  s.put(Metric::Rpm,1,0xFFFFFFF0);CHECK(s.fresh(Metric::Rpm,4,20));CHECK(!s.fresh(Metric::Rpm,5,20));
  s.put(Metric::Rpm,NAN,30);CHECK(s.values[0].at==0xFFFFFFF0);
  Support support;uint8_t bits[]={0x80,0,0,1};CHECK(support.set(0,bits,4));CHECK(support.has(1));CHECK(support.has(32));CHECK(!support.has(2));CHECK(!support.has(33));CHECK(!support.set(96,bits,4));
  uint8_t packet[]={0x48,0x6B,0x12,0x41,0x0C,0x1F,0x40,0};packet[7]=sum(packet,7);
  CHECK(isoReply(packet,8,0x0C,0x48,0x6B,0x12));CHECK(!isoReply(packet,8,0x0C,0x48,0x6B,0x13));
  packet[7]^=1;CHECK(!isoReply(packet,8,0x0C,0x48,0x6B,-1));CHECK(!isoReply(packet,4,0x0C,0x48,0x6B,-1));
  IbusParser parser;Frame f;uint8_t ib[]={0x50,4,0x68,0x32,0x11,0};for(int i=0;i<5;++i)ib[5]^=ib[i];
  for(int i=0;i<6;++i)CHECK(parser.feed(ib[i],i,f)==(i==5));CHECK(f.id==0x5068 && f.len==6);
  ib[5]^=1;for(auto b:ib)CHECK(!parser.feed(b,10,f));CHECK(parser.errors==1);
  parser.feed(0x50,20,f);parser.feed(0xFF,21,f);CHECK(parser.errors==2);
  parser.feed(0x50,30,f);parser.feed(4,60,f);CHECK(parser.errors==3);parser.reset();
  Match rule{true,Frame::Bus::Ibus,0x5068,false,6,4,0xFF,0x11};CHECK(rule.matches(f));rule.offset=7;CHECK(!rule.matches(f));
  Frame cf;cf.id=0x123;cf.len=2;cf.data[0]=0xFF;cf.data[1]=0x9C;
  CanSignal sig{true,0x123,false,0,2,false,true,.1f,0,Metric::Oil};sig.apply(cf,s,100);
  CHECK(close(s.values[size_t(Metric::Oil)].value,-10));cf.len=1;sig.apply(cf,s,200);CHECK(s.values[size_t(Metric::Oil)].at==100);
  Navigation nav;nav.move(-1);CHECK(nav.index()==std::size(pages)-1);nav.move(1);CHECK(nav.index()==0);
  nav.wheel(1,0,500,250);CHECK(nav.index()==0);nav.wheel(0,1,500,250);
  nav.cruise(true,2);nav.wheel(1,3,500,250);CHECK(nav.index()==1);nav.wheel(1,4,500,250);CHECK(nav.index()==1);
  nav.wheel(0,5,500,250);nav.cruise(false,6);nav.wheel(1,7,500,250);CHECK(nav.index()==1);
  nav.cruise(true,8);nav.wheel(-1,509,500,250);CHECK(nav.index()==1);
  Button button;CHECK(!button.update(true,0,35));CHECK(!button.update(false,10,35));CHECK(!button.update(true,20,35));CHECK(button.update(true,55,35));CHECK(!button.update(true,100,35));
  Wire w;Store ks;KLine k(w,ks,{});uint32_t t=handshake(k,w);
  const bool expected[]={true,false,true,true,false,false,true,true,false,false,true};
  CHECK(w.levels.size()==std::size(expected));for(size_t i=0;i<std::size(expected);++i)CHECK(w.levels[i]==expected[i]);
  t=request(k,w,t,0);reply(k,w,t+1,0,{0,0x10,0,0});CHECK(k.responses==1 && k.support.has(0x0C));CHECK(k.selectedEcu()==0x12);
  t=request(k,w,t+1,0x0C);reply(k,w,t+1,0x0C,{0x1F,0x40},0x13);CHECK(k.responses==1);
  reply(k,w,t+2,0x0C,{0x1F,0x40});CHECK(k.responses==2 && close(ks.values[0].value,2000));
  for(int i=0;i<3;++i){t=request(k,w,t+2,0x0C);t+=401;k.tick(t);}CHECK(k.state()==KLine::State::Backoff);CHECK(k.timeouts==3);
  Wire w2;Store s2;KLine k2(w2,s2,{});handshake(k2,w2,0,0x8F);CHECK(k2.state()==KLine::State::Backoff && k2.unsupportedKeywords==1);CHECK(w2.output.empty());
  Wire w3;Store s3;KSettings c3;c3.echo=false;w3.echo=false;KLine k3(w3,s3,c3);t=handshake(k3,w3);
  t=request(k3,w3,t,0);reply(k3,w3,t+1,0,{0,0,0,0});CHECK(k3.responses==1);
  Wire w4;Store s4;KLine k4(w4,s4,{});w4.high=false;k4.begin(0);k4.tick(9000);CHECK(k4.state()==KLine::State::Idle);
  w4.high=true;k4.tick(12000);k4.tick(12221);CHECK(k4.state()==KLine::State::Backoff);
  // Full support discovery follows continuation bits and stops after block 40.
  Wire w5;Store s5;KLine k5(w5,s5,{});t=handshake(k5,w5);
  t=request(k5,w5,t,0);reply(k5,w5,t+1,0,{0,0,0,1});
  t=request(k5,w5,t+1,0x20);reply(k5,w5,t+1,0x20,{0,0,0,1});
  t=request(k5,w5,t+1,0x40);reply(k5,w5,t+1,0x40,{0x40,0,0,0});
  CHECK(k5.support.has(0x42) && !k5.support.has(0x46));
  t=request(k5,w5,t+1,0x42);reply(k5,w5,t+1,0x42,{0x36,0xB0});
  CHECK(close(s5.values[size_t(Metric::Voltage)].value,14));
  // Valid negative reply is a failed transaction and never updates data.
  t=request(k5,w5,t+1,0x42);uint8_t neg[]={0x48,0x6B,0x12,0x7F,0x01,0x12,0};neg[6]=sum(neg,6);
  for(auto x:neg)w5.input.push_back(x);k5.tick(t+1);CHECK(k5.lastNegative==0x12 && k5.responses==4);
  // A corrupt packet does not update the sample; a later valid reply can recover.
  t=request(k5,w5,t+1,0x42);w5.inject({0x48,0x6B,0x12,0x41,0x42,0x36,0xB0,0});k5.tick(t+1);
  CHECK(k5.responses==4);reply(k5,w5,t+2,0x42,{0x36,0xB0});CHECK(k5.responses==5);
  // Reconnect after timeout, then start a new discovery session.
  k.tick(t+20000);CHECK(k.state()==KLine::State::Idle);k.tick(t+23000);CHECK(k.state()==KLine::State::Slow);
  CHECK(!k.support.known[0] && k.selectedEcu()==-1);
  // Wrong local echo must terminate the session, never be parsed as ECU data.
  Wire w6;Store s6;KLine k6(w6,s6,{});t=handshake(k6,w6);k6.tick(t+150);k6.tick(t+151);
  w6.input.clear();w6.input.push_back(0);k6.tick(t+152);CHECK(k6.state()==KLine::State::Backoff);
  // Navigation remains correct across the unsigned millisecond rollover.
  Navigation wrap;wrap.cruise(true,0xFFFFFFF0);CHECK(wrap.allowed(20,40));CHECK(!wrap.allowed(30,40));
  std::printf("PASS %d checks\n",checks);return 0;
}
