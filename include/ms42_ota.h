#pragma once
#include <cstdint>
#include <esp_err.h>

class Preferences;
struct httpd_req;
namespace Ms42 { class Monitor; }

namespace Ms42Wifi::Ota {
void prepare(Preferences& prefs);
void reportKey();
uint32_t maxBytes();
void confirmBoot(bool wifiReady);
void processUpdate(const Ms42::Monitor& monitor, bool restartPending);
bool updating();
esp_err_t uploadFirmware(httpd_req* req);
}
