#ifdef CAR_ENABLE_MS42_WIFI
#include <Arduino.h>
#include <Preferences.h>
#include <WiFi.h>
#include <esp_http_server.h>
#include <esp_system.h>
#include <esp_timer.h>
#include <string>
#include "display_ui.h"
#include "ms42_ota.h"
#include "ms42_wifi.h"
#include "ms42_wifi_internal.h"
#include "ms42_wifi_recorder.h"

extern const char htmlStart[] asm("_binary_web_ms42_html_start");
extern const char htmlEnd[] asm("_binary_web_ms42_html_end");
extern const char cssStart[] asm("_binary_web_ms42_css_start");
extern const char cssEnd[] asm("_binary_web_ms42_css_end");
extern const char jsStart[] asm("_binary_web_ms42_js_start");
extern const char jsEnd[] asm("_binary_web_ms42_js_end");

namespace Ms42Wifi {
namespace {
using Detail::jsonReply;
using Detail::quote;
using Detail::randomHex;
using Detail::validSession;
using Ms42::Command;
constexpr char ssid[] = "E46-Monitor";
constexpr char address[] = "192.168.4.1";
constexpr char hex[] = "0123456789abcdef";
char bootId[17], sessionToken[33];
History history;
Capture capture;
portMUX_TYPE liveLock = portMUX_INITIALIZER_UNLOCKED;
portMUX_TYPE commandLock = portMUX_INITIALIZER_UNLOCKED;

struct Status {
    const char* state = "disconnected";
    const char* reason = "none";
    bool ready = false, running = false, waiting = false, locked = false, link = false;
    uint32_t reads = 0, samples = 0, rx = 0, tx = 0, errors = 0, malformed = 0, dropped = 0;
    uint32_t baud = 0;
    RecoveryStatus recovery;
};
Status status;
struct OledStatus {
    const char* state = DisplayConfig::oledEnabled ? "probing" : "disabled";
    uint8_t address = 0, wireError = 0;
};
OledStatus oledStatus;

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
    json += R"(,"requestIntervalMs":)"; number(json, Ms42::requestIntervalMs);
    json += R"(,"historyMs":)"; number(json, historyMs);
    json += R"(,"archiveLimit":)"; number(json, archiveLimit);
    json += R"(,"otaMaxBytes":)"; number(json, Ota::maxBytes());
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
    json += R"(,"baud":)"; number(json, current.baud);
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
    if (result == TripArchive::ReadResult::Missing)
        return jsonReply(req, R"({"error":"trip_removed"})", "404 Not Found");
    if (result != TripArchive::ReadResult::Ok)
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
        {"/api/firmware", HTTP_POST, Ota::uploadFirmware, nullptr}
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
    Ota::prepare(prefs);
    prefs.end();
    randomHex(bootId, 8);
    randomHex(sessionToken, 16);
    const IPAddress ip(192, 168, 4, 1);
    if (!WiFi.softAP(ssid, password.c_str(), 1, 0, 4) ||
        !WiFi.softAPConfig(ip, ip, IPAddress(255, 255, 255, 0)) || !WiFi.mode(WIFI_AP)) {
        WiFi.mode(WIFI_OFF); Serial.println("MS42_WIFI error=access_point_failed"); return false;
    }
    Serial.printf("MS42_WIFI ssid=%s password=%s\n", ssid, password.c_str());
    Ota::reportKey();
    return startServer();
}
} // namespace

namespace Detail {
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

esp_err_t jsonReply(httpd_req_t* req, const std::string& json, const char* result) {
    return reply(req, json.data(), json.size(), "application/json; charset=utf-8", result);
}

bool validSession(httpd_req_t* req) {
    char token[sizeof(sessionToken)], host[32];
    return httpd_req_get_hdr_value_str(req, "Host", host, sizeof(host)) == ESP_OK &&
        (!strcmp(host, address) || !strcmp(host, "192.168.4.1:80")) &&
        httpd_req_get_hdr_value_str(req, "X-E46-Token", token, sizeof(token)) == ESP_OK &&
        !strcmp(token, sessionToken);
}
} // namespace Detail

void begin() {
    Recorder::begin();
    Ota::confirmBoot(startWifi());
}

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

void updateOled(const char* state, uint8_t address, uint8_t wireError) {
    portENTER_CRITICAL(&liveLock);
    oledStatus = {state, address, wireError};
    portEXIT_CRITICAL(&liveLock);
}

void update(const Ms42::Monitor& monitor, bool ready, uint32_t ftdiRx, uint32_t ftdiTx,
            uint32_t errors, uint32_t malformed, uint32_t dropped, RecoveryStatus recovery) {
    const Status current{monitor.state(), monitor.reason(), ready, monitor.running(),
                         monitor.waiting(), monitor.locked(), monitor.linkValid(),
                         monitor.attempts(), monitor.samples(), ftdiRx, ftdiTx, errors, malformed, dropped,
                         monitor.baud(), recovery};
    portENTER_CRITICAL(&liveLock);
    status = current;
    portEXIT_CRITICAL(&liveLock);
}
} // namespace Ms42Wifi
#endif
