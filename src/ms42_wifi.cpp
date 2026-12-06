#ifdef CAR_ENABLE_MS42_WIFI
#include <Arduino.h>
#include <Preferences.h>
#include <WiFi.h>
#include <esp_http_server.h>
#include <esp_image_format.h>
#include <esp_ota_ops.h>
#include <esp_system.h>
#include <esp_timer.h>
#include <algorithm>
#include <atomic>
#include <string>
#include "display_ui.h"
#include "ms42_wifi.h"
#include "ms42_wifi_recorder.h"

extern const char htmlStart[] asm("_binary_web_ms42_html_start");
extern const char htmlEnd[] asm("_binary_web_ms42_html_end");
extern const char cssStart[] asm("_binary_web_ms42_css_start");
extern const char cssEnd[] asm("_binary_web_ms42_css_end");
extern const char jsStart[] asm("_binary_web_ms42_js_start");
extern const char jsEnd[] asm("_binary_web_ms42_js_end");

#ifdef CONFIG_APP_ROLLBACK_ENABLE
extern "C" bool verifyRollbackLater() { return true; }
#endif

namespace Ms42Wifi {
namespace {
using Ms42::Command;
constexpr char ssid[] = "E46-Monitor";
constexpr char address[] = "192.168.4.1";
constexpr char hex[] = "0123456789abcdef";
char bootId[17], sessionToken[33], otaKey[33];
const esp_partition_t* otaTarget = nullptr;
constexpr char otaImageTag[] = "E46-MS42-WIFI-OTA-IMAGE-V1";
constexpr size_t otaChunkSize = 4096;
constexpr uint64_t otaUploadTimeoutMs = 90000;
enum class OtaStage { Idle, Requested, Rejected, Writing };
std::atomic<OtaStage> otaStage{OtaStage::Idle};
History history;
Capture capture;
portMUX_TYPE liveLock = portMUX_INITIALIZER_UNLOCKED;
portMUX_TYPE commandLock = portMUX_INITIALIZER_UNLOCKED;

struct Status {
    const char* state = "disconnected";
    const char* reason = "none";
    bool ready = false, running = false, waiting = false, locked = false, link = false;
    uint32_t reads = 0, samples = 0, rx = 0, tx = 0, errors = 0, malformed = 0, dropped = 0;
    RecoveryStatus recovery;
};
Status status;
struct OledStatus {
    const char* state = DisplayConfig::oledEnabled ? "probing" : "disabled";
    uint8_t address = 0, wireError = 0;
    const char* pattern = nullptr;
};
OledStatus oledStatus;
bool oledTestRequested = false;

struct Mailbox {
    Command pending = Command::None;
    uint32_t issued = 0, done = 0;
    bool accepted = false;
};
Mailbox mailbox;

struct Sink {
    void start() { Recorder::start(); }
    void sample(Sample sample, uint64_t elapsed) {
        portENTER_CRITICAL(&liveLock);
        sample = history.push(sample);
        portEXIT_CRITICAL(&liveLock);
        Recorder::sample(sample, elapsed);
    }
    void finish(uint64_t elapsed, bool complete) { Recorder::finish(elapsed, complete); }
} sink;

void randomHex(char* out, size_t n) {
    uint8_t bytes[16];
    esp_fill_random(bytes, n);
    for (size_t i = 0; i < n; ++i) {
        out[i * 2] = hex[bytes[i] >> 4];
        out[i * 2 + 1] = hex[bytes[i] & 15];
    }
    out[2 * n] = '\0';
}

void quote(std::string& json, const char* value) {
    if (!value) { json += "null"; return; }
    json += '"';
    for (unsigned char c; (c = *value++);) {
        if (c == '"' || c == '\\') { json += '\\'; json += char(c); }
        else if (c < 32) { json += "\\u00"; json += hex[c >> 4]; json += hex[c & 15]; }
        else json += char(c);
    }
    json += '"';
}

void number(std::string& json, uint64_t n) { json += std::to_string(n); }
void boolean(std::string& json, bool value) { json += value ? "true" : "false"; }

void values(std::string& json, const std::array<uint8_t, frameSize>& raw, uint8_t gear) {
    json += R"(,"raw":")";
    for (auto b : raw) { json += hex[b >> 4]; json += hex[b & 15]; }
    json += R"(","v":[)";
    Ms42::AnalogSnapshot snapshot;
    const bool valid = Ms42::decodeAnalog(raw.data(), raw.size(), snapshot) == Ms42::AnalogResult::Ok;
    for (unsigned i = 0; i < std::size(DisplayConfig::fields); ++i) {
        if (i) json += ',';
        const auto value = DisplayUi::snapshotValue(snapshot, gear, static_cast<DisplayConfig::FieldId>(i));
        if (!valid || !value.valid) { json += "null"; continue; }
        char numeric[32];
        snprintf(numeric, sizeof(numeric), "%.7g", value.number);
        json += numeric;
    }
    json += "]}";
}

void liveSample(std::string& json, const Sample& sample) {
    json += R"({"seq":)"; number(json, sample.sequence);
    json += R"(,"at":)"; number(json, sample.at);
    json += R"(,"run":)"; number(json, sample.run);
    values(json, sample.raw, sample.gear);
}

esp_err_t reply(httpd_req_t* req, const char* body, size_t length, const char* mime,
                const char* result = "200 OK") {
    httpd_resp_set_status(req, result);
    httpd_resp_set_type(req, mime);
    httpd_resp_set_hdr(req, "Cache-Control", "no-store");
    httpd_resp_set_hdr(req, "X-Content-Type-Options", "nosniff");
    httpd_resp_set_hdr(req, "Content-Security-Policy",
                       "default-src 'none'; script-src 'self'; style-src 'self'; connect-src 'self'; "
                       "img-src 'self' data:; base-uri 'none'; frame-ancestors 'none'");
    return httpd_resp_send(req, body, length);
}

esp_err_t jsonReply(httpd_req_t* req, const std::string& json, const char* result = "200 OK") {
    return reply(req, json.data(), json.size(), "application/json; charset=utf-8", result);
}

bool query(httpd_req_t* req, const char* name, char* value, size_t size) {
    char buffer[128];
    return httpd_req_get_url_query_str(req, buffer, sizeof(buffer)) == ESP_OK &&
           httpd_query_key_value(buffer, name, value, size) == ESP_OK;
}

bool decimal(const char* value, uint64_t& out) {
    uint64_t number = 0;
    if (!*value) return false;
    for (; *value; ++value) {
        if (*value < '0' || *value > '9') return false;
        unsigned digit = *value - '0';
        if (number > (UINT64_MAX - digit) / 10) return false;
        number = number * 10 + digit;
    }
    out = number;
    return true;
}

bool queryNumber(httpd_req_t* req, const char* name, uint64_t& out) {
    char value[24];
    return query(req, name, value, sizeof(value)) && decimal(value, out);
}

struct Asset { const char* begin; const char* end; const char* mime; };
const Asset page{htmlStart, htmlEnd, "text/html; charset=utf-8"};
const Asset style{cssStart, cssEnd, "text/css; charset=utf-8"};
const Asset script{jsStart, jsEnd, "text/javascript; charset=utf-8"};
esp_err_t asset(httpd_req_t* req) {
    const auto& file = *static_cast<const Asset*>(req->user_ctx);
    return reply(req, file.begin, file.end - file.begin, file.mime);
}

esp_err_t config(httpd_req_t* req) {
    std::string json = R"({"token":)";
    quote(json, sessionToken);
    json += R"(,"config":)"; quote(json, DisplayConfig::id);
    json += R"(,"staleMs":)"; number(json, Ms42::monitorStaleMs);
    json += R"(,"historyMs":)"; number(json, historyMs);
    json += R"(,"archiveLimit":)"; number(json, archiveLimit);
    json += R"(,"otaMaxBytes":)"; number(json, otaTarget ? otaTarget->size : 0);
#ifdef E46_OLED_BENCH
    json += R"(,"oledBench":true)";
#endif
    json += R"(,"partMs":)"; number(json, partMs);
    json += R"(,"fields":[)";
    bool first = true;
    for (const auto& field : DisplayConfig::fields) {
        if (!first) json += ',';
        first = false;
        json += R"({"key":)"; quote(json, field.key);
        json += R"(,"label":)"; quote(json, field.label);
        json += R"(,"unit":)"; quote(json, field.unit);
        json += R"(,"note":)"; quote(json, field.note);
        json += R"(,"decimals":)"; number(json, field.decimals);
        json += '}';
    }
    json += R"(],"pages":[)";
    first = true;
    for (const auto& tab : DisplayConfig::pages) {
        if (!first) json += ',';
        first = false;
        json += R"({"id":)"; quote(json, tab.id);
        json += R"(,"title":)"; quote(json, tab.title);
        json += R"(,"layout":)"; quote(json, tab.layout);
        json += R"(,"fields":[)";
        for (size_t i = 0; i < tab.count; ++i) {
            if (i) json += ',';
            number(json, tab.fields[i]);
        }
        json += "]}";
    }
    json += "]}";
    return jsonReply(req, json);
}

esp_err_t live(httpd_req_t* req) {
    uint64_t after = 0;
    char boot[sizeof(bootId)];
    if (query(req, "boot", boot, sizeof(boot)) && !strcmp(boot, bootId)) queryNumber(req, "after", after);
    std::array<Sample, samplePageSize> batch;
    bool more;
    portENTER_CRITICAL(&liveLock);
    const auto current = status;
    const auto oled = oledStatus;
    const auto now = bootMs();
    const auto latest = history.latest();
    const size_t count = history.read(after, now, batch.data(), more);
    portEXIT_CRITICAL(&liveLock);

    const bool fresh = current.link && latest.sequence && now - latest.at < Ms42::monitorStaleMs;
    std::string json = R"({"boot":)";
    json.reserve(1024 + count * 320);
    quote(json, bootId);
    json += R"(,"now":)"; number(json, now);
    json += R"(,"state":)"; quote(json, current.state);
    json += R"(,"reason":)"; quote(json, current.reason);
    json += R"(,"ready":)"; boolean(json, current.ready);
    json += R"(,"running":)"; boolean(json, current.running);
    json += R"(,"waiting":)"; boolean(json, current.waiting);
    json += R"(,"locked":)"; boolean(json, current.locked);
    json += R"(,"reads":)"; number(json, current.reads);
    json += R"(,"validFrames":)"; number(json, current.samples);
    json += R"(,"rx":)"; number(json, current.rx);
    json += R"(,"tx":)"; number(json, current.tx);
    json += R"(,"lineErrors":)"; number(json, current.errors);
    json += R"(,"malformed":)"; number(json, current.malformed);
    json += R"(,"dropped":)"; number(json, current.dropped);
    json += R"(,"ecuResponding":)"; boolean(json, current.link || !strcmp(current.reason, "ecu_status_not_positive"));
    json += R"(,"recovery":)"; quote(json, current.recovery.phase);
    json += R"(,"recoveryAttempt":)"; number(json, current.recovery.attempt);
    json += R"(,"recoveryWaitMs":)"; number(json, current.recovery.waitMs);
    json += R"(,"lastFault":)"; number(json, current.recovery.fault);
    json += R"(,"restartWaitMs":)"; number(json, current.recovery.restartWaitMs);
    json += R"(,"recording":)"; quote(json, Recorder::state());
    json += R"(,"storageError":)"; quote(json, Recorder::error());
    json += R"(,"oled":{"state":)"; quote(json, oled.state);
    json += R"(,"scl":)"; if constexpr (DisplayConfig::oledEnabled) number(json, DisplayConfig::oledScl); else json += "null";
    json += R"(,"sda":)"; if constexpr (DisplayConfig::oledEnabled) number(json, DisplayConfig::oledSda); else json += "null";
    json += R"(,"address":)"; if (oled.address) number(json, oled.address); else json += "null";
    json += R"(,"wireError":)"; number(json, oled.wireError);
    if (oled.pattern) { json += R"(,"pattern":)"; quote(json, oled.pattern); }
    json += '}';
    json += R"(,"used":)"; number(json, Recorder::used());
    json += R"(,"latest":)";
    if (fresh) liveSample(json, latest); else json += "null";
    json += R"(,"more":)"; boolean(json, more);
    json += R"(,"samples":[)";
    for (size_t i = 0; i < count; ++i) {
        if (i) json += ',';
        liveSample(json, batch[i]);
    }
    json += "]}";
    return jsonReply(req, json);
}

esp_err_t trips(httpd_req_t* req) {
    uint64_t before = 0;
    queryNumber(req, "before", before);
    std::array<TripInfo, tripPageSize> page;
    size_t count;
    bool more;
    if (!Recorder::list(before, page.data(), count, more))
        return jsonReply(req, R"({"error":"archive_unavailable"})", "503 Service Unavailable");
    std::string json = R"({"more":)";
    boolean(json, more);
    json += R"(,"used":)"; number(json, Recorder::used());
    json += R"(,"trips":[)";
    for (size_t i = 0; i < count; ++i) {
        if (i) json += ',';
        const auto& trip = page[i];
        json += R"({"id":")"; number(json, trip.id);
        json += R"(","duration":)"; number(json, trip.duration);
        json += R"(,"count":)"; number(json, trip.count);
        json += R"(,"parts":)"; number(json, trip.parts);
        json += R"(,"complete":)"; boolean(json, trip.complete);
        json += '}';
    }
    json += "]}";
    return jsonReply(req, json);
}

esp_err_t tripSamples(httpd_req_t* req) {
    uint64_t id, offset = 0;
    if (!queryNumber(req, "id", id) || !id)
        return jsonReply(req, R"({"error":"invalid_trip"})", "400 Bad Request");
    queryNumber(req, "offset", offset);
    if (offset > UINT32_MAX)
        return jsonReply(req, R"({"error":"invalid_offset"})", "400 Bad Request");
    std::array<TripRecord, samplePageSize> page;
    size_t count;
    uint32_t total;
    const auto result = Recorder::read(id, uint32_t(offset), page.data(), count, total);
    if (result == Recorder::ReadResult::Missing)
        return jsonReply(req, R"({"error":"trip_removed"})", "404 Not Found");
    if (result != Recorder::ReadResult::Ok)
        return jsonReply(req, R"({"error":"archive_read_failed"})", "503 Service Unavailable");
    std::string json = R"({"total":)";
    json.reserve(128 + count * 320);
    number(json, total);
    json += R"(,"offset":)"; number(json, offset);
    json += R"(,"samples":[)";
    for (size_t i = 0; i < count; ++i) {
        if (i) json += ',';
        const auto& record = page[i];
        json += R"({"at":)"; number(json, record.elapsed);
        values(json, record.raw, record.gear);
    }
    json += "]}";
    return jsonReply(req, json);
}

bool validSession(httpd_req_t* req) {
    char token[sizeof(sessionToken)], host[32];
    return httpd_req_get_hdr_value_str(req, "Host", host, sizeof(host)) == ESP_OK &&
        (!strcmp(host, address) || !strcmp(host, "192.168.4.1:80")) &&
        httpd_req_get_hdr_value_str(req, "X-E46-Token", token, sizeof(token)) == ESP_OK &&
        !strcmp(token, sessionToken);
}

esp_err_t webCommand(httpd_req_t* req) {
    if (!validSession(req))
        return jsonReply(req, R"({"error":"invalid_session"})", "403 Forbidden");
    if (req->content_len)
        return jsonReply(req, R"({"error":"body_not_supported"})", "400 Bad Request");
    const auto request = static_cast<const Command*>(req->user_ctx);
    portENTER_CRITICAL(&commandLock);
    const uint32_t id = ++mailbox.issued;
    mailbox.pending = *request;
    portEXIT_CRITICAL(&commandLock);

    const auto deadline = bootMs() + 500;
    do {
        portENTER_CRITICAL(&commandLock);
        const bool done = mailbox.done == id;
        const bool accepted = mailbox.accepted;
        portEXIT_CRITICAL(&commandLock);
        if (done) {
            return accepted ? jsonReply(req, R"({"accepted":true})")
                            : jsonReply(req, R"({"accepted":false})", "409 Conflict");
        }
        vTaskDelay(1);
    } while (bootMs() < deadline);

    portENTER_CRITICAL(&commandLock);
    const bool done = mailbox.done == id;
    const bool accepted = mailbox.accepted;
    const bool canceled = mailbox.pending != Command::None;
    if (canceled) mailbox.pending = Command::None;
    portEXIT_CRITICAL(&commandLock);
    if (done) return accepted ? jsonReply(req, R"({"accepted":true})")
                              : jsonReply(req, R"({"accepted":false})", "409 Conflict");
    return canceled ? jsonReply(req, R"({"error":"command_timeout"})", "504 Gateway Timeout")
                    : jsonReply(req, R"({"accepted":null})", "202 Accepted");
}

esp_err_t webOledTest(httpd_req_t* req) {
    if (!validSession(req))
        return jsonReply(req, R"({"error":"invalid_session"})", "403 Forbidden");
    if (req->content_len)
        return jsonReply(req, R"({"error":"body_not_supported"})", "400 Bad Request");
    portENTER_CRITICAL(&liveLock);
    const bool ready = !oledTestRequested && !strcmp(oledStatus.state, "ready");
    if (ready) oledTestRequested = true;
    portEXIT_CRITICAL(&liveLock);
    return ready ? jsonReply(req, R"({"accepted":true})")
                 : jsonReply(req, R"({"error":"oled_not_ready"})", "409 Conflict");
}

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

bool startServer() {
    static Asset assets[] = {page, style, script};
    static Command start = Command::Live, stop = Command::Stop;
    static Command retry = Command::RetryLink, restart = Command::RestartMonitor;
    const httpd_uri_t routes[] = {
        {"/", HTTP_GET, asset, &assets[0]},
        {"/ms42.css", HTTP_GET, asset, &assets[1]},
        {"/ms42.js", HTTP_GET, asset, &assets[2]},
        {"/api/config", HTTP_GET, config, nullptr},
        {"/api/live", HTTP_GET, live, nullptr},
        {"/api/trips", HTTP_GET, trips, nullptr},
        {"/api/trip", HTTP_GET, tripSamples, nullptr},
        {"/api/start", HTTP_POST, webCommand, &start},
        {"/api/stop", HTTP_POST, webCommand, &stop},
        {"/api/retry", HTTP_POST, webCommand, &retry},
        {"/api/restart", HTTP_POST, webCommand, &restart},
        {"/api/oled-test", HTTP_POST, webOledTest, nullptr},
        {"/api/firmware", HTTP_POST, uploadFirmware, nullptr}
    };
    httpd_config_t serverConfig = HTTPD_DEFAULT_CONFIG();
    serverConfig.stack_size = 8192;
    serverConfig.max_uri_handlers = std::size(routes);
    serverConfig.lru_purge_enable = true;
    serverConfig.recv_wait_timeout = 1;
    serverConfig.send_wait_timeout = 1;
    httpd_handle_t server = nullptr;
    if (httpd_start(&server, &serverConfig) != ESP_OK) {
        Serial.println("MS42_WIFI error=http_start_failed");
        return false;
    }
    for (const auto& route : routes) {
        if (httpd_register_uri_handler(server, &route) != ESP_OK) {
            httpd_stop(server);
            Serial.println("MS42_WIFI error=http_route_failed");
            return false;
        }
    }
    Serial.println("MS42_WIFI dashboard=http://192.168.4.1");
    return true;
}

bool startWifi() {
    // Bring up the radio for RNG entropy before generating credentials.
    WiFi.persistent(false);
    if (!WiFi.mode(WIFI_STA)) { Serial.println("MS42_WIFI error=wifi_init"); return false; }
    Preferences prefs;
    if (!prefs.begin("e46-monitor", false)) {
        WiFi.mode(WIFI_OFF); Serial.println("MS42_WIFI error=nvs_unavailable"); return false;
    }
    String password = prefs.getString("password");
    if (password.length() != 24) {
        char generated[25];
        randomHex(generated, 12);
        if (prefs.putString("password", generated) != strlen(generated)) {
            WiFi.mode(WIFI_OFF); Serial.println("MS42_WIFI error=nvs_write_failed"); return false;
        }
        password = generated;
    }
    String updateKey = prefs.getString("ota-key");
    if (updateKey.length() != sizeof(otaKey) - 1) {
        char generated[sizeof(otaKey)];
        randomHex(generated, (sizeof(otaKey) - 1) / 2);
        if (prefs.putString("ota-key", generated) == strlen(generated)) updateKey = generated;
    }
    prefs.end();
    const auto* target = esp_ota_get_next_update_partition(nullptr);
    if (target && target != esp_ota_get_running_partition() && updateKey.length() == sizeof(otaKey) - 1) {
        updateKey.toCharArray(otaKey, sizeof(otaKey));
        otaTarget = target;
    }
    randomHex(bootId, 8);
    randomHex(sessionToken, 16);
    const IPAddress ip(192, 168, 4, 1);
    if (!WiFi.softAP(ssid, password.c_str(), 1, 0, 4) ||
        !WiFi.softAPConfig(ip, ip, IPAddress(255, 255, 255, 0)) || !WiFi.mode(WIFI_AP)) {
        WiFi.mode(WIFI_OFF); Serial.println("MS42_WIFI error=access_point_failed"); return false;
    }
    Serial.printf("MS42_WIFI ssid=%s password=%s\n", ssid, password.c_str());
    if (otaTarget) Serial.printf("MS42_OTA key=%s\n", otaKey);
    return startServer();
}
} // namespace

void begin() {
    Recorder::begin();
    const bool wifiReady = startWifi();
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

uint64_t bootMs() { return esp_timer_get_time() / 1000; }

void publish(const Ms42::Monitor& monitor, uint32_t now, unsigned gear) {
    const auto clock = bootMs();
    const uint32_t age = now - monitor.at();
    capture.publish(monitor, clock >= age ? clock - age : 0, gear, sink);
}

void settle(const Ms42::Monitor& monitor) { capture.settle(monitor, bootMs(), sink); }

bool command(Ms42::Monitor& monitor, Command request, uint32_t now) {
    const bool accepted = capture.command(monitor, request, now, bootMs(), sink);
    settle(monitor);
    return accepted;
}

void processCommand(Ms42::Monitor& monitor, uint32_t now, CommandHandler handler) {
    portENTER_CRITICAL(&commandLock);
    const auto request = mailbox.pending;
    const auto id = mailbox.issued;
    mailbox.pending = Command::None;
    portEXIT_CRITICAL(&commandLock);
    if (request == Command::None) return;
    const bool accepted = handler(monitor, request, now);
    portENTER_CRITICAL(&commandLock);
    mailbox.accepted = accepted;
    mailbox.done = id;
    portEXIT_CRITICAL(&commandLock);
}

bool takeOledTestRequest() {
    portENTER_CRITICAL(&liveLock);
    const auto pending = oledTestRequested;
    oledTestRequested = false;
    portEXIT_CRITICAL(&liveLock);
    return pending;
}

void updateOled(const char* state, uint8_t address, uint8_t wireError, const char* pattern) {
    portENTER_CRITICAL(&liveLock);
    oledStatus = {state, address, wireError, pattern};
    portEXIT_CRITICAL(&liveLock);
}

void update(const Ms42::Monitor& monitor, bool ready, uint32_t ftdiRx, uint32_t ftdiTx,
            uint32_t errors, uint32_t malformed, uint32_t dropped, RecoveryStatus recovery) {
    const Status current{monitor.state(), monitor.reason(), ready, monitor.running(),
                         monitor.waiting(), monitor.locked(), monitor.linkValid(),
                         monitor.attempts(), monitor.samples(), ftdiRx, ftdiTx, errors, malformed, dropped, recovery};
    portENTER_CRITICAL(&liveLock);
    status = current;
    portEXIT_CRITICAL(&liveLock);
}
} // namespace Ms42Wifi
#endif
