// Standalone modes retain independent diagnostics and never use CarCore.
#include "usb_host_runtime.h"
#ifndef USB_PROBE_MS42_DS2
#define USB_PROBE_MS42_DS2 0
#endif
#if USB_PROBE_MS42_DS2 != 0 && USB_PROBE_MS42_DS2 != 1
#error "USB_PROBE_MS42_DS2 must be 0 or 1"
#endif
#if USB_PROBE_MS42_DS2 && USB_PROBE_ENUMERATION_ONLY
#error "MS42 diagnostics cannot be enabled in enumeration-only mode"
#endif
#if USB_PROBE_MS42_DS2
#include "ms42_probe.h"
Ms42Probe diagnostic;
uint32_t diagnosticEpoch=0;
#endif
void showMode() {
#if USB_PROBE_ENUMERATION_ONLY
 Serial.println("USB_MODE enumeration_only=1 ftdi_vendor_requests=disabled serial_bulk=disabled");
#elif USB_PROBE_MS42_DS2
 Serial.println("USB_MODE ms42_ds2=1 automatic_tx=disabled command=READ_MS42+newline");
#else
 Serial.println("USB_MODE enumeration_only=0 ftdi_transport=enabled serial_tx=api_only");
#endif
}
void setup() {
 Serial.begin(115200);
 Serial.printf("USB_PROBE build=%s %s sdk=%s flash=%lu psram=%s total=%lu\n",__DATE__,__TIME__,ESP.getSdkVersion(),(unsigned long)ESP.getFlashChipSize(),psramFound()?"present":"absent",(unsigned long)ESP.getPsramSize());
 showMode();
 UsbHostRuntime::begin(USB_PROBE_MS42_DS2!=0);
}
void loop() {
 using namespace UsbHostRuntime;
 poll();
#if USB_PROBE_MS42_DS2
 if(diagnosticEpoch!=connectionEpoch){diagnostic.disconnected();diagnosticEpoch=connectionEpoch;}
#endif
 if(!healthy()){delay(1);return;}
#if !USB_PROBE_ENUMERATION_ONLY
#if USB_PROBE_MS42_DS2
 diagnostic.poll(ftdi,millis());
#else
 for(unsigned i=0;i<512 && ftdi.read()>=0;++i){}
#endif
#endif
 bool requested=false;
 for(unsigned i=0;i<8 && Serial.available();++i){
  char c=char(Serial.read());if(c=='u')requested=true;
#if USB_PROBE_MS42_DS2
  diagnostic.console(c,ftdi,millis());
#endif
 }
 if(requested || millis()-lastStatus>=3000){
  showMode();showStatus();
#if !USB_PROBE_ENUMERATION_ONLY
  Serial.printf("FTDI_STATUS ready=%s packets=%lu rx=%lu tx=%lu errors=%lu malformed=%lu dropped=%lu modem=%02X line=%02X\n",ftdi.ready()?"yes":"no",(unsigned long)ftdi.stats.packets,(unsigned long)ftdi.stats.bytes,(unsigned long)ftdi.txBytes,(unsigned long)ftdi.stats.lineErrors,(unsigned long)ftdi.stats.malformed,(unsigned long)ftdi.dropped,ftdi.stats.modem,ftdi.stats.line);
#endif
  lastStatus=millis();
 }
 delay(1);
}
