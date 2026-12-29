#pragma once
#ifdef FM1_WAVESHARE_206
#include <M5GFX.h>
#include <cstdint>

// Waveshare ESP32-S3-Touch-AMOLED-2.06. Pins and power rails come from the
// vendor schematic V1.0 and pin_config.h; see docs/WAVESHARE-206.md.
namespace device::board {

constexpr const char* NAME = "Waveshare 2.06";

extern lgfx::LGFX_Device& display;

struct TouchSample { bool down = false; int x = 0, y = 0; };

bool begin();                 // power rails, display, touch; false if the panel did not start
TouchSample readTouch();      // cached between controller polls
bool bootPressed();           // GPIO0, low when pressed
bool powerPressed();          // GPIO10 follows the PWR key, high when pressed
int batteryPercent();         // -1 when unknown or no battery is fitted
void noteActivity(uint32_t now);
void idleTick(uint32_t now, bool busy); // dims the AMOLED when unused

} // namespace device::board
#endif
