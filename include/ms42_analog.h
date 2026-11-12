#pragma once
#include <cstddef>
#include <cstdint>
namespace Ms42 {
// Reference: ChrisHolmgaard/ALDLdroid, BMW MS42 - standard.adx (Murray - BTS).
// Only for the response to 12 05 0B 03 1F. No ECU/version identification implied.
struct AnalogSnapshot {
 uint16_t rpm=0;
 uint8_t coolantRaw=0;
 float coolantC=0;
 uint8_t speedKph=0,fanRaw=0;
 float intakeC=0,oilCandidateC=0,radiatorCandidateC=0,batteryV=0;
 float pedalPercent=0,throttlePercent=0,mafKgH=0,ignitionDeg=0,injectionMs=0,loadMgStroke=0;
 float stftPercent[2]{},heaterPercent[4]{},idleActuatorPercent=0,idleDutyPercent=0;
};
enum class AnalogResult { Ok, Size, Address, Length, Status, Checksum };
inline AnalogResult decodeAnalog(const uint8_t* frame,size_t n,AnalogSnapshot& out) {
 out={}; // Failed decoding must not leave a previous reading available.
 if(!frame || n!=38)return AnalogResult::Size;
 if(frame[0]!=0x12)return AnalogResult::Address;
 if(frame[1]!=n)return AnalogResult::Length;
 if(frame[2]!=0xa0)return AnalogResult::Status;
 uint8_t sum=0;for(size_t i=0;i<n;++i)sum^=frame[i];
 if(sum)return AnalogResult::Checksum;
 // 3 header bytes, 34 data bytes, 1 checksum byte. Echo is already removed.
 // ADX window starts after 5 echo bytes + 3 response header bytes.
 // RPM offset 0, 16 bit MSB first; coolant offset 8, unsigned byte.
 out.rpm=uint16_t((uint16_t(frame[3])<<8)|frame[4]);
 out.coolantRaw=frame[11];
 out.coolantC=0.75f*out.coolantRaw-48.0f;
 const uint8_t* d=frame+3;
 const auto readBigEndian16=[d](size_t offset){return uint16_t((uint16_t(d[offset])<<8)|d[offset+1]);};
 out.speedKph=d[2];out.pedalPercent=d[3]*100.0f/256;out.throttlePercent=d[4]*100.0f/256;
 out.mafKgH=0.25f*readBigEndian16(5);out.intakeC=0.75f*d[7]-48;
 out.oilCandidateC=0.796078431f*d[9]-48;out.radiatorCandidateC=0.75f*d[10]-48;
 out.ignitionDeg=-0.375f*d[11]+72;out.injectionMs=0.004f*readBigEndian16(12);
 out.idleActuatorPercent=0.0015258789f*readBigEndian16(14);out.idleDutyPercent=0.0015258789f*readBigEndian16(16);
 out.batteryV=0.10196078f*d[20];
 out.stftPercent[0]=0.0015258789f*readBigEndian16(21)-50;out.stftPercent[1]=0.0015258789f*readBigEndian16(23)-50;
 for(size_t i=0;i<4;++i)out.heaterPercent[i]=d[25+i]*100.0f/256;
 out.loadMgStroke=0.021194781f*readBigEndian16(29);out.fanRaw=d[33];
 return AnalogResult::Ok;
}
inline const char* analogResultName(AnalogResult r) {
 switch(r){case AnalogResult::Ok:return "ok";case AnalogResult::Size:return "unexpected_size";
 case AnalogResult::Address:return "wrong_address";case AnalogResult::Length:return "wrong_length";
 case AnalogResult::Status:return "not_positive";default:return "bad_checksum";}
}
}
