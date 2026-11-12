#pragma once
#include <array>
#include <cstddef>
#include <cstdint>
#include <cmath>
#include <iterator>

namespace car {
inline uint32_t age(uint32_t now,uint32_t then) { return now-then; }
enum class Metric : uint8_t { Rpm,Speed,Coolant,Intake,Oil,Ambient,Maf,Load,
  Voltage,Stft1,Ltft1,Stft2,Ltft2,O2_1,O2_2,O2_3,O2_4,
  Lambda1,Lambda2,Lambda3,Lambda4,Count };
enum class Source : uint8_t { Obd,Can,Sensor,Ms42 };
struct Sample { float value=0; uint32_t at=0; bool valid=false; Source source=Source::Obd; };
struct Store {
  std::array<Sample,static_cast<size_t>(Metric::Count)> values{};
  void put(Metric m,float value,uint32_t now,Source s=Source::Obd) {
    if (m<Metric::Count && std::isfinite(value)) values[static_cast<size_t>(m)]={value,now,true,s};
  }
  bool fresh(Metric m,uint32_t now,uint32_t ttl) const {
    const auto &v=values[static_cast<size_t>(m)]; return v.valid && age(now,v.at)<=ttl;
  }
};
inline const char* name(Metric m) {
  static const char* names[]={"RPM","Velocita","Liquido","Aria aspirata","Olio","Ambiente",
    "MAF","Carico","Tensione ECU","STFT B1","LTFT B1","STFT B2","LTFT B2",
    "O2 slot 1","O2 slot 2","O2 slot 3","O2 slot 4","Lambda slot 1","Lambda slot 2","Lambda slot 3","Lambda slot 4"};
  return names[static_cast<size_t>(m)];
}
inline const char* unit(Metric m) {
  if (m==Metric::Rpm) return "rpm";
  if (m==Metric::Speed) return "km/h";
  if (m>=Metric::Coolant && m<=Metric::Ambient) return "C";
  if (m==Metric::Maf) return "g/s";
  if (m==Metric::Voltage || (m>=Metric::O2_1 && m<=Metric::O2_4)) return "V";
  if (m>=Metric::Lambda1) return "ratio";
  return "%";
}
// Mode 01 only. Narrowband voltage is intentionally NOT called lambda ratio.
inline bool decodePid(uint8_t pid,const uint8_t* d,size_t n,Store& s,uint32_t now) {
  if (!n) return false;
  Metric m; float v;
  switch(pid) {
    case 0x04:m=Metric::Load;v=d[0]*100.0f/255;break;
    case 0x05:m=Metric::Coolant;v=float(d[0])-40;break;
    case 0x0F:m=Metric::Intake;v=float(d[0])-40;break;
    case 0x46:m=Metric::Ambient;v=float(d[0])-40;break;
    case 0x5C:m=Metric::Oil;v=float(d[0])-40;break;
    case 0x0C:if(n<2)return false;m=Metric::Rpm;v=(d[0]*256+d[1])/4.0f;break;
    case 0x0D:m=Metric::Speed;v=d[0];break;
    case 0x10:if(n<2)return false;m=Metric::Maf;v=(d[0]*256+d[1])/100.0f;break;
    case 0x42:if(n<2)return false;m=Metric::Voltage;v=(d[0]*256+d[1])/1000.0f;break;
    default:
      if(pid>=0x06 && pid<=0x09) { m=static_cast<Metric>(static_cast<int>(Metric::Stft1)+pid-6);v=(d[0]-128)*100.0f/128; }
      else if(pid>=0x14 && pid<=0x17) { if(n<2)return false;m=static_cast<Metric>(static_cast<int>(Metric::O2_1)+pid-0x14);v=d[0]/200.0f; }
      else if(pid>=0x24 && pid<=0x27) { if(n<4)return false;m=static_cast<Metric>(static_cast<int>(Metric::Lambda1)+pid-0x24);v=(d[0]*256+d[1])/32768.0f; }
      else return false;
  }
  s.put(m,v,now); return true;
}
inline uint8_t pidBytes(uint8_t pid) {
  if(pid==0 || pid==0x20 || pid==0x40 || (pid>=0x24 && pid<=0x27))return 4;
  if(pid==0x0C || pid==0x10 || pid==0x42 || (pid>=0x14 && pid<=0x17))return 2;
  return 1;
}
struct Support {
  std::array<uint32_t,3> bits{}; std::array<bool,3> known{};
  bool set(uint8_t base,const uint8_t* d,size_t n) {
    if(n<4 || base%32 || base>64)return false;
    size_t i=base/32; bits[i]=(uint32_t(d[0])<<24)|(uint32_t(d[1])<<16)|(uint32_t(d[2])<<8)|d[3];known[i]=true;return true;
  }
  bool has(uint8_t pid)const {
    if(!pid)return true;
    size_t i=(pid-1)/32;
    return i<bits.size() && known[i] && (bits[i]&(uint32_t(1)<<(31-(pid-1)%32)));
  }
};
inline uint8_t sum(const uint8_t* b,size_t n) { uint8_t s=0;while(n--)s+=*b++;return s; }
// ISO9141 fixed three-byte header; supports one selected ECU, no KWP inference.
inline bool isoReply(const uint8_t* b,size_t n,uint8_t pid,uint8_t h1,uint8_t h2,int source) {
  return n==size_t(pidBytes(pid))+6 && b[0]==h1 && b[1]==h2 &&
    (source<0 || b[2]==source) && b[3]==0x41 && b[4]==pid && sum(b,n-1)==b[n-1];
}
struct Frame {
  enum class Bus : uint8_t { Can,Ibus } bus=Bus::Can;
  uint32_t id=0; bool extended=false; uint8_t len=0; std::array<uint8_t,64> data{};
};
// I-bus frame is retained whole: source, length, destination, payload, XOR.
class IbusParser {
  Frame f{}; size_t used=0;uint32_t last=0;
public:
  uint32_t errors=0;
  void reset(){used=0;}
  bool feed(uint8_t b,uint32_t now,Frame& out) {
    if(used && age(now,last)>20){used=0;++errors;} last=now;
    f.data[used++]=b;
    if(used==2 && (b<3 || b>62)){used=0;++errors;return false;}
    if(used>=2 && used==size_t(f.data[1])+2) {
      uint8_t check=0;for(size_t i=0;i<used;++i)check^=f.data[i];
      if(check){used=0;++errors;return false;}
      f.bus=Frame::Bus::Ibus;f.id=(uint32_t(f.data[0])<<8)|f.data[2];f.len=uint8_t(used);f.extended=false;
      out=f;used=0;return true;
    }
    return false;
  }
};
struct Match {
  bool enabled=false;Frame::Bus bus=Frame::Bus::Can;uint32_t id=0;bool extended=false;
  uint8_t minLen=0,offset=0,mask=0,expected=0;
  bool matches(const Frame& f)const {
    return enabled && mask && f.bus==bus && f.id==id && f.extended==extended &&
      f.len>=minLen && offset<f.len && (f.data[offset]&mask)==expected;
  }
};
struct CanSignal {
  bool enabled=false;uint32_t id=0;bool extended=false;uint8_t offset=0,width=1;
  bool littleEndian=false,isSigned=false;float scale=1,offsetValue=0;Metric metric=Metric::Rpm;
  void apply(const Frame& f,Store& s,uint32_t now)const {
    if(!enabled || f.bus!=Frame::Bus::Can || f.id!=id || f.extended!=extended ||
       width<1 || width>4 || unsigned(offset)+width>f.len)return;
    uint32_t raw=0;
    for(unsigned i=0;i<width;++i)raw=(raw<<8)|f.data[offset+(littleEndian?width-1-i:i)];
    double value=raw;
    if(isSigned && (raw&(uint32_t(1)<<(width*8-1))))value-=double(uint64_t(1)<<(width*8));
    s.put(metric,float(value*scale+offsetValue),now,Source::Can);
  }
};
struct Page { const char* title; std::array<Metric,4> metrics; };
inline constexpr Page pages[]={
  {"Motore",{Metric::Rpm,Metric::Speed,Metric::Load,Metric::Maf}},
  {"Temperature",{Metric::Coolant,Metric::Intake,Metric::Oil,Metric::Ambient}},
  {"Sonde O2 tensione",{Metric::O2_1,Metric::O2_2,Metric::O2_3,Metric::O2_4}},
  {"Lambda wideband",{Metric::Lambda1,Metric::Lambda2,Metric::Lambda3,Metric::Lambda4}},
  {"Correttori",{Metric::Stft1,Metric::Ltft1,Metric::Stft2,Metric::Ltft2}},
  {"Impianto",{Metric::Voltage,Metric::Rpm,Metric::Coolant,Metric::Intake}}
};
class Navigation {
  size_t index_=0; bool cruiseKnown=false,cruiseOff=false;
  uint32_t cruiseAt=0,wheelAt=0;int held=0;
public:
  size_t index()const{return index_;}
  void move(int delta){index_=(index_+std::size(pages)+(delta<0?-1:1))%std::size(pages);}
  void cruise(bool off,uint32_t now){cruiseKnown=true;cruiseOff=off;cruiseAt=now;}
  bool allowed(uint32_t now,uint32_t ttl)const{return cruiseKnown && cruiseOff && age(now,cruiseAt)<=ttl;}
  void wheel(int direction,uint32_t now,uint32_t ttl,uint32_t releaseMs) {
    if(!direction){held=0;return;}
    if(age(now,wheelAt)>releaseMs)held=0;
    if(direction!=held && allowed(now,ttl))move(direction);
    held=direction;wheelAt=now;
  }
};
class Button {
  bool raw=false,stable=false;uint32_t changed=0;
public:
  bool update(bool pressed,uint32_t now,uint32_t debounce) {
    if(pressed!=raw){raw=pressed;changed=now;}
    if(raw!=stable && age(now,changed)>=debounce){stable=raw;return stable;}
    return false;
  }
};
// Future display implements this without depending on bus drivers or pin wiring.
struct Renderer {
  virtual ~Renderer()=default;
  virtual void render(const Page&,const Store&,uint32_t now)=0;
};
}
