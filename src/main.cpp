#include <Arduino.h>
#include <driver/twai.h>
#include <driver/uart.h>
#include <driver/gpio.h>
#include <CarCore.h>
#include <KLine.h>
#include "config.h"
#include "vehicle_profile.h"
#include "display_gpio.h"
#if CAR_ENABLE_USB_MS42
#include "ms42_monitor_app.h"
#include "ms42_oled.h"
Ms42Oled oled;
static_assert(!cfg::enableK && !cfg::enableCan && !cfg::enableIbus, "MS42 USB monitor requires GPIO vehicle buses disabled");
#endif

using namespace car;
Store dataStore;
Navigation navigation;
DisplayGpio::Button button(cfg::button);
IbusParser ibusParser;
bool canRunning=false,ibusRunning=false,configOk=false;
uint32_t canFrames=0,ibusFrames=0,logDropped=0,uartErrors=0;
QueueHandle_t ibusEvents=nullptr;

void startupReport(){
  char line[240];
  snprintf(line,sizeof(line),
    "BOOT build=%s %s sdk=%s flash=%lu psram=%s total=%lu free=%lu\n",
    __DATE__,__TIME__,ESP.getSdkVersion(),(unsigned long)ESP.getFlashChipSize(),
    psramFound()?"present":"absent",(unsigned long)ESP.getPsramSize(),
    (unsigned long)ESP.getFreePsram());
  // Startup diagnostics are emitted once on UART0; unlike continuous logging,
  // do not drop the following configuration line while the FIFO is draining.
  Serial.print(line);
  snprintf(line,sizeof(line),
    "CONFIG valid=%s CAN=%s KLINE=%s IBUS=%s button=%d\n",
    configOk?"yes":"no",cfg::enableCan?"enabled":"disabled",
    cfg::enableK?"enabled":"disabled",cfg::enableIbus?"enabled":"disabled",
    cfg::button);
  Serial.print(line);
#if CAR_ENABLE_USB_MS42
  Serial.printf("DISPLAY_CONFIG id=%s button=%d oled=%u scl=%d sda=%d digit=%u\n",
    DisplayConfig::id,cfg::button,unsigned(DisplayConfig::oledEnabled),
    DisplayConfig::oledScl,DisplayConfig::oledSda,unsigned(DisplayConfig::digitEnabled));
#endif
}

class EspKWire final:public KWire {
  HardwareSerial serial{1};bool started=false;
public:
  void gpioMode()override{
    if(started){serial.end();started=false;}
    digitalWrite(cfg::kTx,HIGH);pinMode(cfg::kTx,OUTPUT);pinMode(cfg::kRx,INPUT);
  }
  void level(bool high)override{digitalWrite(cfg::kTx,high?HIGH:LOW);}
  bool rxHigh()override{return digitalRead(cfg::kRx)==HIGH;}
  void uartMode(uint32_t baud)override{serial.begin(baud,SERIAL_8N1,cfg::kRx,cfg::kTx);started=true;}
  int read()override{return serial.available()?serial.read():-1;}
  void write(uint8_t b)override{serial.write(b);}
  void clear()override{while(serial.available())serial.read();}
} kWire;
KSettings kSettings(){
  KSettings c;c.baud=cfg::kBaud;c.idleMs=cfg::kIdleMs;c.retryMs=cfg::kRetryMs;
  c.responseMs=cfg::kResponseMs;c.interByteMs=cfg::kInterByteMs;c.gapMs=cfg::kGapMs;
  c.pollMs=cfg::pollMs;c.address=cfg::slowAddress;c.tester=cfg::tester;
  c.h1=cfg::responseHeader1;c.h2=cfg::responseHeader2;c.source=cfg::ecuSource;c.echo=cfg::kEcho;return c;
}
KLine diagnostic(kWire,dataStore,kSettings());

// Non-blocking console sink: drop a complete line if UART0 cannot accept it.
void emit(const char* line){
  const size_t n=strlen(line);
  if(Serial && Serial.availableForWrite()>=int(n))Serial.write(reinterpret_cast<const uint8_t*>(line),n);
  else ++logDropped;
}
class ConsoleRenderer final:public Renderer {
public:
  void render(const Page& page,const Store& store,uint32_t now)override{
    char line[160];snprintf(line,sizeof(line),"PAGE %u %s\n",unsigned(navigation.index()+1),page.title);emit(line);
    for(Metric m:page.metrics){
      const auto& v=store.values[static_cast<size_t>(m)];
      if(store.fresh(m,now,cfg::staleMs))snprintf(line,sizeof(line),"%s=%.3f %s age=%lu source=%u\n",name(m),double(v.value),unit(m),(unsigned long)age(now,v.at),unsigned(v.source));
      else snprintf(line,sizeof(line),"%s=-- (%s)\n",name(m),v.valid?"scaduto":"non disponibile");
      emit(line);
    }
  }
} renderer;

void capture(const Frame& f,uint32_t now){
  if(!cfg::rawLog)return;
  char line[240];int pos=snprintf(line,sizeof(line),"RAW %lu %s %lX %c %u",(unsigned long)now,
    f.bus==Frame::Bus::Can?"CAN":"IBUS",(unsigned long)f.id,f.extended?'E':'S',f.len);
  for(unsigned i=0;i<f.len && pos<int(sizeof(line))-4;++i)pos+=snprintf(line+pos,sizeof(line)-pos," %02X",f.data[i]);
  snprintf(line+pos,sizeof(line)-pos,"\n");emit(line);
}
void handleFrame(const Frame& f,uint32_t now){
  capture(f,now);
  for(const auto& signal:profile::canSignals)signal.apply(f,dataStore,now);
  // Ambiguous cruise matches fail closed. A wheel rule cannot set cruise state.
  bool off=profile::cruiseOff.matches(f),on=profile::cruiseOn.matches(f);
  if(off || on)navigation.cruise(off && !on,now);
  bool up=profile::wheelUp.matches(f),down=profile::wheelDown.matches(f);
  if(profile::wheelRelease.matches(f))navigation.wheel(0,now,cfg::cruiseFreshMs,cfg::wheelReleaseMs);
  else if(up!=down)navigation.wheel(up?1:-1,now,cfg::cruiseFreshMs,cfg::wheelReleaseMs);
}
bool validateConfig(){
  struct Pin {int n;bool output;bool displayJtagPin=false;};
  Pin pins[15];size_t count=0;
  if(cfg::enableCan){pins[count++]={cfg::canRx,false};pins[count++]={cfg::canTx,true};}
  if(cfg::enableK){pins[count++]={cfg::kRx,false};pins[count++]={cfg::kTx,true};}
  if(cfg::enableIbus)pins[count++]={cfg::ibusRx,false};
  if(cfg::button>=0)pins[count++]={cfg::button,false};
#if CAR_ENABLE_USB_MS42
  if(DisplayConfig::oledEnabled){
    // GPIO3 is available for this board's SCL with STRAP_JTAG_SEL=0.
    pins[count++]={DisplayConfig::oledScl,true,DisplayConfig::oledScl==3};
    pins[count++]={DisplayConfig::oledSda,true};
  }
  if(DisplayConfig::digitEnabled)for(unsigned i=0;i<7;++i){
    int pin=DisplayConfig::segmentPins[i];
    pins[count++]={pin,true,i==4 && pin==3}; // Explicit segment-e GPIO3/JTAG exception.
  }
#endif
  for(size_t i=0;i<count;++i){
    int n=pins[i].n;
    if(n<0 || !GPIO_IS_VALID_GPIO(n) || (pins[i].output && !GPIO_IS_VALID_OUTPUT_GPIO(n)))return false;
    // USB, boot strapping, typical module flash/PSRAM. Board schematic is authoritative.
    if(n==19 || n==20 || n==0 || (n==3 && !pins[i].displayJtagPin) || n==43 || n==44 || n==45 || n==46 || n==48 || (n>=26 && n<=37))return false;
    for(size_t j=0;j<i;++j)if(pins[j].n==n)return false;
  }
  return cfg::pollMs>=55 && cfg::kInterByteMs>=5 && cfg::kInterByteMs<=20;
}
bool startCan(){
  twai_general_config_t g=TWAI_GENERAL_CONFIG_DEFAULT(gpio_num_t(cfg::canTx),gpio_num_t(cfg::canRx),TWAI_MODE_LISTEN_ONLY);
  g.tx_queue_len=0;g.rx_queue_len=64;
  twai_timing_config_t t;
  switch(cfg::canBitrate){
    case 1000000:t=TWAI_TIMING_CONFIG_1MBITS();break;
    case 500000:t=TWAI_TIMING_CONFIG_500KBITS();break;
    case 250000:t=TWAI_TIMING_CONFIG_250KBITS();break;
    case 125000:t=TWAI_TIMING_CONFIG_125KBITS();break;
    case 100000:t=TWAI_TIMING_CONFIG_100KBITS();break;
    default:return false;
  }
  twai_filter_config_t filter=TWAI_FILTER_CONFIG_ACCEPT_ALL();
  if(twai_driver_install(&g,&t,&filter)!=ESP_OK)return false;
  if(twai_start()!=ESP_OK){twai_driver_uninstall();return false;}return true;
}
bool startIbus(){
  uart_config_t c{};c.baud_rate=cfg::ibusBaud;c.data_bits=UART_DATA_8_BITS;
  c.parity=UART_PARITY_EVEN;c.stop_bits=UART_STOP_BITS_1;c.flow_ctrl=UART_HW_FLOWCTRL_DISABLE;
  c.source_clk=UART_SCLK_APB;
  if(uart_param_config(UART_NUM_2,&c)!=ESP_OK)return false;
  // No TX GPIO is ever assigned to the cabin bus.
  if(uart_set_pin(UART_NUM_2,UART_PIN_NO_CHANGE,cfg::ibusRx,UART_PIN_NO_CHANGE,UART_PIN_NO_CHANGE)!=ESP_OK)return false;
  return uart_driver_install(UART_NUM_2,512,0,20,&ibusEvents,0)==ESP_OK;
}
void setup(){
  Serial.begin(115200);
  configOk=validateConfig();
  startupReport();
  if(!configOk)return;
  button.begin();
  if(cfg::enableCan)canRunning=startCan();
  if(cfg::enableIbus)ibusRunning=startIbus();
  if(cfg::enableK)diagnostic.begin(millis());
#if CAR_ENABLE_USB_MS42
  if constexpr(DisplayConfig::oledEnabled) Ms42App::setPageRenderer(&oled,cfg::button<0);
  Ms42App::begin();
#endif
}
void loop(){
  uint32_t now=millis();
  static uint32_t lastRender=0;static size_t lastPage=999;
  if(!configOk){if(age(now,lastRender)>1000){emit("ERROR configurazione GPIO/timing non valida; interfacce ferme\n");lastRender=now;}delay(1);return;}
#if CAR_ENABLE_USB_MS42
  Ms42App::poll(dataStore);
  now=millis();
  if constexpr(DisplayConfig::oledEnabled) {
    oled.poll(now);
#ifdef CAR_ENABLE_MS42_WIFI
    if (Ms42Wifi::takeOledTestRequest()) oled.startTest(now);
    Ms42Wifi::updateOled(oled.status(),oled.address(),oled.wireError());
#endif
  }
#endif
  if(cfg::enableK)diagnostic.tick(now);
  if(canRunning){
    twai_message_t msg;
    for(unsigned i=0;i<32 && twai_receive(&msg,0)==ESP_OK;++i){
      if(msg.rtr || msg.data_length_code>8)continue;
      Frame f;f.id=msg.identifier;f.extended=msg.extd;f.len=msg.data_length_code;
      memcpy(f.data.data(),msg.data,f.len);++canFrames;handleFrame(f,now);
    }
  }
  if(ibusRunning){
    uart_event_t event;bool corrupt=false;
    for(unsigned i=0;i<20 && xQueueReceive(ibusEvents,&event,0)==pdTRUE;++i){
      if(event.type==UART_FIFO_OVF || event.type==UART_BUFFER_FULL || event.type==UART_PARITY_ERR || event.type==UART_FRAME_ERR){corrupt=true;++uartErrors;}
    }
    if(corrupt){uart_flush_input(UART_NUM_2);ibusParser.reset();}
    uint8_t bytes[64];int n=uart_read_bytes(UART_NUM_2,bytes,sizeof(bytes),0);
    for(int i=0;i<n;++i){Frame f;if(ibusParser.feed(bytes[i],now,f)){++ibusFrames;handleFrame(f,now);}}
  }
  if(button.pressed(now)){
#if CAR_ENABLE_USB_MS42
    Ms42App::nextPage();
#else
    navigation.move(1);
#endif
  }
  // Legacy console keeps single-character page controls. Monitor uses whole lines.
#if !CAR_ENABLE_USB_MS42
  for(unsigned i=0;i<8 && Serial.available();++i){int c=Serial.read();if(c=='n')navigation.move(1);}
#endif
  if(age(now,lastRender)>=cfg::renderMs || lastPage!=navigation.index()){
#if CAR_ENABLE_USB_MS42
    Ms42App::render(dataStore,now);
#else
    renderer.render(pages[navigation.index()],dataStore,now);
    char line[240];
    snprintf(line,sizeof(line),"STATUS CAN=%s/%lu IBUS=%s/%lu K=%s replies=%lu err=%lu timeout=%lu kw=%lu drop=%lu\n",
      canRunning?"on":(cfg::enableCan?"failed":"disabled"),(unsigned long)canFrames,
      ibusRunning?"on":(cfg::enableIbus?"failed":"disabled"),(unsigned long)ibusFrames,
      diagnostic.stateName(),(unsigned long)diagnostic.responses,(unsigned long)diagnostic.errors,
      (unsigned long)diagnostic.timeouts,(unsigned long)diagnostic.unsupportedKeywords,(unsigned long)logDropped);emit(line);
    snprintf(line,sizeof(line),"DETAIL ecu=%d keywords=%02X/%02X nrc=%02X ibus_checksum_or_gap=%lu uart_errors=%lu\n",
      diagnostic.selectedEcu(),diagnostic.keyword1(),diagnostic.keyword2(),diagnostic.lastNegative,
      (unsigned long)ibusParser.errors,(unsigned long)uartErrors);emit(line);
#endif
    lastRender=now;lastPage=navigation.index();
  }
  delay(1);
}
