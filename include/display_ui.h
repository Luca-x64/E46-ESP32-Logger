#pragma once
#include "display_config_generated.h"
#include "ms42_analog.h"
#include <array>
#include <cmath>
#include <cstdint>
#include <iterator>

namespace DisplayUi {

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
  case F::fan_request_pct: {
   constexpr unsigned maxStage=15;
   return {snapshot.fanRaw*100.0/maxStage,snapshot.fanRaw<=maxStage};
  }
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
class Model {
 std::size_t page_=0;
 GearEstimator estimator_;
 unsigned gear_=0;
 bool fresh_=false;
 uint32_t epoch_=0;
public:
 void next(){page_=(page_+1)%std::size(DisplayConfig::pages);}
 unsigned gear()const{return fresh_?gear_:0;}
 void update(const Ms42::AnalogSnapshot& snapshot,bool fresh,uint32_t sampleId,uint32_t at,uint32_t epoch) {
  if(epoch!=epoch_ || !fresh){estimator_.reset();gear_=0;}
  epoch_=epoch;fresh_=fresh;
  if(fresh)gear_=estimator_.update(snapshot.rpm,snapshot.speedKph,sampleId,at);
 }
 PageView view(const Ms42::AnalogSnapshot& snapshot)const {
  PageView view;view.page=&DisplayConfig::pages[page_];view.index=page_;view.count=std::size(DisplayConfig::pages);
  view.gear=gear();view.fresh=fresh_;
  for(std::size_t i=0;i<view.page->count;++i){
   unsigned f=view.page->fields[i];
   view.cells[i]={&DisplayConfig::fields[f],fresh_?snapshotValue(snapshot,gear_,static_cast<DisplayConfig::FieldId>(f)):Value{}};
  }
  return view;
 }
};

} // namespace DisplayUi
