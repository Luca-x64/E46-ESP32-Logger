#pragma once
#include "CarCore.h"
namespace car {
// Single owner, cooperative tick; no sleeps. UART adapter never owns application data.
struct KWire {
  virtual ~KWire()=default;
  virtual void gpioMode()=0;
  virtual void level(bool high)=0;
  virtual bool rxHigh()=0;
  virtual void uartMode(uint32_t baud)=0;
  virtual int read()=0;
  virtual void write(uint8_t b)=0;
  virtual void clear()=0;
};
struct KSettings {
  uint32_t baud=10400,idleMs=3000,retryMs=10000,responseMs=400,interByteMs=5,gapMs=25,pollMs=150;
  uint8_t address=0x33,tester=0xF1,h1=0x48,h2=0x6B;
  int source=-1; // -1 selects the first valid PID 00 response per session.
  bool echo=true; // Transceiver RX observes our own TX.
};
class KLine {
public:
  enum class State { Disabled,Idle,Slow,Sync,Key1,Key2,KeyWait,AckEcho,Address,Ready,Send,Echo,Reply,Backoff };
  uint32_t errors=0,timeouts=0,responses=0,unsupportedKeywords=0;
  Support support{};
  uint8_t lastNegative=0;
private:
  KWire& wire;Store& store;KSettings c;State state_=State::Disabled;
  uint32_t since=0,lastByte=0,requestAt=0;uint8_t bit=0,key1=0,key2=0,pid=0;
  std::array<uint8_t,6> tx{};size_t txPos=0;
  std::array<uint8_t,32> rx{};size_t used=0;
  int ecu=-1;uint8_t discovery=0;size_t cursor=0;uint8_t failures=0;
  static constexpr uint8_t pids[]={0x0C,0x05,0x0D,0x0F,0x14,0x15,0x16,0x17,0x06,0x07,0x08,0x09,
    0x10,0x04,0x24,0x25,0x26,0x27,0x42,0x46,0x5C};
  void enter(State s,uint32_t now){state_=s;since=now;}
  void fail(uint32_t now){++errors;wire.gpioMode();wire.level(true);enter(State::Backoff,now);}
  void startRequest(uint8_t wanted,uint32_t now){
    pid=wanted;tx={0x68,0x6A,c.tester,0x01,pid,0};tx[5]=sum(tx.data(),5);
    txPos=0;used=0;wire.clear();enter(State::Send,now);
  }
  void complete(uint32_t now,bool ok){
    if(ok)failures=0;else ++failures;
    if(failures>=3 || (!ok && discovery<3)){fail(now);return;}
    enter(State::Ready,now);
  }
  void next(uint32_t now){
    if(discovery<3){
      uint8_t base=discovery*32;
      if(discovery && !support.has(base)){discovery=3;}
      else {startRequest(base,now);return;}
    }
    for(size_t i=0;i<std::size(pids);++i){
      uint8_t wanted=pids[cursor++%std::size(pids)];
      if(support.has(wanted)){startRequest(wanted,now);return;}
    }
    startRequest(0,now); // harmless read keeps session alive if no selected PID exists
  }
  void accept(uint32_t now){
    if(pid%32==0 && pid<=64){support.set(pid,rx.data()+5,used-6);if(discovery<3)++discovery;}
    else decodePid(pid,rx.data()+5,used-6,store,now);
    if(ecu<0)ecu=rx[2];++responses;complete(now,true);
  }
public:
  KLine(KWire& w,Store& s,KSettings settings):wire(w),store(s),c(settings){}
  State state()const{return state_;}
  const char* stateName()const{
    static const char* names[]={"disabled","idle","slow-init","sync","key1","key2",
      "key-wait","ack-echo","address","ready","send","echo","reply","backoff"};
    return names[static_cast<size_t>(state_)];
  }
  uint8_t keyword1()const{return key1;}
  uint8_t keyword2()const{return key2;}
  int selectedEcu()const{return ecu;}
  void begin(uint32_t now){wire.gpioMode();wire.level(true);enter(State::Idle,now);}
  void tick(uint32_t now){
    int b;
    switch(state_){
      case State::Disabled:return;
      case State::Backoff:if(age(now,since)>=c.retryMs)enter(State::Idle,now);return;
      case State::Idle:
        if(!wire.rxHigh()){since=now;return;}
        if(age(now,since)<c.idleMs)return;
        support={};ecu=c.source;discovery=0;cursor=0;failures=0;
        bit=0;wire.level(false);enter(State::Slow,now);return;
      case State::Slow:
        if(age(now,since)<200)return;
        // A delayed scheduler must abandon a malformed slow-init, not stretch bits.
        if(age(now,since)>220){fail(now);return;}
        ++bit;since=now;
        if(bit<=8)wire.level((c.address>>(bit-1))&1);
        else if(bit==9)wire.level(true);
        else {wire.uartMode(c.baud);enter(State::Sync,now);}
        return;
      case State::Sync:
        b=wire.read();if(b==0x55){enter(State::Key1,now);return;}
        if(b>=0 || age(now,since)>350){++timeouts;fail(now);}return;
      case State::Key1:
        b=wire.read();if(b>=0){key1=uint8_t(b);enter(State::Key2,now);return;}
        if(age(now,since)>100){++timeouts;fail(now);}return;
      case State::Key2:
        b=wire.read();if(b>=0){key2=uint8_t(b);
          // ISO9141 OBD keywords. Do not send ISO9141 frames after a KWP handshake.
          if(key1!=key2 || (key1!=0x08 && key1!=0x94)){++unsupportedKeywords;fail(now);return;}
          enter(State::KeyWait,now);return;}
        if(age(now,since)>100){++timeouts;fail(now);}return;
      case State::KeyWait:
        if(age(now,since)>=25){
          if(age(now,since)>50){fail(now);return;}
          wire.write(uint8_t(~key2));enter(c.echo?State::AckEcho:State::Address,now);
        }return;
      case State::AckEcho:
        b=wire.read();if(b>=0){if(b!=uint8_t(~key2)){fail(now);return;}enter(State::Address,now);return;}
        if(age(now,since)>50){++timeouts;fail(now);}return;
      case State::Address:
        b=wire.read();if(b>=0){if(b!=uint8_t(~c.address)){fail(now);return;}enter(State::Ready,now);return;}
        if(age(now,since)>100){++timeouts;fail(now);}return;
      case State::Ready:if(age(now,since)>=c.pollMs)next(now);return;
      case State::Send:
        if(txPos && age(now,since)<c.interByteMs)return;
        if(txPos && age(now,since)>20){fail(now);return;}
        wire.write(tx[txPos]);lastByte=now;
        if(c.echo)enter(State::Echo,now);
        else if(++txPos==tx.size()){requestAt=now;enter(State::Reply,now);}
        else since=now;
        return;
      case State::Echo:
        b=wire.read();if(b>=0){
          if(b!=tx[txPos]){fail(now);return;}
          if(++txPos==tx.size()){requestAt=now;enter(State::Reply,now);}
          else {state_=State::Send;since=lastByte;}
          return;
        }
        if(age(now,since)>20){++timeouts;fail(now);}return;
      case State::Reply:
        // Bound work per tick so CAN and buttons keep being serviced.
        for(unsigned budget=0;budget<32 && (b=wire.read())>=0;++budget){
          if(used && age(now,lastByte)>c.gapMs)used=0;
          lastByte=now;
          if(used==rx.size())used=0;
          rx[used++]=uint8_t(b);
          // Shift one byte at a time to recover from noise/unrelated ECU responses.
          while(used && (rx[0]!=c.h1 || (used>=2 && rx[1]!=c.h2))){
            for(size_t i=1;i<used;++i)rx[i-1]=rx[i];--used;
          }
          if(used==7 && rx[3]==0x7F && rx[4]==0x01 && sum(rx.data(),6)==rx[6] &&
             (ecu<0 || rx[2]==ecu)) { lastNegative=rx[5];used=0;complete(now,false);return; }
          if(used==size_t(pidBytes(pid))+6){
            if(isoReply(rx.data(),used,pid,c.h1,c.h2,ecu)){accept(now);return;}
            ++errors;used=0;
          }
        }
        if(age(now,requestAt)>c.responseMs){++timeouts;complete(now,false);}return;
    }
  }
};
}
