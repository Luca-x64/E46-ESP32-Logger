#ifdef CAR_ENABLE_MS42_WIFI
#include <Arduino.h>
#include <esp_littlefs.h>
#include <esp_partition.h>
#include <freertos/queue.h>
#include <freertos/semphr.h>
#include <atomic>
#include <cerrno>
#include <dirent.h>
#include <fcntl.h>
#include <sys/stat.h>
#include <unistd.h>
#include "ms42_wifi.h"
#include "ms42_wifi_recorder.h"

namespace Ms42Wifi::Recorder {
namespace {
constexpr char partitionLabel[] = "spiffs";
constexpr char directory[] = "/e46flash/trips";
constexpr unsigned queueLength = 32;

struct FilePath {
    char value[64];
    explicit FilePath(PartKey key) {
        snprintf(value, sizeof(value), "%s/%016llx-%08lx.e46", directory,
                 (unsigned long long)key.trip, (unsigned long)key.part);
    }
};

class LittleFsStorage : public TripStorage {
    int open(PartKey key, bool create) override {
        return ::open(FilePath(key).value, create ? O_WRONLY | O_CREAT | O_EXCL : O_RDONLY, 0600);
    }
    int read(int file, uint32_t offset, void* data, size_t size) override {
        if (lseek(file, offset, SEEK_SET) < 0) return -1;
        return ::read(file, data, size);
    }
    bool write(int file, const void* data, size_t size) override {
        return ::write(file, data, size) == int(size);
    }
    bool sync(int file) override { return fsync(file) == 0; }
    bool close(int file) override { return ::close(file) == 0; }
    bool remove(PartKey key) override {
        return unlink(FilePath(key).value) == 0 || errno == ENOENT;
    }
};

LittleFsStorage storage;
TripArchive archive(storage);
SemaphoreHandle_t archiveMutex;
QueueHandle_t events;
std::atomic<bool> mounted{false}, busy{false};
std::atomic<uint32_t> allocated{0};
std::atomic<const char*> diskState{"initializing"}, diskError{nullptr}, producerError{nullptr};
bool recording = false; // USB loop only

enum class EventType : uint8_t { Start, Sample, Finish };
struct Event {
    EventType type;
    TripRecord record{};
    bool complete = false;
};

class ArchiveLock {
    bool held_;
public:
    explicit ArchiveLock(TickType_t wait) : held_(xSemaphoreTake(archiveMutex, wait) == pdTRUE) {}
    ~ArchiveLock() { if (held_) xSemaphoreGive(archiveMutex); }
    explicit operator bool() const { return held_; }
};

bool erasedPartition() {
    const auto* partition = esp_partition_find_first(ESP_PARTITION_TYPE_DATA,
                                                     ESP_PARTITION_SUBTYPE_DATA_SPIFFS, partitionLabel);
    if (!partition || partition->encrypted) return false;
    std::array<uint8_t, 1024> bytes;
    for (size_t offset = 0; offset < partition->size; offset += bytes.size()) {
        const auto length = std::min(bytes.size(), size_t(partition->size) - offset);
        if (esp_partition_read(partition, offset, bytes.data(), length) != ESP_OK ||
            !std::all_of(bytes.begin(), bytes.begin() + length, [](auto b) { return b == 0xff; }))
            return false;
        if (offset % (64 * 1024) == 0) vTaskDelay(1);
    }
    return true;
}

bool mount() {
    esp_vfs_littlefs_conf_t config{};
    config.base_path = "/e46flash";
    config.partition_label = partitionLabel;
    if (esp_vfs_littlefs_register(&config) != ESP_OK) {
        if (!erasedPartition() || esp_littlefs_format(partitionLabel) != ESP_OK ||
            esp_vfs_littlefs_register(&config) != ESP_OK) return false;
    }
    if (mkdir(directory, 0700) && errno != EEXIST) return false;
    DIR* dir = opendir(directory);
    if (!dir) return false;
    while (auto* entry = readdir(dir)) {
        unsigned long long trip;
        unsigned long part;
        int length = 0;
        if (sscanf(entry->d_name, "%16llx-%8lx.e46%n", &trip, &part, &length) != 2 ||
            length != 29 || !trip) continue;
        const PartKey key{trip, uint32_t(part)};
        const FilePath path(key);
        if (strcmp(strrchr(path.value, '/') + 1, entry->d_name)) continue;
        struct stat info{};
        if (stat(path.value, &info) == 0 && S_ISREG(info.st_mode))
            archive.recover(key, info.st_size);
        vTaskDelay(1);
    }
    closedir(dir);
    archive.sortRecovered();
    allocated = archive.used();
    return true;
}

void task(void*) {
    if (!mount()) {
        diskError = "mount_failed";
        diskState = "unavailable";
        vTaskDelete(nullptr);
        return;
    }
    diskState = "idle";
    mounted = true;
    TickType_t wait = portMAX_DELAY;
    for (;;) {
        Event event;
        const bool received = xQueueReceive(events, &event, wait) == pdTRUE;
        ArchiveLock lock(portMAX_DELAY);
        const auto now = bootMs();
        if (received) {
            switch (event.type) {
                case EventType::Start:
                    archive.start();
                    diskError = nullptr;
                    break;
                case EventType::Sample:
                    archive.append(event.record, now);
                    break;
                case EventType::Finish:
                    archive.finish(event.record.elapsed, event.complete);
                    break;
            }
        }
        archive.tick(bootMs());
        wait = busy.load() ? pdMS_TO_TICKS(archive.untilSync(bootMs())) : portMAX_DELAY;
        allocated = archive.used();
        if (archive.error()) diskError = archive.error();
        if (received && event.type == EventType::Finish) {
            diskState = "idle";
            busy = false;
            wait = portMAX_DELAY;
        } else if (received && event.type == EventType::Sample && !diskError.load()) {
            const char* expected = diskState.load();
            if (!strcmp(expected, "pending")) diskState.compare_exchange_strong(expected, "recording");
        }
    }
}
} // namespace

void begin() {
    archiveMutex = xSemaphoreCreateMutex();
    events = xQueueCreate(queueLength, sizeof(Event));
    if (!archiveMutex || !events || xTaskCreate(task, "ms42-flash", 6144, nullptr, 2, nullptr) != pdPASS) {
        diskError = "recorder_unavailable";
        diskState = "unavailable";
    }
}

bool canStart() { return strcmp(state(), "initializing") && !busy.load(); }

bool flush(uint32_t timeoutMs) {
    const uint32_t started = millis();
    while (busy.load() && uint32_t(millis() - started) < timeoutMs) vTaskDelay(1);
    return !busy.load();
}

void start() {
    producerError = nullptr;
    if (!mounted.load()) {
        producerError = diskError.load() ? diskError.load() : "mount_pending";
        return;
    }
    if (busy.exchange(true)) {
        producerError = "previous_trip_closing";
        return;
    }
    diskError = nullptr;
    diskState = "pending";
    const Event event{EventType::Start};
    xQueueSend(events, &event, 0); // The previous Finish has already been consumed.
    recording = true;
}

void sample(const Sample& sample, uint64_t elapsed) {
    if (!recording || diskError.load()) return;
    // Keep one slot for Finish even when flash is temporarily slower than USB.
    if (uxQueueSpacesAvailable(events) <= 1) {
        producerError = "queue_full";
        finish(elapsed, false);
        return;
    }
    const Event event{EventType::Sample, {elapsed, sample.gear, sample.raw}};
    xQueueSend(events, &event, 0);
}

void finish(uint64_t elapsed, bool complete) {
    if (!recording) return;
    recording = false;
    diskState = "closing";
    const Event event{EventType::Finish, {elapsed}, complete};
    xQueueSend(events, &event, 0);
}

const char* state() { return diskState.load(); }
const char* error() {
    const char* issue = producerError.load();
    return issue ? issue : diskError.load();
}
uint32_t used() { return allocated.load(); }

bool list(uint64_t before, TripInfo* out, size_t& count, bool& more) {
    if (!mounted.load()) return false;
    ArchiveLock lock(pdMS_TO_TICKS(75));
    if (!lock) return false;
    count = archive.list(before, out, more);
    return true;
}

ReadResult read(uint64_t trip, uint32_t offset, TripRecord* out, size_t& count, uint32_t& total) {
    if (!mounted.load()) return ReadResult::Unavailable;
    ArchiveLock lock(pdMS_TO_TICKS(75));
    if (!lock) return ReadResult::Unavailable;
    switch (archive.read(trip, offset, out, count, total)) {
        case TripArchive::ReadResult::Ok: return ReadResult::Ok;
        case TripArchive::ReadResult::Missing: return ReadResult::Missing;
        default: return ReadResult::IoError;
    }
}
} // namespace Ms42Wifi::Recorder
#endif
