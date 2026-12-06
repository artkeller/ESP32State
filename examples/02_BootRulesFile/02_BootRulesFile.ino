/**
 * @file    02_BootRulesFile.ino
 * @brief   Level 2 of 10 - move the boot logic out of setup(), into one table.
 * @version 2.3.0
 *
 * THE SITUATION
 *   A battery sensor node. Calibration takes 1.5 s and a lot of energy.
 *   The usual sketch either calibrates on every wake-up (battery dead in
 *   weeks) or only once after flashing (wrong values after a power cut).
 *
 * WHAT THIS SHOWS
 *   The start-up behaviour lives in BootRules.h as named conditions, named
 *   actions and one table. setup() below is three lines and never changes.
 *
 * TRY IT (Serial Monitor, 115200 baud)
 *   Power the board: it calibrates once, then wakes every 5 s and only
 *   takes a reading. Pull the plug and reconnect: it calibrates again.
 */

#include <Arduino.h>
#include <ESP32State.h>
#include "BootRules.h"

void setup() {
    Serial.begin(115200);
    for (uint32_t t = millis(); !Serial && millis() - t < 2000;) delay(10);

    ESP32State boot(bootRules(), onUnplannedStart);
    const ESP32State::AnalysisResult result = boot.analyze();

    if (result.matched == 0) {
        return;                                    // unplanned start: stay awake, see loop()
    }

    Serial.println("              sleeping 5 s");
    Serial.flush();
    esp_sleep_enable_timer_wakeup(5ULL * 1000000ULL);
    esp_deep_sleep_start();
}

void loop() {
    delay(1000);                                   // only reached after an unplanned start
}
