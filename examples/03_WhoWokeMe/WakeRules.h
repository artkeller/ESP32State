/**
 * @file    WakeRules.h
 * @brief   Wake-up rules for a doorbell that also sends a heartbeat.
 * @version 2.3.0
 *
 * ESP32 chips wake up by pin in different ways: EXT1 on most of them,
 * deep-sleep GPIO wake-up on chips without EXT1 such as the ESP32-C3.
 * ESP32State::HAL hides that difference:
 *
 *   HAL::armPinWakeup(mask, level)   before sleeping
 *   HAL::wokenByPin(pin)             after waking
 *
 * Both exist whenever ESP32STATE_HAS_PIN_WAKEUP is 1. On a chip without any
 * pin wake-up the button rule is not compiled and the doorbell becomes a
 * heartbeat-only device - the build says so.
 */

#ifndef WAKE_RULES_H
#define WAKE_RULES_H

#include <Arduino.h>
#include <ESP32State.h>

// --- Wiring -------------------------------------------------------------------
// Push button between WAKE_PIN and 3V3, and a 10 k resistor from WAKE_PIN to
// GND. The pin must be wake-up capable on your chip: GPIO 4 is on ESP32, S2,
// S3, C3 and C6. On the ESP32-H2 use one of GPIO 7 to 14.
constexpr uint8_t  WAKE_PIN          = 4;
constexpr uint64_t HEARTBEAT_SECONDS = 20;

#if !ESP32STATE_HAS_PIN_WAKEUP
    #pragma message("03_WhoWokeMe: this chip has no pin wake-up from deep sleep - building the heartbeat-only variant")
#endif

RTC_DATA_ATTR static uint32_t ringCount      = 0;
RTC_DATA_ATTR static uint32_t heartbeatCount = 0;

// ---------------------------------------------------------------- conditions

inline bool isFirstStart() {
    return ESP32State::HAL::getResetReason() != ESP_RST_DEEPSLEEP;
}

inline bool wokenByTimer() {
    return ESP32State::HAL::getWakeupCause() == ESP_SLEEP_WAKEUP_TIMER;
}

#if ESP32STATE_HAS_PIN_WAKEUP
inline bool wokenByButton() {
    return ESP32State::HAL::wokenByPin(WAKE_PIN);
}
#endif

// ------------------------------------------------------------------- actions

inline void announceArmed() {
    ringCount = heartbeatCount = 0;
    Serial.printf("Doorbell armed on %s.\n", ESP32State::HAL::getTargetName());
}

inline void sendHeartbeat() {
    heartbeatCount++;
    Serial.printf("heartbeat #%lu - still alive, nobody at the door\n", (unsigned long)heartbeatCount);
}

inline void ringTheBell() {
    ringCount++;
    Serial.printf("DING DONG  - visitor #%lu\n", (unsigned long)ringCount);
}

// --------------------------------------------------------------------- table

inline std::vector<ESP32State::ConditionPair> wakeRules() {
    return {
        //  IF              THEN
        { isFirstStart,   announceArmed },
        { wokenByTimer,   sendHeartbeat },
#if ESP32STATE_HAS_PIN_WAKEUP
        { wokenByButton,  ringTheBell   },
#endif
    };
}

// ------------------------------------------------- arm the same wake sources

inline void sleepUntilSomethingHappens() {
    esp_sleep_enable_timer_wakeup(HEARTBEAT_SECONDS * 1000000ULL);

#if ESP32STATE_HAS_PIN_WAKEUP
    if (!ESP32State::HAL::armPinWakeup(1ULL << WAKE_PIN, true)) {
        Serial.println("Pin wake-up could not be armed - is WAKE_PIN wake-up capable on this chip?");
    }
#endif

    Serial.flush();
    esp_deep_sleep_start();
}

#endif // WAKE_RULES_H
