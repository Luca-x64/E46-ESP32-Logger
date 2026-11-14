#include "display_ui.h"
#include <cstdio>
#include <cstdlib>
#include <limits>
#include <cstring>
#include <iostream>
int checks=0;
#define CHECK(x) do{if(!(x)){std::fprintf(stderr,"FAIL %d: %s\n",__LINE__,#x);std::exit(1);}++checks;}while(0)
int main(int argc,char** argv){
 using namespace DisplayUi;
 if(argc==2 && std::strcmp(argv[1],"--replay-gear")==0){
  // Offline whitespace-separated stdin: id, milliseconds, RPM, speed. No I/O to devices.
  GearEstimator estimator;unsigned id,at;double rpm,speed;
  while(std::cin>>id>>at>>rpm>>speed)
   std::printf("%u\n",estimator.update(rpm,speed,id,at));
  return 0;
 }
 if(argc==2 && std::strcmp(argv[1],"--simulate")==0){
  std::puts("OFFLINE 5161BS simulation; no COM, GPIO, USB or vehicle I/O.");
  std::printf("Config=%s button=%d common=%s\n",DisplayConfig::id,DisplayConfig::buttonPin,DisplayConfig::commonAnode?"anode":"cathode");
  for(char symbol: "0123456789-"){
   if(!symbol)break;
   const uint8_t mask=digitSegments(symbol);
   std::printf("\nSymbol %c mask=%02X\n",symbol,unsigned(mask));
   std::printf(" %c \n%c%c%c\n%c%c%c\n",mask&1?'_':' ',mask&32?'|':' ',mask&64?'_':' ',mask&2?'|':' ',mask&16?'|':' ',mask&8?'_':' ',mask&4?'|':' ');
   for(unsigned i=0;i<7;++i){
    const bool on=mask&(1u<<i);
    const bool high=DisplayConfig::commonAnode?!on:on;
    std::printf(" %c GPIO%d=%s(%s)",char('a'+i),DisplayConfig::segmentPins[i],high?"HIGH":"LOW",on?"on":"off");
   }
   std::puts("");
  }
  return 0;
 }
 ForwardButton button;
 CHECK(!button.update(true,0,35));
 CHECK(!button.update(true,100,35)); // Held at boot: no navigation.
 CHECK(!button.update(false,110,35));CHECK(!button.update(false,145,35));
 CHECK(!button.update(true,200,35));CHECK(!button.update(false,205,35));
 CHECK(!button.update(true,210,35));CHECK(!button.update(true,244,35));
 CHECK(button.update(true,245,35));CHECK(!button.update(true,2000,35));
 CHECK(!button.update(false,2001,35));CHECK(!button.update(false,2036,35));
 CHECK(!button.update(true,2100,35));CHECK(button.update(true,2135,35));
 ForwardButton wrap;
 CHECK(!wrap.update(false,0xffffff00u,35));CHECK(!wrap.update(true,0xfffffff0u,35));
 CHECK(wrap.update(true,20,35));

 const unsigned speeds[]={16,28,42,57,69};
 for(unsigned g=1;g<=5;++g){
  GearEstimator estimator;
  CHECK(estimator.update(2000,speeds[g-1],1,0)==0);
  CHECK(estimator.update(2000,speeds[g-1],1,1000)==0);
  CHECK(estimator.update(2000,speeds[g-1],2,1000)==g);
  CHECK(estimator.update(2000,speeds[g-1],3,5000)==0);
  CHECK(estimator.update(2000,speeds[g-1],4,6000)==g);
  CHECK(estimator.update(2000,0,5,7000)==0);
 }
 GearEstimator transitions;
 CHECK(transitions.update(2000,42,1,0)==0);CHECK(transitions.update(2000,42,2,1000)==3);
 CHECK(transitions.update(2000,57,3,2000)==0);CHECK(transitions.update(2000,57,4,3000)==4);
 CHECK(transitions.update(2000,64,5,4000)==0);
 CHECK(transitions.update(std::numeric_limits<double>::quiet_NaN(),42,6,5000)==0);
 GearEstimator wrapGear;
 CHECK(wrapGear.update(2000,42,1,0xffffff00u)==0);CHECK(wrapGear.update(2000,42,2,744)==3);
 GearEstimator lowSpeed;
 CHECK(lowSpeed.update(735,6,1,0)==0);CHECK(lowSpeed.update(735,6,2,1000)==1);
 CHECK(lowSpeed.update(735,4,3,2000)==0);
 GearEstimator road;
 // Actual 13-Nov acceleration excerpt; expected gear is inferred, not labelled.
 const unsigned roadRpm[]={1381,1617,1846,2073,2306,2525,1593,1656};
 const unsigned roadSpeed[]={16,17,21,24,27,29,33,33};
 const unsigned roadGear[]={0,0,2,2,2,2,0,3};
 for(unsigned i=0;i<8;++i)CHECK(road.update(roadRpm[i],roadSpeed[i],i,i*1000)==roadGear[i]);
 GearEstimator ambiguous;
 CHECK(ambiguous.update(2000,68,1,0)==0);
 CHECK(ambiguous.update(2300,68,2,1000)==0); // Interval includes fourth AND fifth.
 GearEstimator historyGap;
 CHECK(historyGap.update(2073,24,1,0)==0);
 CHECK(historyGap.update(2306,27,2,3000)==0);
 CHECK(historyGap.update(2306,27,3,6000)==0);

 GearEstimator tracking;
 CHECK(tracking.update(2000,38,1,0)==0);CHECK(tracking.update(2000,38,2,1000)==0);
 CHECK(tracking.update(2000,42,3,2000)==0);CHECK(tracking.update(2000,42,4,3000)==3);
 CHECK(tracking.update(2000,38,5,4000)==3); // Wider band only after confirmation.
 CHECK(tracking.update(2000,50,6,5000)==0); // Do not fill an unsupported sample.
 CHECK(tracking.update(2000,50,6,5500)==0); // Duplicate is not a second miss.
 CHECK(tracking.update(2000,42,7,6000)==3);
 CHECK(tracking.update(2000,50,8,7000)==0);CHECK(tracking.update(2000,50,9,8000)==0);
 CHECK(tracking.update(2000,42,10,9000)==0);CHECK(tracking.update(2000,42,11,10000)==3);
 CHECK(tracking.update(2000,52,12,11000)==0);CHECK(tracking.update(2000,52,13,12000)==0);
 GearEstimator expire;
 CHECK(expire.update(2000,42,1,0)==0);CHECK(expire.update(2000,42,2,1000)==3);
 CHECK(expire.update(2000,50,3,2000)==0);CHECK(expire.update(2000,42,4,4000)==0);
 CHECK(expire.update(2000,42,5,5000)==3);
 GearEstimator trackingAmbiguity;
 CHECK(trackingAmbiguity.update(2000,57,1,0)==0);CHECK(trackingAmbiguity.update(2000,57,2,1000)==4);
 CHECK(trackingAmbiguity.update(2000,63,3,2000)==0);
 CHECK(trackingAmbiguity.update(2000,57,4,3000)==0);CHECK(trackingAmbiguity.update(2000,57,5,4000)==4);
 GearEstimator wrapTracking;
 CHECK(wrapTracking.update(2000,42,1,0xfffff000u)==0);
 CHECK(wrapTracking.update(2000,42,2,0xfffff3e8u)==3);
 CHECK(wrapTracking.update(2000,38,3,0xfffff7d0u)==3);
 CHECK(wrapTracking.update(2000,50,4,0xfffffbb8u)==0);
 CHECK(wrapTracking.update(2000,42,5,0xffffffa0u)==3);
 CHECK(wrapTracking.update(2000,38,6,904)==3);

 GearEstimator rapid;
 CHECK(rapid.update(2000,16,0,0)==0);CHECK(rapid.update(2000,16,1,1000)==1);
 CHECK(rapid.update(2600,17,2,2000)==1);
 CHECK(rapid.update(1300,18,3,3000)==0);CHECK(rapid.update(1300,18,4,4000)==2);
 rapid.reset();CHECK(rapid.update(2000,16,0,0)==0);CHECK(rapid.update(2600,17,1,1000)==0);
 for(unsigned scenario=0;scenario<5;++scenario){
  GearEstimator guard;guard.update(2000,16,0,0);guard.update(2000,16,1,1000);
  const double rpm[]={2600,2600,2800,2600,2600},speed[]={16,15,17,17,17};
  const uint32_t time[]={2000,2000,2000,4000,1100};
  CHECK(guard.update(rpm[scenario],speed[scenario],2,time[scenario])==0);
 }
 GearEstimator history;
 CHECK(history.update(1200,16,0,0)==0);CHECK(history.update(1266,16,1,1000)==2);
 CHECK(history.update(1433,16,2,2000)==2);CHECK(history.update(1433,16,2,2800)==2);
 CHECK(history.update(1680,17,3,3000)==2);
 history.reset();CHECK(history.update(1680,17,4,4000)==0);
 GearEstimator historyExpired;
 historyExpired.update(1200,16,0,0);historyExpired.update(1266,16,1,1000);
 CHECK(historyExpired.update(1433,16,2,2400)==2);CHECK(historyExpired.update(1680,17,3,3800)==0);
 GearEstimator rapidWrap;
 rapidWrap.update(2000,16,0,0xfffffc00u);CHECK(rapidWrap.update(2000,16,1,0xffffffe8u)==1);
 CHECK(rapidWrap.update(2600,17,2,976)==1);
 for(unsigned g=0;g<5;++g)for(double rate:{.10,.20,.30,.34})for(double lag:{0.,.5,1.}){
  GearEstimator modelGear;double prev=1500;
  for(unsigned i=0;i<9;++i){
   double rpm=1500*std::pow(1+rate,i<3?0:i<6?i-2:3);
   const double delayed=(1-lag)*rpm+lag*prev;
   const double speed=std::round(delayed*60*DisplayConfig::circumferenceMm/(DisplayConfig::ratios[g]*DisplayConfig::finalDrive*1000000));
   const unsigned actual=modelGear.update(rpm,speed,i,i*1000);
   CHECK(actual==0 || actual==g+1);prev=rpm;
  }
 }

 Model model;
 for(unsigned i=0;i<12;++i){CHECK(model.index()==i%4);model.next();}
 Ms42::AnalogSnapshot s;s.rpm=2000;s.speedKph=42;s.oilCandidateC=50;s.stftPercent[0]=2.5;s.stftPercent[1]=-3;
 model.update(s,true,1,1000,1);CHECK(model.gear()==0);
 model.update(s,true,2,2000,1);CHECK(model.gear()==3);
 CHECK(model.value(DisplayConfig::FieldId::oil_candidate_c).number==50);
 CHECK(!model.value(DisplayConfig::FieldId::ltft_b1_pct).valid);
 CHECK(!model.value(DisplayConfig::FieldId::ltft_b2_pct).valid);
 model.next();CHECK(model.view().page->count==2);
 CHECK(model.view().cells[1].value.number==3);
 model.update(s,false,2,2000,1);CHECK(model.gear()==0);CHECK(!model.view().cells[0].value.valid);
 model.update(s,true,3,3000,1);CHECK(model.gear()==0);
 model.update(s,true,4,4000,1);CHECK(model.gear()==3);
 model.update(s,true,5,5000,2);CHECK(model.gear()==0); // Reconnect invalidates confirmation.
 struct Capture:Renderer {PageView last;void present(const PageView& v)override{last=v;}} renderer;
 renderer.present(model.view());CHECK(renderer.last.index==1);
 CHECK(gearSegments(0)==0x40);CHECK(gearSegments(6)==0x40);
 CHECK(gearSegments(1)==0x06);CHECK(gearSegments(2)==0x5b);CHECK(gearSegments(3)==0x4f);
 CHECK(gearSegments(4)==0x66);CHECK(gearSegments(5)==0x6d);
 for(unsigned g=0;g<=5;++g)for(unsigned bit=0;bit<7;++bit)
  CHECK(segmentLevel(g,bit,true)!=segmentLevel(g,bit,false));
 CHECK(!segmentLevel(0,6,true));CHECK(segmentLevel(0,0,true));
 // Canonical segment sets independently verify all glyphs used in the simulation.
 const char* expected[]={"abcdef","bc","abdeg","abcdg","bcfg","acdfg","acdefg","abc","abcdefg","abcdfg","g"};
 for(unsigned digit=0;digit<11;++digit){
  uint8_t mask=0;for(const char* p=expected[digit];*p;++p)mask|=uint8_t(1u<<(*p-'a'));
  CHECK(digitSegments(digit<10?char('0'+digit):'-')==mask);
 }
 CHECK(digitSegments('R')==0);CHECK(digitSegments('N')==0);
 std::printf("%d display/button/gear checks passed\n",checks);
}
