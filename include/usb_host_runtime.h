#pragma once
#include <Arduino.h>
#include <usb/usb_host.h>
#include <freertos/task.h>
#include <atomic>
#ifndef USB_PROBE_ENUMERATION_ONLY
#define USB_PROBE_ENUMERATION_ONLY 0
#endif
#if USB_PROBE_ENUMERATION_ONLY != 0 && USB_PROBE_ENUMERATION_ONLY != 1
#error "USB_PROBE_ENUMERATION_ONLY must be 0 or 1"
#endif
#if !USB_PROBE_ENUMERATION_ONLY
#include "ftdi_host.h"
#endif
// One instance per firmware; event-loop ownership matches the standalone probe.
namespace UsbHostRuntime {
#if !USB_PROBE_ENUMERATION_ONLY
FtdiHost ftdi;
#endif
usb_host_client_handle_t client = nullptr;
usb_device_handle_t device = nullptr;
uint8_t pendingAddress = 0;
uint32_t connectionEpoch = 0;
bool serialEven = false;
bool deviceGone = false;
bool ready = false;
uint32_t connectedCount = 0;
uint32_t disconnectedCount = 0;
uint32_t lastStatus = 0;
uint16_t vendorId = 0, productId = 0;
std::atomic<int> daemonError{ESP_OK};

void reportError(const char* operation, esp_err_t err) {
  Serial.printf("USB_ERROR operation=%s code=%d name=%s\n",
                operation, int(err), esp_err_to_name(err));
}

// Owns library event processing only. The Arduino loop owns client/device state.
void daemonTask(void*) {
  for (;;) {
    uint32_t flags = 0;
    const esp_err_t err = usb_host_lib_handle_events(pdMS_TO_TICKS(100), &flags);
    if (err != ESP_OK && err != ESP_ERR_TIMEOUT) {
      daemonError.store(int(err));
      vTaskDelay(pdMS_TO_TICKS(20));
    }
    // The probe keeps its one client registered for its entire lifetime.
    // On physical removal, device_close() below releases that device.
  }
}

// Called from usb_host_client_handle_events(): defer API calls and logging.
void clientEvent(const usb_host_client_event_msg_t* event, void*) {
  if (event->event == USB_HOST_CLIENT_EVENT_NEW_DEV) {
    pendingAddress = event->new_dev.address;
  } else if (event->event == USB_HOST_CLIENT_EVENT_DEV_GONE &&
             event->dev_gone.dev_hdl == device) {
    if (!deviceGone) ++connectionEpoch;
    deviceGone = true;
  }
}

void showStatus() {
  usb_host_lib_info_t info{};
  const esp_err_t err = usb_host_lib_info(&info);
  if (err != ESP_OK) {
    reportError("lib_info", err);
    return;
  }
  Serial.printf("USB_STATUS host=ready devices=%d opened=%s vid=%04X pid=%04X connects=%lu disconnects=%lu\n",
                info.num_devices, device ? "yes" : "no", unsigned(vendorId),
                unsigned(productId), (unsigned long)connectedCount,
                (unsigned long)disconnectedCount);
}

void openPendingDevice() {
  const uint8_t address = pendingAddress;
  pendingAddress = 0;
  if (device) {
    Serial.println("USB_NOTICE extra_device_ignored; probe supports one direct device");
    return;
  }
  esp_err_t err = usb_host_device_open(client, address, &device);
  if (err != ESP_OK) {
    device = nullptr;
    reportError("device_open", err);
    return;
  }
  ++connectedCount;
  ++connectionEpoch;
  const usb_device_desc_t* descriptor = nullptr;
  err = usb_host_get_device_descriptor(device, &descriptor);
  if (err != ESP_OK) {
    reportError("device_descriptor", err);
    return; // Keep open so DEV_GONE can be handled and close it on removal.
  }
  vendorId = descriptor->idVendor;
  productId = descriptor->idProduct;
  Serial.printf("USB_CONNECTED address=%u vid=%04X pid=%04X class=%02X\n",
                unsigned(address), unsigned(vendorId), unsigned(productId),
                unsigned(descriptor->bDeviceClass));

  usb_device_info_t info{};
  err = usb_host_device_info(device, &info);
  if (err == ESP_OK) {
    Serial.printf("USB_INFO speed=%s configuration=%u ep0_packet=%u\n",
                  info.speed == USB_SPEED_FULL ? "full-12Mbps" : "low-1.5Mbps",
                  unsigned(info.bConfigurationValue), unsigned(info.bMaxPacketSize0));
  } else {
    reportError("device_info", err);
  }
  // These helpers print cached descriptors; no class/vendor requests are sent.
  usb_print_device_descriptor(descriptor);
  const usb_config_desc_t* configuration = nullptr;
  err = usb_host_get_active_config_descriptor(device, &configuration);
  if (err == ESP_OK) {
    usb_print_config_descriptor(configuration, nullptr);
  } else {
    reportError("config_descriptor", err);
  }
#if !USB_PROBE_ENUMERATION_ONLY
  if (vendorId == 0x0403 && productId == 0x6001 && descriptor->bcdDevice == 0x0600 && configuration) {
    ftdi.begin(client, device, configuration, serialEven);
  } else {
    Serial.println("USB_NOTE unsupported_device; enumeration_only (FT232R requires bcdDevice=0600)");
  }
#endif

}

void begin(bool evenParity=false) {
  serialEven=evenParity;
  usb_host_config_t hostConfig{};
  hostConfig.skip_phy_setup = false; // Let IDF configure the internal USB PHY.
  hostConfig.intr_flags = ESP_INTR_FLAG_LEVEL1;
  esp_err_t err = usb_host_install(&hostConfig);
  if (err != ESP_OK) {
    reportError("host_install", err);
    return;
  }
  usb_host_client_config_t clientConfig{};
  clientConfig.is_synchronous = false;
  clientConfig.max_num_event_msg = 5;
  clientConfig.async.client_event_callback = clientEvent;
  clientConfig.async.callback_arg = nullptr;
  err = usb_host_client_register(&clientConfig, &client);
  if (err != ESP_OK) {
    reportError("client_register", err);
    return;
  }
  if (xTaskCreate(daemonTask, "usb_events", 4096, nullptr, 2, nullptr) != pdPASS) {
    Serial.println("USB_ERROR operation=create_daemon insufficient_memory; reset required");
    return;
  }
  ready = true;
  Serial.println("USB_HOST_READY waiting_for_device; VBUS electrical supply is not measured");
}

void poll() {
  if (!ready) {
    if (millis() - lastStatus >= 5000) {
      Serial.println("USB_STATUS host=failed; see startup errors and reset");
      lastStatus = millis();
    }
    delay(20);
    return;
  }
  const esp_err_t daemonErr = esp_err_t(daemonError.exchange(ESP_OK));
  if (daemonErr != ESP_OK) { reportError("library_events", daemonErr); ready=false; return; }
  const esp_err_t err = usb_host_client_handle_events(client, pdMS_TO_TICKS(10));
  if (err != ESP_OK && err != ESP_ERR_TIMEOUT) { reportError("client_events", err); ready=false; return; }

  if (deviceGone) {
#if !USB_PROBE_ENUMERATION_ONLY
    if (!ftdi.disconnect()) { delay(1); return; }
#endif
    const esp_err_t closeErr = usb_host_device_close(client, device);
    if (closeErr != ESP_OK) {
      reportError("device_close", closeErr);
      ready = false; // Preserve the handle; do not silently leak/reopen it.
      return;
    }
    device = nullptr;
    deviceGone = false;
    vendorId = productId = 0;
    ++disconnectedCount;
    Serial.println("USB_DISCONNECTED");
  }
  if (pendingAddress) openPendingDevice();
#if !USB_PROBE_ENUMERATION_ONLY
  ftdi.poll();
#endif
}

bool healthy() { return ready && !deviceGone; }
} // namespace UsbHostRuntime
