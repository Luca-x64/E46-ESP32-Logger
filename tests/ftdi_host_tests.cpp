#include "ftdi_host.h"
#include "ms42_probe.h"
#include <array>
#include <type_traits>
static_assert(!std::is_copy_constructible<FtdiHost>::value, "Transfer contexts require a stable owner");
static_assert(!std::is_move_constructible<FtdiHost>::value, "Transfer contexts require a stable owner");
static int checks=0;
#define CHECK(x) do {if(!(x)){std::fprintf(stderr,"FAIL line %d: %s\n",__LINE__,#x);std::exit(1);}++checks;}while(0)
const uint8_t descriptor[]={9,2,32,0,1,1,0,0x80,50,9,4,0,0,2,0xff,0xff,0xff,0,7,5,0x81,2,64,0,0,7,5,2,2,64,0,0};
auto* cfg=reinterpret_cast<const usb_config_desc_t*>(descriptor);
void start(FtdiHost& host,bool even=false) {
 CHECK(host.begin(reinterpret_cast<void*>(1),reinterpret_cast<void*>(2),cfg,even));
 host.poll();
 for(int i=0;i<10;++i) {
  CHECK(!host.ready());auto* t=Mock::endpoint(0);CHECK(t && t->num_bytes==8);
  CHECK(t->data_buffer[0]==0x40 && t->data_buffer[6]==0 && t->data_buffer[7]==0);
  if(i==1)CHECK(t->data_buffer[2]==8 && t->data_buffer[3]==(even?2:0));
  Mock::complete(t,USB_TRANSFER_STATUS_COMPLETED,8);host.poll();
 }
 CHECK(host.ready() && Mock::endpoint(0x81));
}
void stop(FtdiHost& host) {
 CHECK(!host.disconnect());CHECK(!host.ready());Mock::removed();CHECK(host.disconnect());
 CHECK(Mock::allocated.empty() && !Mock::claimed);
}
void receive(FtdiHost& host,int count,uint8_t first=0) {
 auto* t=Mock::endpoint(0x81);CHECK(t);t->data_buffer[0]=0x41;t->data_buffer[1]=0x60;
 for(int i=0;i<count;++i)t->data_buffer[i+2]=uint8_t(first+i);
 Mock::complete(t,USB_TRANSFER_STATUS_COMPLETED,count+2);host.poll();
}
int main(){
 FtdiHost host;std::array<uint8_t,128> data{};for(size_t i=0;i<data.size();++i)data[i]=uint8_t(i);
 CHECK(host.write(data.data(),data.size())==0);
 CHECK(!host.begin(nullptr,nullptr,nullptr));
 start(host);
 CHECK(!host.begin(reinterpret_cast<void*>(1),reinterpret_cast<void*>(2),cfg));
 // Payloads are copied without FTDI status prefix, one max packet at a time.
 CHECK(host.write(data.data(),data.size())==64);auto* out=Mock::endpoint(2);CHECK(out && out->num_bytes==64);
 for(int i=0;i<64;++i)CHECK(out->data_buffer[i]==i);
 data[0]=0xff;CHECK(out->data_buffer[0]==0);
 CHECK(host.write(data.data(),1)==0);Mock::complete(out,USB_TRANSFER_STATUS_COMPLETED,64);
 CHECK(host.txBytes==0 && host.write(data.data(),1)==0);host.poll();CHECK(host.txBytes==64);
 CHECK(host.write(data.data()+64,64)==64);Mock::complete(Mock::endpoint(2),USB_TRANSFER_STATUS_COMPLETED,64);host.poll();CHECK(host.txBytes==128);
 receive(host,62);receive(host,4,0xfc);
 for(int i=0;i<62;++i)CHECK(host.read()==i);
 for(int i=0;i<4;++i)CHECK(host.read()==0xfc+i);
 CHECK(host.read()==-1 && host.stats.bytes==66 && host.stats.packets==2);
 receive(host,0);CHECK(host.read()==-1 && host.stats.packets==3);
 // Queue overflow is counted, never overwrites unread bytes; wrap remains usable.
 for(int i=0;i<9;++i)receive(host,62);
 CHECK(host.dropped==46);for(int i=0;i<512;++i)CHECK(host.read()==i%62);
 CHECK(host.read()==-1);receive(host,3,200);CHECK(host.read()==200 && host.read()==201 && host.read()==202);
 // Removal with both IN and OUT pending cannot free transfer buffers early.
 CHECK(host.write(data.data(),8)==8);stop(host);
 start(host);CHECK(host.txBytes==0 && host.stats.bytes==0 && host.read()==-1);
 // A short OUT completion is an error, not success or an automatic replay.
 CHECK(host.write(data.data(),8)==8);Mock::complete(Mock::endpoint(2),USB_TRANSFER_STATUS_COMPLETED,3);host.poll();
 CHECK(!host.ready() && host.txBytes==0 && !Mock::endpoint(2));stop(host);
 // Submission failure also disables writes without retaining an in-flight OUT.
 start(host);Mock::submitError=-1;CHECK(host.write(data.data(),1)==0 && !host.ready());Mock::submitError=0;stop(host);
 // A timed-out configuration retains its buffer until a real completion.
 CHECK(host.begin(reinterpret_cast<void*>(1),reinterpret_cast<void*>(2),cfg));host.poll();
 Mock::clock+=3001;host.poll();CHECK(!host.ready() && Mock::endpoint(0));stop(host);
 // Partial allocation failure releases the successfully allocated resources.
 Mock::allocFailAfter=1;CHECK(!host.begin(reinterpret_cast<void*>(1),reinterpret_cast<void*>(2),cfg));
 CHECK(host.disconnect());CHECK(Mock::allocated.empty() && !Mock::claimed);Mock::allocFailAfter=-1;
 start(host);auto* in=Mock::endpoint(0x81);Mock::complete(in,USB_TRANSFER_STATUS_ERROR,0);host.poll();
 CHECK(!host.ready() && !Mock::endpoint(0x81));CHECK(host.disconnect());CHECK(Mock::allocated.empty());
 // Adapter: no automatic write, one exact command, no retry or queue on reconnect.
 start(host,true);Ms42Probe diagnostic;diagnostic.poll(host,4000);
 CHECK(!Mock::endpoint(2));
 auto command=[&](const char* text,uint32_t now){for(;*text;++text)diagnostic.console(*text,host,now);};
 command("READ_MS42\n",4100);CHECK(!Mock::endpoint(2)); // quiet period
 command("READ_MS42x\n",4400);CHECK(!Mock::endpoint(2));
 // Sharing the console parser must not enable monitor commands in the probe.
 for(const char* text:{"START_MS42\n","LIVE_MS42\n","STOP_MS42\n","STATUS_MS42\n","n\np\n","\r\n",
                       "xxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxREAD_MS42\n"}) {
  command(text,4400);CHECK(!Mock::endpoint(2));
 }
 command("READ_MS42\n",4400);auto* request=Mock::endpoint(2);
 CHECK(request && request->num_bytes==5 && !std::memcmp(request->data_buffer,Ms42::request,5));
 Mock::complete(request,USB_TRANSFER_STATUS_COMPLETED,5);host.poll();diagnostic.poll(host,4401);
 command("READ_MS42\n",4800);CHECK(!Mock::endpoint(2));
 diagnostic.poll(host,6500);command("READ_MS42\n",6900);CHECK(!Mock::endpoint(2));
 command("READ_MS",6900); // A partial command must not survive a new connection.
 diagnostic.disconnected();stop(host);start(host,true);diagnostic.poll(host,7000);CHECK(!Mock::endpoint(2));
 command("42\n",7400);CHECK(!Mock::endpoint(2));
 command("READ_MS42\n",7400);CHECK(Mock::endpoint(2));diagnostic.disconnected();stop(host);
 start(host,true);diagnostic.poll(host,8000);
 for(unsigned i=0;i<10;++i) {
  const uint32_t now=8400+1100*i;
  diagnostic.poll(host,now);CHECK(!Mock::endpoint(2)); // never automatic
  command("READ_MS42\n",now);CHECK(Mock::endpoint(2));
  Mock::complete(Mock::endpoint(2),USB_TRANSFER_STATUS_COMPLETED,5);host.poll();
  auto* reply=Mock::endpoint(0x81);reply->data_buffer[0]=0x41;reply->data_buffer[1]=0x60;
  std::memset(reply->data_buffer+2,0,38);reply->data_buffer[2]=0x12;reply->data_buffer[3]=38;reply->data_buffer[4]=0xa0;reply->data_buffer[39]=0x94;
  Mock::complete(reply,USB_TRANSFER_STATUS_COMPLETED,40);host.poll();diagnostic.poll(host,now+10);diagnostic.poll(host,now+110);
  command("READ_MS42\n",now+500);CHECK(!Mock::endpoint(2)); // 1 Hz cap
 }
 command("READ_MS42\n",22000);CHECK(!Mock::endpoint(2)); // hard cap
 diagnostic.disconnected();stop(host);
 std::printf("PASS %d FTDI host checks (mock USB, not hardware)\n",checks);
}
