#pragma once
#include <cstddef>
#include <cstdint>
namespace device {
#ifdef FM1_WAVESHARE_206
// On 2026-12-28 the Hub sent 1.75 MB with 624 entries. This board has 8 MiB of
// storage and keeps the entry index in PSRAM, so it has room for growth.
constexpr size_t CATALOGUE_ENTRIES = 2048;
constexpr uint32_t CATALOGUE_BYTES = 3 * 1024 * 1024, HUB_RESPONSE_BYTES = 4 * 1024 * 1024;
#else
constexpr size_t CATALOGUE_ENTRIES = 512;
constexpr uint32_t CATALOGUE_BYTES = 1024 * 1024, HUB_RESPONSE_BYTES = 1024 * 1024;
#endif
}
