/**
 * @file    BootRules.h
 * @brief   The complete start-up behaviour of the sensor node - one table.
 * @version 2.3.0
 *
 * Three layers, top to bottom:
 *   conditions  - read state, change nothing
 *   actions     - do one thing
 *   bootRules() - the table that connects them
 *
 * A reviewer reads the table. A maintainer changes one line.
 */

#ifndef BOOT_RULES_H
#define BOOT_RULES_H

#include <Arduino.h>
#include <ESP32State.h>

// Survives deep sleep, is lost when power is lost. Exactly what a
// calibration value should do.
RTC_DATA_ATTR static float    sensorOffset = 0.0f;
RTC_DATA_ATTR static uint32_t readingNo    = 0;

// ---------------------------------------------------------------- conditions

inline bool isColdBoot() {
    return ESP32State::HAL::getResetReason() == ESP_RST_POWERON;
}

inline bool isTimerWakeup() {
    return ESP32State::HAL::getWakeupCause() == ESP_SLEEP_WAKEUP_TIMER;
}

inline bool isCrash() {
    const esp_reset_reason_t r = ESP32State::HAL::getResetReason();
    return r == ESP_RST_PANIC || r == ESP_RST_INT_WDT || r == ESP_RST_TASK_WDT || r == ESP_RST_WDT;
}

// ------------------------------------------------------------------- actions

inline void calibrateSensor() {
    Serial.println("[cold boot]   calibrating sensor (slow, once per power cycle)...");
    delay(1500);                                   // stands in for a real warm-up
    sensorOffset = 0.42f;
    readingNo    = 0;
}

inline void takeReading() {
    readingNo++;
    Serial.printf("[timer wake]  reading #%lu, offset %.2f - no calibration needed\n",
                  (unsigned long)readingNo, sensorOffset);
}

inline void recalibrateAfterCrash() {
    Serial.println("[crash]       last run ended in a crash - calibration is not trusted");
    calibrateSensor();
}

inline void onUnplannedStart() {
    Serial.println("[unplanned]   no rule for this start cause - staying awake for inspection");
}

// --------------------------------------------------------------------- table

inline std::vector<ESP32State::ConditionPair> bootRules() {
    return {
        //  IF               THEN
        { isColdBoot,     calibrateSensor },
        { isTimerWakeup,  takeReading     },
        { isCrash,        recalibrateAfterCrash },
    };
}

#endif // BOOT_RULES_H
