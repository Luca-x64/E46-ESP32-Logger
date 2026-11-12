#include <cstdint>
// Arduino.h defines word(...) as makeWord(...). Keep that environment in this test.
inline uint16_t makeWord(uint16_t value){return value;}
inline uint16_t makeWord(uint8_t high,uint8_t low){return uint16_t((uint16_t(high)<<8)|low);}
#define word(...) makeWord(__VA_ARGS__)
#include "ms42_analog.h"
#include <cstdio>
#include <cstdlib>
#include <vector>
#include <cmath>
int checks=0;
#define CHECK(x) do {if(!(x)){std::fprintf(stderr,"FAIL %d: %s\n",__LINE__,#x);std::exit(1);}++checks;}while(0)
void checksum(std::vector<uint8_t>& f){f.back()=0;for(size_t i=0;i<f.size()-1;++i)f.back()^=f[i];}
int main(){
 using namespace Ms42;
 const std::vector<uint8_t> captured={0x12,0x26,0xa0,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x5b,0x5c,0x54,0x5b,0xb0,0x00,0x00,0x15,0xc4,0x8f,0xed,0xa0,0x78,0x71,0x80,0x00,0x80,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x08,0x08,0x00,0x36};
 AnalogSnapshot out;
 CHECK(decodeAnalog(captured.data(),captured.size(),out)==AnalogResult::Ok);
 CHECK(out.rpm==0 && out.coolantRaw==92 && out.coolantC==21.0f);
 // Non-zero synthetic RPM is essential: the real zero sample cannot prove endianness.
 auto f=captured;f[3]=0x12;f[4]=0x34;f[11]=0;checksum(f);
 CHECK(decodeAnalog(f.data(),f.size(),out)==AnalogResult::Ok && out.rpm==4660 && out.coolantC==-48);
 f[3]=0xff;f[4]=0xff;f[11]=255;checksum(f);
 CHECK(decodeAnalog(f.data(),f.size(),out)==AnalogResult::Ok && out.rpm==65535 && out.coolantC==143.25f);
 // No invented clipping based on ADX chart display ranges; preserve raw value.
 f[11]=65;checksum(f);CHECK(decodeAnalog(f.data(),f.size(),out)==AnalogResult::Ok && out.coolantC==0.75f);
 f=captured;f[10]=200;f[12]=201;f[36]=202;checksum(f);
 CHECK(decodeAnalog(f.data(),f.size(),out)==AnalogResult::Ok && out.coolantC==21 && out.rpm==0);
 for(size_t n=0;n<captured.size();++n)CHECK(decodeAnalog(captured.data(),n,out)==AnalogResult::Size);
 CHECK(decodeAnalog(nullptr,38,out)==AnalogResult::Size);
 f=captured;f.push_back(0);CHECK(decodeAnalog(f.data(),f.size(),out)==AnalogResult::Size);
 f=captured;f[0]=0x13;checksum(f);CHECK(decodeAnalog(f.data(),f.size(),out)==AnalogResult::Address);
 f=captured;f[1]=37;checksum(f);CHECK(decodeAnalog(f.data(),f.size(),out)==AnalogResult::Length);
 f=captured;f[2]=0xa1;checksum(f);CHECK(decodeAnalog(f.data(),f.size(),out)==AnalogResult::Status);
 f=captured;f.back()^=1;out.rpm=123;out.coolantC=99;
 CHECK(decodeAnalog(f.data(),f.size(),out)==AnalogResult::Checksum);
 CHECK(out.rpm==0 && out.coolantC==0 && out.coolantRaw==0);
 // Even a valid XOR must not make echo+reply or a different layout acceptable.
 f={0x12,5,0x0b,3,0x1f};f.insert(f.end(),captured.begin(),captured.end());
 CHECK(decodeAnalog(f.data(),f.size(),out)==AnalogResult::Size);
 f.assign(38,0);f[0]=0x12;f[1]=38;f[2]=0xa0;
 auto* d=f.data()+3;d[2]=42;d[3]=128;d[4]=64;d[5]=0x01;d[6]=0x00;
 d[7]=80;d[9]=100;d[10]=100;d[11]=128;d[12]=0x01;d[13]=0x00;
 d[14]=0x80;d[16]=0x40;d[20]=120;d[21]=0x80;d[23]=0x40;
 d[25]=128;d[26]=64;d[27]=32;d[28]=16;d[29]=0x01;d[30]=0x00;d[33]=77;checksum(f);
 CHECK(decodeAnalog(f.data(),f.size(),out)==AnalogResult::Ok);
 CHECK(out.speedKph==42 && out.pedalPercent==50 && out.throttlePercent==25 && out.mafKgH==64);
 CHECK(out.intakeC==12 && std::fabs(out.oilCandidateC-31.6078431f)<0.001f && out.radiatorCandidateC==27);
 CHECK(out.ignitionDeg==24 && std::fabs(out.injectionMs-1.024f)<0.0001f);
 CHECK(std::fabs(out.batteryV-12.2352936f)<0.0001f);
 CHECK(std::fabs(out.stftPercent[0])<0.0001f && std::fabs(out.stftPercent[1]+25)<0.0001f);
 CHECK(out.heaterPercent[0]==50 && out.heaterPercent[1]==25 && out.heaterPercent[2]==12.5f && out.heaterPercent[3]==6.25f);
 CHECK(std::fabs(out.loadMgStroke-5.425864f)<0.0001f && out.fanRaw==77);
 CHECK(std::fabs(out.idleActuatorPercent-50)<0.0001f && std::fabs(out.idleDutyPercent-25)<0.0001f);
 std::printf("PASS %d MS42 analog checks\n",checks);
}
