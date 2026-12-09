#ifdef CAR_ENABLE_MS42_WIFI
#include <Arduino.h>
#include <Preferences.h>
#include <esp_http_server.h>
#include <esp_image_format.h>
#include <esp_ota_ops.h>
#include <esp_system.h>
#include <algorithm>
#include <array>
#include <atomic>
#include <cstring>
#include "ms42_ota.h"
#include "ms42_wifi.h"
#include "ms42_wifi_internal.h"
#include "ms42_wifi_recorder.h"

#ifdef CONFIG_APP_ROLLBACK_ENABLE
extern "C" bool verifyRollbackLater() { return true; }
#endif

namespace Ms42Wifi::Ota {
namespace {
using Detail::jsonReply;
using Detail::quote;
using Detail::randomHex;
using Detail::validSession;

char otaKey[33];
const esp_partition_t* otaTarget = nullptr;
constexpr char otaImageTag[] = "E46-MS42-WIFI-OTA-IMAGE-V1";
constexpr size_t otaChunkSize = 4096;
constexpr uint64_t otaUploadTimeoutMs = 90000;
enum class OtaStage { Idle, Requested, Rejected, Writing };
std::atomic<OtaStage> otaStage{OtaStage::Idle};

bool reserveOta() {
    otaStage.store(OtaStage::Requested);
    const auto deadline = bootMs() + 500;
    while (otaStage.load() == OtaStage::Requested && bootMs() < deadline) vTaskDelay(1);
    // Exchange also cancels a reservation if the monitor loop missed the deadline.
    auto stage = otaStage.load();
    if (stage == OtaStage::Writing) return true;
    if (otaStage.compare_exchange_strong(stage, OtaStage::Idle)) return false;
    return stage == OtaStage::Writing;
}

struct OtaWrite {
    esp_ota_handle_t handle = 0;
    bool started = false;

    ~OtaWrite() {
        if (started) esp_ota_abort(handle);
        otaStage.store(OtaStage::Idle);
    }
};

esp_err_t otaError(httpd_req_t* req, const char* error, const char* result) {
    httpd_resp_set_hdr(req, "Connection", "close");
    std::string json = R"({"error":)";
    quote(json, error);
    json += '}';
    jsonReply(req, json, result);
    return ESP_FAIL; // Close the socket without draining an unaccepted image.
}

} // namespace

void prepare(Preferences& prefs) {
    String updateKey = prefs.getString("ota-key");
    if (updateKey.length() != sizeof(otaKey) - 1) {
        char generated[sizeof(otaKey)];
        randomHex(generated, (sizeof(otaKey) - 1) / 2);
        if (prefs.putString("ota-key", generated) == strlen(generated)) updateKey = generated;
    }
    const auto* target = esp_ota_get_next_update_partition(nullptr);
    if (target && target != esp_ota_get_running_partition() && updateKey.length() == sizeof(otaKey) - 1) {
        updateKey.toCharArray(otaKey, sizeof(otaKey));
        otaTarget = target;
    }
}

void reportKey() {
    if (otaTarget) Serial.printf("MS42_OTA key=%s\n", otaKey);
}

uint32_t maxBytes() { return otaTarget ? otaTarget->size : 0; }

void confirmBoot(bool wifiReady) {
#ifdef CONFIG_APP_ROLLBACK_ENABLE
    esp_ota_img_states_t state;
    if (esp_ota_get_state_partition(esp_ota_get_running_partition(), &state) == ESP_OK &&
        state == ESP_OTA_IMG_PENDING_VERIFY) {
        if (wifiReady && otaTarget && esp_ota_mark_app_valid_cancel_rollback() == ESP_OK) {
            Serial.println("MS42_OTA boot_confirmed");
        } else {
            Serial.println("MS42_OTA rolling_back");
            esp_ota_mark_app_invalid_rollback_and_reboot();
            Serial.println("MS42_OTA error=rollback_failed");
        }
    }
#else
    (void)wifiReady;
#endif
}

void processUpdate(const Ms42::Monitor& monitor, bool restartPending) {
    // Reserve on the monitor task before it can start a new acquisition.
    auto expected = OtaStage::Requested;
    if (otaStage.load() != expected) return;
    const bool ready = !restartPending && !monitor.running() && !monitor.waiting() && Recorder::canStart();
    otaStage.compare_exchange_strong(expected, ready ? OtaStage::Writing : OtaStage::Rejected);
}

bool updating() { return otaStage.load() == OtaStage::Writing; }

esp_err_t uploadFirmware(httpd_req_t* req) {
    if (!validSession(req)) return otaError(req, "invalid_session", "403 Forbidden");
    if (!otaTarget) return otaError(req, "ota_unavailable", "503 Service Unavailable");
    char key[sizeof(otaKey)], type[32];
    if (httpd_req_get_hdr_value_str(req, "X-E46-OTA-Key", key, sizeof(key)) != ESP_OK || strcmp(key, otaKey))
        return otaError(req, "invalid_ota_key", "403 Forbidden");
    if (httpd_req_get_hdr_value_str(req, "Content-Type", type, sizeof(type)) != ESP_OK ||
        strcmp(type, "application/octet-stream"))
        return otaError(req, "invalid_image", "415 Unsupported Media Type");
    if (!req->content_len || req->content_len > otaTarget->size)
        return otaError(req, "invalid_image_size", "400 Bad Request");
    if (!reserveOta()) return otaError(req, "monitor_busy", "409 Conflict");

    OtaWrite upload;
    if (esp_ota_begin(otaTarget, req->content_len, &upload.handle) != ESP_OK)
        return otaError(req, "ota_write_failed", "500 Internal Server Error");
    upload.started = true;

    constexpr size_t tagLength = sizeof(otaImageTag) - 1;
    // The HTTP server runs one handler at a time. Keep this buffer off its stack.
    static std::array<char, otaChunkSize + tagLength - 1> buffer;
    size_t tail = 0;
    bool matchingBuild = false;
    const auto deadline = bootMs() + otaUploadTimeoutMs;
    for (size_t remaining = req->content_len; remaining;) {
        if (bootMs() >= deadline) return otaError(req, "upload_interrupted", "408 Request Timeout");
        const int received = httpd_req_recv(req, buffer.data() + tail, std::min(remaining, otaChunkSize));
        if (received <= 0) return otaError(req, "upload_interrupted", "408 Request Timeout");
        const auto written = esp_ota_write(upload.handle, buffer.data() + tail, received);
        if (written == ESP_ERR_OTA_VALIDATE_FAILED) return otaError(req, "invalid_image", "400 Bad Request");
        if (written != ESP_OK) return otaError(req, "ota_write_failed", "500 Internal Server Error");
        remaining -= received;

        if (!matchingBuild) {
            const size_t available = tail + received;
            const auto end = buffer.begin() + available;
            matchingBuild = std::search(buffer.begin(), end, otaImageTag, otaImageTag + tagLength) != end;
            tail = std::min(available, tagLength - 1);
            memmove(buffer.data(), buffer.data() + available - tail, tail);
        }
    }

    if (!matchingBuild) return otaError(req, "wrong_firmware", "400 Bad Request");
    const auto validation = esp_ota_end(upload.handle);
    upload.started = false;
    // The SDK validates the whole partition. Require an image contained in this upload.
    const esp_partition_pos_t writtenImage{otaTarget->address, uint32_t(req->content_len)};
    esp_image_metadata_t image{};
    if (validation != ESP_OK || esp_image_verify(ESP_IMAGE_VERIFY_SILENT, &writtenImage, &image) != ESP_OK ||
        image.image_len != req->content_len)
        return otaError(req, "invalid_image", "400 Bad Request");
    if (esp_ota_set_boot_partition(otaTarget) != ESP_OK)
        return otaError(req, "ota_activation_failed", "500 Internal Server Error");

    Serial.println("MS42_OTA image_verified rebooting");
    jsonReply(req, R"({"accepted":true,"rebooting":true})");
    delay(750);
    esp_restart();
}
} // namespace Ms42Wifi::Ota
#endif
