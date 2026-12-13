#pragma once
#include <usb/usb_host.h>
#include "ftdi_protocol.h"
#include <cstring>
#include <initializer_list>
// Single owner: all methods and callbacks run in the USB client/Arduino loop.
// No dependency on CarCore, KLine or vehicle configuration.
class FtdiHost {
 struct Slot { usb_transfer_t* t=nullptr; bool busy=false,done=false; } control,rx,tx;
 usb_host_client_handle_t client=nullptr;
 usb_device_handle_t device=nullptr;
 Ftdi::Endpoints ep{};
 bool claimed=false,failed=false,closing=false,active=false;
 size_t step=0;
 uint32_t controlStarted=0;
 uint32_t baud_=9600, nextBaud_=0;
 uint8_t queue[512]{}; size_t head=0,tail=0,used=0;
 static void completed(usb_transfer_t* t) {
  auto* s=static_cast<Slot*>(t->context); s->busy=false; s->done=true;
 }
 bool allocate(Slot& s,size_t n,uint8_t endpoint) {
  if(usb_host_transfer_alloc(n,0,&s.t)!=ESP_OK) return false;
  s.t->device_handle=device;s.t->bEndpointAddress=endpoint;
  s.t->callback=completed;s.t->context=&s;return true;
 }
 void fault(const char* where,int code) {
  Serial.printf("FTDI_ERROR operation=%s code=%d\n",where,code);
  failed=true; active=false;
 }
 bool submit(Slot& s,bool ctrl=false) {
  s.done=false;
  esp_err_t err=ctrl?usb_host_transfer_submit_control(client,s.t):usb_host_transfer_submit(s.t);
  if(err!=ESP_OK) {fault("submit",err);return false;} s.busy=true;return true;
 }
 bool submitControl(Ftdi::Request r) {
  uint8_t* p=control.t->data_buffer;
  p[0]=0x40;p[1]=r.request;p[2]=r.value&255;p[3]=r.value>>8;p[4]=r.index&255;p[5]=r.index>>8;p[6]=p[7]=0;
  control.t->num_bytes=8;controlStarted=millis();return submit(control,true);
 }
 public:
 FtdiHost() = default;
 FtdiHost(const FtdiHost&) = delete;
 FtdiHost& operator=(const FtdiHost&) = delete;
 Ftdi::Stats stats{}; uint32_t dropped=0,txBytes=0;
 bool begin(usb_host_client_handle_t c,usb_device_handle_t d,const usb_config_desc_t* cfg) {
  // Do not replace handles while transfer callbacks still reference this object.
  if(device || !c || !d || !cfg) return false;
  client=c;device=d;step=0;failed=closing=active=false;stats={};dropped=txBytes=0;head=tail=used=0;
  baud_=9600;nextBaud_=0;
  if(!Ftdi::endpoints(reinterpret_cast<const uint8_t*>(cfg),cfg->wTotalLength,ep)) {fault("descriptors",-1);return false;}
  esp_err_t err=usb_host_interface_claim(c,d,ep.interface,0);
  if(err!=ESP_OK) {fault("claim",err);return false;} claimed=true;
  if(!allocate(control,8,0)||!allocate(rx,64,ep.in)||!allocate(tx,64,ep.out)) {fault("allocate",-1);return false;}
  Serial.printf("FTDI_CONFIGURING interface=%u in=%02X out=%02X baud=9600 format=8E1\n",ep.interface,ep.in,ep.out);
  return true;
 }
 bool faulted() const {return failed;}
 bool ready() const {return active && !failed && !closing;}
 uint32_t baud() const {return baud_;}
 bool baudChanging() const {return nextBaud_!=0;}
 bool setBaud(uint32_t rate) {
  if(!ready()||control.busy||control.done||tx.busy||tx.done) return false;
  if(rate!=9600 && rate!=125000) return false;
  if(rate==baud_) return true;
  nextBaud_=rate;
  return submitControl(rate==125000?Ftdi::baud125000:Ftdi::baud9600);
 }
 void poll() {
  if(!device || closing || failed) return;
  if(control.busy) {
   // IDF 4.4 has no transfer timeout support. Retain owned transfer until callback/removal.
   if(uint32_t(millis()-controlStarted)>3000) fault("control_watchdog",-1);
   return;
  }
  if(control.done) {
   control.done=false;
   if(control.t->status!=USB_TRANSFER_STATUS_COMPLETED) {fault("control",control.t->status);return;}
   if(baudChanging()) {
    baud_=nextBaud_;nextBaud_=0;
    head=tail=used=0;
    if(rx.done) {
     rx.done=false;
     if(rx.t->status!=USB_TRANSFER_STATUS_COMPLETED) {fault("bulk_in",rx.t->status);return;}
    }
    Serial.printf("FTDI_BAUD baud=%lu format=8E1\n",(unsigned long)baud_);
   } else ++step;
  }
  if(step < sizeof(Ftdi::setup)/sizeof(Ftdi::setup[0])) {
   submitControl(Ftdi::setup[step]);return;
  }
  if(!active) {active=true;Serial.printf("FTDI_READY baud=9600 format=8E1 flow=none dtr=off rts=off tx=api_only\n");}
  if(tx.done) {tx.done=false;if(tx.t->status!=USB_TRANSFER_STATUS_COMPLETED || tx.t->actual_num_bytes!=tx.t->num_bytes) {fault("bulk_out",tx.t->status);return;}txBytes+=tx.t->actual_num_bytes;}
  if(rx.done) {
   rx.done=false;
   if(rx.t->status!=USB_TRANSFER_STATUS_COMPLETED) {fault("bulk_in",rx.t->status);return;}
   if(!Ftdi::decode(rx.t->data_buffer,rx.t->actual_num_bytes,ep.mps,stats,[this](uint8_t b){
    if(used==sizeof(queue)) {++dropped;return;} queue[head]=b;head=(head+1)%sizeof(queue);++used;
   })) {fault("status_packet",-1);return;}
  }
  if(!rx.busy) {rx.t->num_bytes=ep.mps;submit(rx);}
 }
 int read() {if(!used)return -1;int b=queue[tail];tail=(tail+1)%sizeof(queue);--used;return b;}
 // The DS2 monitor submits one request at a time through this API.
 // Copy before asynchronous submit.
 // Returns accepted bytes, not delivery acknowledgement; txBytes counts completion.
 size_t write(const uint8_t* data,size_t n) {
  if(!ready()||baudChanging()||!data||!n||tx.busy||tx.done)return 0;
  if(n>64)n=64;
  memcpy(tx.t->data_buffer,data,n);tx.t->num_bytes=static_cast<int>(n);
  return submit(tx)?n:0;
 }
 // Keep pumping client events until this returns true, including after a fault.
 bool disconnect() {
  if(!device)return true;
  if(!closing) {
   closing=true;active=false;
   if(claimed) for(uint8_t endpoint : {ep.in,ep.out}) {
    auto err=usb_host_endpoint_halt(device,endpoint);
    if(err!=ESP_OK) Serial.printf("FTDI_CLEANUP halt=%d\n",err);
    err=usb_host_endpoint_flush(device,endpoint);
    if(err!=ESP_OK) Serial.printf("FTDI_CLEANUP flush=%d\n",err);
   }
  }
  if(control.busy||rx.busy||tx.busy)return false;
  if(claimed) {auto err=usb_host_interface_release(client,device,ep.interface);if(err!=ESP_OK)return false;claimed=false;}
  for(Slot* s : {&control,&rx,&tx}) {if(s->t) {if(usb_host_transfer_free(s->t)!=ESP_OK)return false;s->t=nullptr;}s->done=false;}
  device=nullptr;used=0;return true;
 }
};
