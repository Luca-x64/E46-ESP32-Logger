#include "ms42_monitor.h"
#include <cstdio>
#include <cstdlib>
#include <deque>
#include <vector>
#include <string>
#include <cmath>
int checks=0;
#define CHECK(x) do{if(!(x)){std::fprintf(stderr,"FAIL %d: %s\n",__LINE__,#x);std::exit(1);}++checks;}while(0)
struct Host {
 struct {uint32_t lineErrors=0,malformed=0;} stats;
 uint32_t dropped=0,txBytes=0,writes=0;
 bool active=true,accept=true;
 std::deque<uint8_t> rx;
 bool ready()const{return active;}
 int read(){if(rx.empty())return -1;auto x=rx.front();rx.pop_front();return x;}
 size_t write(const uint8_t* p,size_t n){
  CHECK(n==sizeof(Ms42::request) && !std::memcmp(p,Ms42::request,n));++writes;
  return accept?n:0;
 }
};
std::vector<uint8_t> frame() {
 const std::string hex="1226A0000000000000005C5C545BB0000015C48FBAA078718000800000000000000008080066";
 std::vector<uint8_t> out;for(size_t i=0;i<hex.size();i+=2)out.push_back(uint8_t(std::strtoul(hex.substr(i,2).c_str(),nullptr,16)));return out;
}
void checksum(std::vector<uint8_t>& f){f.back()=0;for(size_t i=0;i+1<f.size();++i)f.back()^=f[i];}
using Ms42::Monitor;using Ms42::MonitorCommand;
void reply(Monitor& m,Host& h,uint32_t sent,uint32_t epoch=1,bool echo=true) {
 h.txBytes+=5;
 if(echo)for(auto b:Ms42::request)h.rx.push_back(b);
 for(auto b:frame())h.rx.push_back(b);
 m.poll(h,sent+20,epoch);CHECK(m.waiting());
 m.poll(h,sent+120,epoch);CHECK(!m.waiting() && !m.locked());
}
void send(Monitor& m,Host& h,uint32_t now,MonitorCommand c=MonitorCommand::Read) {
 CHECK(m.command(c,now));m.schedule(h,now);CHECK(m.waiting());
}
int main(){
 {
  Ms42::MonitorCommands parser;
  auto feed=[&](const std::string& s){std::vector<MonitorCommand> v;for(char c:s){auto x=parser.feed(c);if(x!=MonitorCommand::None)v.push_back(x);}return v;};
  auto c=feed("START_MS42\r\nSTOP_MS42\nREAD_MS42\nSTATUS_MS42\n");
  CHECK(c.size()==4 && c[0]==MonitorCommand::Start && c[1]==MonitorCommand::Stop && c[2]==MonitorCommand::Read && c[3]==MonitorCommand::Status);
  for(const auto& s:{" START_MS42\n","START_MS42suffix\n","READ_MS42x\n", "start_ms42\n"})CHECK(feed(s)==std::vector<MonitorCommand>{MonitorCommand::Invalid});
  CHECK(feed(std::string(64,'x')+"START_MS42\n")==std::vector<MonitorCommand>{MonitorCommand::Invalid});
  CHECK(feed(std::string("START_MS42\0suffix\n",18))==std::vector<MonitorCommand>{MonitorCommand::Invalid});
  CHECK(feed("START_MS42\b\n")==std::vector<MonitorCommand>{MonitorCommand::Invalid});
  CHECK(feed("START_MS").empty());parser.reset();CHECK(feed("42\n")==std::vector<MonitorCommand>{MonitorCommand::Invalid});
 }
 {
  Monitor m;Host h;car::Store store;
  m.poll(h,0,1);for(uint32_t t=1;t<10000;t+=100)m.schedule(h,t);
  CHECK(h.writes==0 && !m.hasSnapshot());CHECK(!m.command(MonitorCommand::Read,299));
  send(m,h,300);CHECK(!m.command(MonitorCommand::Start,301));reply(m,h,300);
  CHECK(m.at()==320 && m.snapshot().rpm==0 && m.snapshot().coolantC==21);
  CHECK(m.snapshot().mafKgH==0 && std::fabs(m.snapshot().stftPercent[0])<0.0001);
  CHECK(m.samples()==1 && m.results()==1 && !m.running());
  Ms42::publishSnapshot(m.snapshot(),store,m.at());
  CHECK(store.values[size_t(car::Metric::Coolant)].at==320 && store.values[size_t(car::Metric::Coolant)].source==car::Source::Ms42);
  CHECK(!store.values[size_t(car::Metric::Oil)].valid && !store.values[size_t(car::Metric::Load)].valid && !store.values[size_t(car::Metric::Lambda1)].valid);
  auto snapshot=m.snapshot();snapshot.mafKgH=36;Ms42::publishSnapshot(snapshot,store,320);
  CHECK(std::fabs(store.values[size_t(car::Metric::Maf)].value-10)<0.0001);
  CHECK(std::string(m.dataStatus(3320))=="fresh" && std::string(m.dataStatus(3321))=="stale");
  CHECK(m.fresh(3320) && !m.fresh(3321));CHECK(!m.command(MonitorCommand::Read,1299));
  m.schedule(h,10000);CHECK(h.writes==1);
  h.active=false;m.poll(h,10001,2);CHECK(!m.fresh(10001) && !m.running());
  Ms42::invalidateMs42(store);CHECK(!store.values[size_t(car::Metric::Rpm)].valid);
  h.active=true;m.poll(h,10002,3);m.schedule(h,11000);CHECK(h.writes==1 && m.attempts()==0 && !m.fresh(11000));
  send(m,h,11000);reply(m,h,11000,3,false);CHECK(m.samples()==2);
 }
 {
  Monitor m;Host h;m.poll(h,0,1);send(m,h,300,MonitorCommand::Start);
  CHECK(m.command(MonitorCommand::Stop,301));CHECK(m.waiting() && !m.running());
  reply(m,h,300);m.schedule(h,1300);CHECK(h.writes==1 && m.attempts()==1);
  // STOP/START cannot replenish the per-connection ten-attempt budget.
  send(m,h,1300,MonitorCommand::Start);reply(m,h,1300);
  for(uint32_t t=2300;t<=9300;t+=1000){m.schedule(h,t);CHECK(m.waiting());reply(m,h,t);}
  CHECK(m.attempts()==10 && h.writes==10 && !m.running() && std::string(m.state())=="limit");
  CHECK(m.command(MonitorCommand::Stop,10000));CHECK(!m.command(MonitorCommand::Start,10300));m.schedule(h,20000);CHECK(h.writes==10);
 }
 {
  Monitor m;Host h;m.poll(h,0,1);CHECK(m.command(MonitorCommand::Start,300));CHECK(m.command(MonitorCommand::Stop,300));m.schedule(h,300);CHECK(h.writes==0);
  send(m,h,300,MonitorCommand::Start);reply(m,h,300);
  m.schedule(h,1299);CHECK(h.writes==1);CHECK(m.command(MonitorCommand::Stop,1300));m.schedule(h,1300);CHECK(h.writes==1);
 }
 {
  Monitor m;Host h;m.poll(h,0,1);send(m,h,300,MonitorCommand::Start);
  h.active=false;m.poll(h,301,1);CHECK(m.locked() && !m.running() && !m.fresh(301));
  h.active=true;m.poll(h,1000,1);CHECK(!m.command(MonitorCommand::Start,2000));m.schedule(h,2000);CHECK(h.writes==1);
  m.poll(h,2100,2);m.schedule(h,3000);CHECK(!m.locked() && h.writes==1); // new connection never auto starts
 }
 // Every transaction error must latch, suppress publication, and prevent retries.
 for(auto acquisition:{MonitorCommand::Start,MonitorCommand::Live})
 for(int mode=0;mode<9;++mode){
  Monitor m;Host h;m.poll(h,0,1);send(m,h,300,acquisition);
  auto f=frame();
  if(mode==0)f.back()^=1;
  if(mode==1){f[2]=0xa1;checksum(f);}
  if(mode==2){f.erase(f.end()-2);f[1]=uint8_t(f.size());checksum(f);}
  if(mode==3)f.push_back(0);
  if(mode==4)++h.stats.lineErrors;
  if(mode==5)++h.dropped;
  if(mode==6)++h.stats.malformed;
  if(mode!=7)h.txBytes+=5;
  if(mode!=8)for(auto b:f)h.rx.push_back(b);
  m.poll(h,320,1);m.poll(h,420,1);m.poll(h,2300,1);
  CHECK(m.locked() && !m.running() && m.samples()==0 && !m.fresh(2300));
  CHECK(!m.command(MonitorCommand::Start,10000));CHECK(!m.command(MonitorCommand::Live,10000));CHECK(m.command(MonitorCommand::Stop,10000));
  m.schedule(h,20000);CHECK(h.writes==1 && m.results()==1);
 }
 {
  Monitor m;Host h;m.poll(h,0,1);h.accept=false;CHECK(m.command(MonitorCommand::Read,300));m.schedule(h,300);CHECK(m.locked() && m.attempts()==1 && m.results()==1);
 }
 {
  Monitor m;Host h;m.poll(h,0,1);send(m,h,300);h.txBytes=6;m.poll(h,301,1);CHECK(m.locked());
 }
 {
  Monitor m;Host h;m.poll(h,0,1);send(m,h,300);reply(m,h,300);++h.stats.lineErrors;m.poll(h,500,1);CHECK(m.locked() && !m.linkValid() && !m.fresh(500));
 }
 {
  Monitor m;Host h;m.poll(h,0,1);h.rx.push_back(0);m.poll(h,250,1);CHECK(!m.command(MonitorCommand::Read,549));send(m,h,550);reply(m,h,550);
 }
 {
  Monitor m;Host h;uint32_t base=0xffffff00u;h.txBytes=0xfffffffeu;
  m.poll(h,base,1);send(m,h,base+300);reply(m,h,base+300);
  CHECK(m.fresh(base+3320) && !m.fresh(base+3321));CHECK(!m.command(MonitorCommand::Read,base+1299));send(m,h,base+1300);reply(m,h,base+1300);
 }
 {
  Monitor m;Host h;m.poll(h,0,1);send(m,h,300,MonitorCommand::Start);reply(m,h,300);
  m.poll(h,600,1,false);CHECK(m.locked() && !m.running() && !m.linkValid());m.schedule(h,1300);CHECK(h.writes==1);
 }
 {
  Ms42::MonitorCommands p;
  MonitorCommand c=MonitorCommand::None;
  for(char b:std::string("LIVE_MS42\r\n")){auto next=p.feed(b);if(next!=MonitorCommand::None)c=next;}
  CHECK(c==MonitorCommand::Live);
  for(char b:std::string("LIVE_MS42suffix\n"))c=p.feed(b);
  CHECK(c==MonitorCommand::Invalid);
 }
 {
  Monitor m;Host h;m.poll(h,0,1);send(m,h,300,MonitorCommand::Start);
  for(uint32_t t=300;t<=9300;t+=1000){if(t!=300)m.schedule(h,t);reply(m,h,t);}
  CHECK(m.attempts()==10 && !m.running());
  // Explicit LIVE can leave the bounded limit; it does not reset the count.
  send(m,h,10300,MonitorCommand::Live);
  for(uint32_t t=10300;t<=309300;t+=1000){
   if(t!=10300)m.schedule(h,t);
   CHECK(!m.command(MonitorCommand::Live,t));
   reply(m,h,t);m.schedule(h,t+999);
   CHECK(m.running() && m.continuous() && !m.waiting());
  }
  CHECK(m.attempts()==310 && h.writes==310 && m.samples()==310);
  m.schedule(h,310300);CHECK(m.waiting());
  CHECK(m.command(MonitorCommand::Stop,310301));reply(m,h,310300);
  m.schedule(h,311300);CHECK(h.writes==311 && !m.running() && !m.continuous());
  CHECK(!m.command(MonitorCommand::Start,311300));
  send(m,h,311300,MonitorCommand::Live);reply(m,h,311300);
  h.active=false;m.poll(h,311500,2);CHECK(!m.linkValid() && !m.running() && !m.continuous());
  h.active=true;m.poll(h,312000,3);m.schedule(h,313000);
  CHECK(h.writes==312 && m.attempts()==0 && !m.continuous());
 }
 {
  Monitor m;Host h;uint32_t base=0xffffff00u;m.poll(h,base,1);
  CHECK(m.command(MonitorCommand::Live,base+300));CHECK(m.command(MonitorCommand::Stop,base+300));m.schedule(h,base+300);CHECK(h.writes==0);
  send(m,h,base+300,MonitorCommand::Live);reply(m,h,base+300);
  m.schedule(h,base+1299);CHECK(h.writes==1);m.schedule(h,base+1300);reply(m,h,base+1300);
  CHECK(m.command(MonitorCommand::Stop,base+1500));m.schedule(h,base+2300);CHECK(h.writes==2);
 }
 std::printf("PASS %d MS42 monitor checks\n",checks);
}
