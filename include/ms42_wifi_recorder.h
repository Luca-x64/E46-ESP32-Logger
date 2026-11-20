#pragma once
#include "ms42_trip_archive.h"

namespace Ms42Wifi::Recorder {
void begin();
void start();
bool canStart();
bool flush(uint32_t timeoutMs);
void sample(const Sample& sample, uint64_t elapsed);
void finish(uint64_t elapsed, bool complete);
const char* state();
const char* error();
uint32_t used();
bool list(uint64_t before, TripInfo* out, size_t& count, bool& more);
enum class ReadResult { Ok, Missing, IoError, Unavailable };
ReadResult read(uint64_t trip, uint32_t offset, TripRecord* out, size_t& count, uint32_t& total);
}

