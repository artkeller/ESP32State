/**
 * @file    BootSource.h
 * @brief   One seam between the rules and the hardware.
 * @version 2.3.0
 *
 * Rules ask bootsource::reset() and bootsource::wake() instead of the chip.
 * Normally both pass straight through to ESP32State::HAL. During a dry run
 * they return whatever the test injected. No rule can tell the difference.
 */

#ifndef BOOT_SOURCE_H
#define BOOT_SOURCE_H

#include <ESP32State.h>

namespace bootsource {

struct Start {
    esp_reset_reason_t reset;
    esp_sleep_source_t wake;
};

static bool  injecting = false;
static Start injected  = { ESP_RST_UNKNOWN, ESP_SLEEP_WAKEUP_UNDEFINED };

inline esp_reset_reason_t reset() { return injecting ? injected.reset : ESP32State::HAL::getResetReason(); }
inline esp_sleep_source_t wake()  { return injecting ? injected.wake  : ESP32State::HAL::getWakeupCause(); }

inline void inject(Start s) { injected = s; injecting = true; }
inline void useHardware()   { injecting = false; }

} // namespace bootsource

#endif // BOOT_SOURCE_H
