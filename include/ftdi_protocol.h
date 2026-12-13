#pragma once
#include <cstddef>
#include <cstdint>
namespace Ftdi {
struct Request { uint8_t request; uint16_t value; uint16_t index; };
// FT232R divisor encoding on the single-port device: 312.5 or 24 at 3 MHz.
constexpr Request baud9600{3,0x4138,0}, baud125000{3,24,0};
// FT232R single port, 9600 baud (3 MHz / 312.5), 8E1, no flow control.
// Keep DTR/RTS deasserted, event/error character insertion disabled.
constexpr Request setup[] = {{0,0,0},{4,0x0208,0},baud9600,{2,0,0},
 {1,0x0300,0},{6,0,0},{7,0,0},{9,16,0},{0,1,0},{0,2,0}};
struct Stats { uint32_t bytes=0, malformed=0, lineErrors=0; };
// Each USB packet, including status-only packets, has its own two-byte prefix.
// Caller supplies endpoint max packet size, not transfer-buffer size.
template<class Sink> bool decode(const uint8_t* data, size_t length, size_t mps, Stats& s, Sink sink) {
 if (mps < 2 || (length && !data)) return false;
 for(size_t offset=0; offset<length;) {
  size_t n=length-offset; if(n>mps) n=mps;
  if(n<2) { ++s.malformed; return false; }
  if(data[offset+1] & 0x1e) ++s.lineErrors;
  for(size_t i=2;i<n;++i) { sink(data[offset+i]); ++s.bytes; }
  offset+=n;
 }
 return true;
}
struct Endpoints { uint8_t interface=0, in=0, out=0; uint16_t mps=0; };
inline bool endpoints(const uint8_t* p,size_t n,Endpoints& e) {
 e={}; bool selected=false; unsigned count=0;
 for(size_t i=0;i<n;) {
  if(n-i<2 || p[i]<2 || p[i]>n-i) return false;
  const uint8_t len=p[i],type=p[i+1];
  if(type==4) {
   if(len<9) return false;
   if(selected) break;
   if(p[i+3]==0 && p[i+5]==0xff && p[i+4]==2) {selected=true;e.interface=p[i+2];}
  } else if(type==5 && selected) {
   if(len<7 || (p[i+3]&3)!=2) return false;
   const uint16_t m=p[i+4] | (uint16_t(p[i+5])<<8);
   if(m!=64 || !(p[i+2]&15)) return false;
   if(p[i+2]&0x80) {if(e.in) return false;e.in=p[i+2];e.mps=m;}
   else {if(e.out) return false;e.out=p[i+2];}
   ++count;
  }
  i+=len;
 }
 return selected && count==2 && e.in && e.out;
}
}
