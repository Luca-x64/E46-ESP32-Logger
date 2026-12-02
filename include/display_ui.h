#pragma once
#include "display_config_generated.h"
#include "ms42_analog.h"
#include <array>
#include <cmath>
#include <cstdint>
#include <iterator>

namespace DisplayUi {
// Pure logic: no GPIO, serial, USB or diagnostic requests here.
class ForwardButton {
 bool raw_=false, stable_=false, armed_=false;
 uint32_t changed_=0;
public:
 bool update(bool pressed,uint32_t now,uint32_t debounce) {
  if(pressed!=raw_){raw_=pressed;changed_=now;}
  if(uint32_t(now-changed_)<debounce)return false;
  if(!raw_)armed_=true; // A button held at boot must first be released.
  if(raw_==stable_)return false;
  stable_=raw_;
  if(!stable_ || !armed_)return false;
  armed_=false;return true;
 }
};

class GearEstimator {
 uint32_t lastId_=0,lastAt_=0;
 bool seen_=false;
 bool previousValid_=false;
 double previousRpm_=0,previousSpeed_=0;
 bool olderValid_=false;
 double olderRpm_=0,olderSpeed_=0;
 uint32_t olderAt_=0;
 unsigned olderGear_=0;
 unsigned candidate_=0,count_=0,gear_=0;
 unsigned tracked_=0,misses_=0;
 uint32_t acceptedAt_=0;
 void clearTracking(){tracked_=misses_=0;}
public:
 void reset(){seen_=previousValid_=olderValid_=false;candidate_=count_=gear_=0;clearTracking();}
 unsigned update(double rpm,double speed,uint32_t sampleId,uint32_t at) {
  using namespace DisplayConfig;
  if(seen_ && sampleId==lastId_)return gear_;
  const uint32_t step=uint32_t(at-lastAt_);
  if(seen_ && (step<minSampleMs || step>maxSampleMs)){candidate_=count_=0;clearTracking();}
  if(tracked_ && uint32_t(at-acceptedAt_)>maxReacquireMs)clearTracking();
  const unsigned previousGear=gear_;
  const double oldRpm=previousRpm_,oldSpeed=previousSpeed_;
  const uint32_t oldAt=lastAt_;
  const bool previousValid=previousValid_;
  const double anchorRpm=olderRpm_,anchorSpeed=olderSpeed_;
  const uint32_t anchorAt=olderAt_;
  const unsigned anchorGear=olderGear_;
  const bool anchorValid=olderValid_;
  olderValid_=previousValid_;olderRpm_=oldRpm;olderSpeed_=oldSpeed;olderAt_=oldAt;olderGear_=previousGear;
  seen_=true;lastId_=sampleId;lastAt_=at;gear_=0;
  if(!std::isfinite(rpm) || !std::isfinite(speed) || rpm<minRpm || speed<minSpeed){previousValid_=false;candidate_=count_=0;clearTracking();return 0;}
  // Bounded uncertainty for delayed speed during moderate acceleration.
  // Do not extrapolate; exclude gaps, RPM drops/jumps and falling road speed.
  double lowRpm=rpm;
  if(previousValid_ && step>=minSampleMs && step<=maxAccelHistoryMs &&
     previousRpm_<=rpm && rpm<=previousRpm_*(1+maxAccelFraction) &&
     speed>=previousSpeed_-speedResolution)lowRpm=previousRpm_;
  previousRpm_=rpm;previousSpeed_=speed;previousValid_=true;
  const double speedPerRpm=60*circumferenceMm/(finalDrive*1000000);
  const double allowance=tolerance*speed+speedResolution;
  unsigned match=0,matches=0;
  for(unsigned i=0;i<std::size(ratios);++i)
   if(lowRpm*speedPerRpm/ratios[i]<=speed+allowance && rpm*speedPerRpm/ratios[i]>=speed-allowance){match=i+1;++matches;}
  // Expanded interval is only an ambiguity veto for acquisition.
  if(previousValid && step>=minSampleMs && step<=maxAccelHistoryMs &&
     oldRpm*(1+maxAccelFraction)<rpm && rpm<=oldRpm*(1+trackingMaxAccelFraction) && speed>=oldSpeed){
   unsigned rapidMatches=0;
   for(unsigned i=0;i<std::size(ratios);++i)
    if(oldRpm*speedPerRpm/ratios[i]<=speed+allowance && rpm*speedPerRpm/ratios[i]>=speed-allowance)++rapidMatches;
   if(rapidMatches>1)matches=rapidMatches;
  }
  if(matches>1 || (matches==1 && match!=tracked_))clearTracking();
  if(tracked_){
   const double trackingAllowance=trackingTolerance*speed+speedResolution;
   unsigned trackingMatch=0,trackingMatches=0;
   for(unsigned i=0;i<std::size(ratios);++i)
    if(lowRpm*speedPerRpm/ratios[i]<=speed+trackingAllowance && rpm*speedPerRpm/ratios[i]>=speed-trackingAllowance){trackingMatch=i+1;++trackingMatches;}
   if(trackingMatches>1){clearTracking();candidate_=count_=0;return 0;}
   if(trackingMatches==1 && trackingMatch==tracked_){
    gear_=candidate_=tracked_;count_=confirmations;acceptedAt_=at;misses_=0;return gear_;
   }
   // Fallback only after the original tracker has no match. No new acquisition,
   // no ambiguity resolution, and no extension for flat/falling road speed.
   double trackingLowRpm=lowRpm;
   if(previousValid && previousGear==tracked_ && step>=minSampleMs && step<=maxAccelHistoryMs &&
      oldRpm<rpm && rpm<=oldRpm*(1+trackingMaxAccelFraction) && speed>oldSpeed){
    trackingLowRpm=std::fmin(trackingLowRpm,oldRpm);
    if(anchorValid && anchorGear==tracked_ && anchorRpm<oldRpm && oldRpm<=anchorRpm*(1+trackingMaxAccelFraction) &&
       anchorSpeed<=oldSpeed && uint32_t(oldAt-anchorAt)>=minSampleMs && uint32_t(oldAt-anchorAt)<=maxAccelHistoryMs &&
       uint32_t(at-anchorAt)<=trackingMaxHistoryMs && rpm<=anchorRpm*(1+trackingMaxTotalAccelFraction))
     trackingLowRpm=std::fmin(trackingLowRpm,anchorRpm);
   }
   if(trackingMatches==0 && trackingLowRpm<lowRpm){
    unsigned accelMatch=0,accelMatches=0;
    for(unsigned i=0;i<std::size(ratios);++i)
     if(trackingLowRpm*speedPerRpm/ratios[i]<=speed+trackingAllowance && rpm*speedPerRpm/ratios[i]>=speed-trackingAllowance){accelMatch=i+1;++accelMatches;}
    if(accelMatches==1 && accelMatch==tracked_){
     gear_=candidate_=tracked_;count_=confirmations;acceptedAt_=at;misses_=0;return gear_;
    }
   }
  }
  if(matches!=1){candidate_=count_=0;if(++misses_>1)clearTracking();return 0;}
  count_=match==candidate_?count_+1:1;candidate_=match;
  if(count_>=confirmations){count_=confirmations;gear_=tracked_=match;acceptedAt_=at;misses_=0;}
  return gear_;
 }
};

struct Value { double number=0; bool valid=false; };
inline Value snapshotValue(const Ms42::AnalogSnapshot& snapshot, unsigned gear, DisplayConfig::FieldId field) {
 using F=DisplayConfig::FieldId;
 double v=0;
 switch(field){
  case F::rpm:v=snapshot.rpm;break;
  case F::speed_kph:v=snapshot.speedKph;break;
  case F::gear:return {double(gear),gear!=0};
  case F::oil_candidate_c:v=snapshot.oilCandidateC;break;
  case F::coolant_c:v=snapshot.coolantC;break;
  case F::intake_c:v=snapshot.intakeC;break;
  case F::battery_v:v=snapshot.batteryV;break;
  case F::maf_g_s:v=snapshot.mafKgH/3.6;break;
  case F::stft_b1_pct:v=snapshot.stftPercent[0];break;
  case F::stft_b2_pct:v=snapshot.stftPercent[1];break;
  case F::radiator_candidate_c:v=snapshot.radiatorCandidateC;break;
  case F::pedal_pct:v=snapshot.pedalPercent;break;
  case F::throttle_pct:v=snapshot.throttlePercent;break;
  case F::ignition_deg:v=snapshot.ignitionDeg;break;
  case F::injection_ms:v=snapshot.injectionMs;break;
  case F::load_mg_stroke:v=snapshot.loadMgStroke;break;
  case F::idle_actuator_pct:v=snapshot.idleActuatorPercent;break;
  case F::idle_duty_pct:v=snapshot.idleDutyPercent;break;
  case F::heater_pre_b1_pct:v=snapshot.heaterPercent[0];break;
  case F::heater_pre_b2_pct:v=snapshot.heaterPercent[1];break;
  case F::heater_post_b1_pct:v=snapshot.heaterPercent[2];break;
  case F::heater_post_b2_pct:v=snapshot.heaterPercent[3];break;
  case F::fan_raw:v=snapshot.fanRaw;break;
  default:return {}; // LTFT: not in the decoded analog block.
 }
 return {v,std::isfinite(v)};
}
struct Cell { const DisplayConfig::Field* field=nullptr; Value value; };
struct PageView {
 const DisplayConfig::Page* page=nullptr;
 std::size_t index=0,count=0;
 std::array<Cell,8> cells{};
 unsigned gear=0;
 bool fresh=false;
};
// A physical renderer consumes PageView without changing acquisition.
struct Renderer { virtual ~Renderer()=default; virtual void present(const PageView&)=0; };

class Model {
 std::size_t page_=0;
 Ms42::AnalogSnapshot snapshot_{};
 GearEstimator estimator_;
 unsigned gear_=0;
 bool fresh_=false;
 uint32_t epoch_=0;
public:
 void next(){page_=(page_+1)%std::size(DisplayConfig::pages);}
 std::size_t index()const{return page_;}
 unsigned gear()const{return fresh_?gear_:0;}
 void update(const Ms42::AnalogSnapshot& snapshot,bool fresh,uint32_t sampleId,uint32_t at,uint32_t epoch) {
  if(epoch!=epoch_ || !fresh){estimator_.reset();gear_=0;}
  epoch_=epoch;fresh_=fresh;snapshot_=snapshot;
  if(fresh)gear_=estimator_.update(snapshot.rpm,snapshot.speedKph,sampleId,at);
 }
 Value value(DisplayConfig::FieldId field)const {
  return fresh_?snapshotValue(snapshot_,gear_,field):Value{};
 }
 PageView view()const {
  PageView view;view.page=&DisplayConfig::pages[page_];view.index=page_;view.count=std::size(DisplayConfig::pages);
  view.gear=gear();view.fresh=fresh_;
  for(std::size_t i=0;i<view.page->count;++i){unsigned f=view.page->fields[i];view.cells[i]={&DisplayConfig::fields[f],value(static_cast<DisplayConfig::FieldId>(f))};}
  return view;
 }
};

// Bit order a,b,c,d,e,f,g. Generic digits also support offline bench simulation.
inline uint8_t digitSegments(char symbol) {
 static constexpr uint8_t masks[]={0x3f,0x06,0x5b,0x4f,0x66,0x6d,0x7d,0x07,0x7f,0x6f};
 if(symbol>='0' && symbol<='9')return masks[symbol-'0'];
 return symbol=='-'?0x40:0;
}
// Production gear indication: unknown is '-', never N/R/0 or gears 6..9.
inline char gearSymbol(unsigned gear) { return gear>=1 && gear<=5?char('0'+gear):'-'; }
inline uint8_t gearSegments(unsigned gear) {
 return digitSegments(gearSymbol(gear));
}
inline bool digitSegmentLevel(char symbol,unsigned segment,bool commonAnode) {
 const bool on=segment<7 && (digitSegments(symbol)&(1u<<segment));
 return commonAnode?!on:on;
}
inline bool segmentLevel(unsigned gear,unsigned segment,bool commonAnode) {
 return digitSegmentLevel(gearSymbol(gear),segment,commonAnode);
}
} // namespace DisplayUi
