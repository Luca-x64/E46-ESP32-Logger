#include "ftdi_protocol.h"
#include <cstdio>
#include <vector>
#include <cstdlib>
#define CHECK(x) do {if(!(x)){std::fprintf(stderr,"FAIL line %d: %s\n",__LINE__,#x);return 1;}++checks;}while(0)
int main(){
 int checks=0; Ftdi::Stats s; std::vector<uint8_t> payload;
 auto sink=[&](uint8_t b){payload.push_back(b);};
 CHECK(Ftdi::setup[2].request==3 && Ftdi::setup[2].value==0x4138);
 CHECK(Ftdi::setup[1].value==8 && Ftdi::setup[4].value==0x0300);
 uint8_t packets[130]{};packets[0]=0x10;packets[1]=0x60;packets[64]=0x20;packets[65]=0x62;packets[128]=0x30;packets[129]=0x60;
 for(int i=2;i<64;++i) packets[i]=uint8_t(i);
 CHECK(Ftdi::decode(packets,sizeof(packets),64,s,sink));
 CHECK(s.packets==3 && s.bytes==124 && payload.size()==124);
 CHECK(payload[0]==2 && payload[61]==63 && payload[62]==0);
 CHECK(s.modem==0x30 && s.line==0x60 && s.lineErrors==1);
 CHECK(!Ftdi::decode(packets,1,64,s,sink) && s.malformed==1);
 CHECK(Ftdi::decode(nullptr,0,64,s,sink));
 CHECK(!Ftdi::decode(nullptr,2,64,s,sink));
 CHECK(!Ftdi::decode(packets,2,1,s,sink));
 const uint8_t config[]={9,2,32,0,1,1,0,0x80,50,9,4,0,0,2,0xff,0xff,0xff,0,7,5,0x81,2,64,0,0,7,5,2,2,64,0,0};
 Ftdi::Endpoints ep;
 CHECK(Ftdi::endpoints(config,sizeof(config),ep));
 CHECK(ep.in==0x81 && ep.out==2 && ep.interface==0 && ep.mps==64);
 CHECK(!Ftdi::endpoints(config,sizeof(config)-1,ep));
 auto bad=std::vector<uint8_t>(config,config+sizeof(config)); bad[9]=0;
 CHECK(!Ftdi::endpoints(bad.data(),bad.size(),ep));
 bad.assign(config,config+sizeof(config));bad[29]=32;
 CHECK(!Ftdi::endpoints(bad.data(),bad.size(),ep));
 bad.assign(config,config+sizeof(config));bad[27]=0x81;
 CHECK(!Ftdi::endpoints(bad.data(),bad.size(),ep));
 std::printf("PASS %d FTDI checks\n",checks);
}
