#pragma once
#include <cstdint>
#include <cstddef>
#include <cstdlib>
#include <cstdio>
#include <vector>
#include <algorithm>
#include <initializer_list>
using esp_err_t=int;
constexpr int ESP_OK=0;
using usb_host_client_handle_t=void*;
using usb_device_handle_t=void*;
enum {USB_TRANSFER_STATUS_COMPLETED,USB_TRANSFER_STATUS_ERROR,USB_TRANSFER_STATUS_CANCELED,USB_TRANSFER_STATUS_NO_DEVICE};
#pragma pack(push,1)
struct usb_config_desc_t {uint8_t bLength,bDescriptorType;uint16_t wTotalLength;};
#pragma pack(pop)
struct usb_transfer_t {
 uint8_t* data_buffer=nullptr; void* device_handle=nullptr; uint8_t bEndpointAddress=0;
 void (*callback)(usb_transfer_t*)=nullptr;void* context=nullptr;
 int num_bytes=0,actual_num_bytes=0,status=0;
};
struct SilentSerial {template<class... T> void printf(const char*,T...){} void println(const char*){}};
inline SilentSerial Serial;
namespace Mock {
inline uint32_t clock=0;
inline std::vector<usb_transfer_t*> allocated,pending;
inline int releases=0,submitError=0,allocFailAfter=-1;
inline bool claimed=false;
inline void require(bool ok) {if(!ok){std::fputs("USB mock ownership invariant failed\n",stderr);std::abort();}}
inline bool inFlight(usb_transfer_t* t) {return std::find(pending.begin(),pending.end(),t)!=pending.end();}
inline usb_transfer_t* endpoint(uint8_t ep) {for(auto* t:pending)if(t->bEndpointAddress==ep)return t;return nullptr;}
inline void complete(usb_transfer_t* t,int status,int bytes) {
 require(t && inFlight(t));pending.erase(std::find(pending.begin(),pending.end(),t));
 t->status=status;t->actual_num_bytes=bytes;t->callback(t);
}
inline void removed() {while(!pending.empty())complete(pending.front(),USB_TRANSFER_STATUS_NO_DEVICE,0);}
}
inline uint32_t millis(){return Mock::clock;}
inline esp_err_t usb_host_transfer_alloc(size_t n,int,usb_transfer_t** out) {
 if(Mock::allocFailAfter==0)return -1;
 if(Mock::allocFailAfter>0)--Mock::allocFailAfter;
 auto* t=new usb_transfer_t;t->data_buffer=new uint8_t[n];*out=t;Mock::allocated.push_back(t);return ESP_OK;
}
inline esp_err_t usb_host_transfer_free(usb_transfer_t* t) {
 Mock::require(!Mock::inFlight(t));auto it=std::find(Mock::allocated.begin(),Mock::allocated.end(),t);
 Mock::require(it!=Mock::allocated.end());Mock::allocated.erase(it);delete[] t->data_buffer;delete t;return ESP_OK;
}
inline esp_err_t usb_host_interface_claim(void*,void*,uint8_t,uint8_t) {Mock::require(!Mock::claimed);Mock::claimed=true;return ESP_OK;}
inline esp_err_t usb_host_interface_release(void*,void*,uint8_t) {Mock::require(Mock::claimed && Mock::pending.empty());Mock::claimed=false;++Mock::releases;return ESP_OK;}
inline esp_err_t usb_host_transfer_submit(usb_transfer_t* t) {
 Mock::require(!Mock::inFlight(t));if(Mock::submitError)return Mock::submitError;
 Mock::pending.push_back(t);return ESP_OK;
}
inline esp_err_t usb_host_transfer_submit_control(void*,usb_transfer_t* t) {return usb_host_transfer_submit(t);}
inline esp_err_t usb_host_endpoint_halt(void*,uint8_t){return ESP_OK;}
// Deliberately do not deliver callbacks synchronously: test must pump removals.
inline esp_err_t usb_host_endpoint_flush(void*,uint8_t){return ESP_OK;}
