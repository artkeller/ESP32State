/**
 * @file    07_BlackBoxRecorder.ino
 * @brief   Level 7 of 10 - the crash happened last night. Nobody was watching.
 * @version 2.3.0
 *
 * THE SITUATION
 *   "It restarts sometimes." The device sits in a cabinet, no serial cable
 *   attached. By the time someone connects a laptop, the evidence is gone:
 *   the only thing the usual sketch offers is the reason for the *latest*
 *   start - which is the technician pressing reset.
 *
 * WHAT THIS SHOWS
 *   - ESP32State logs to any Print target: ESP32State::configure(&target)
 *   - BlackBox.h is such a target. It keeps the last ~1000 characters of
 *     boot verdicts in RTC memory, across crashes and restarts
 *   - log levels, and switching the "[ESP32State]" prefix off
 *   - build with -DESP32STATE_DISABLE_LOGGING and every log call, including
 *     its text, disappears from the binary
 *
 * TRY IT (Serial Monitor, 115200 baud)
 *   c crash   r restart   s sleep 3 s   - do a few of these, in any order
 *   d dump the black box: the whole history, oldest first
 *   x erase it
 */

#include <Arduino.h>
#include <ESP32State.h>
#include "BlackBox.h"

BlackBox blackBox;
uint32_t bootNo = 0;

static bool startedBy(esp_reset_reason_t reason) {
    return ESP32State::HAL::getResetReason() == reason;
}

#define NOTE(level, text) ESP32STATE_LOG(ESP32State::LogLevel::level, "#%lu " text, (unsigned long)bootNo)

void setup() {
    Serial.begin(115200);
    for (uint32_t t = millis(); !Serial && millis() - t < 2000;) delay(10);

    bootNo = blackBox.begin();
    blackBox.alsoPrintTo(&Serial);                              // remove this line for a silent field build

    ESP32State::configure(&blackBox, ESP32State::LogLevel::INFO);
    ESP32State::globalConfig.enablePrefix = false;              // every byte counts in 1 KB

    ESP32State boot(
        {
            { [] { return startedBy(ESP_RST_POWERON);   }, [] { NOTE(INFO,  "power-on"); } },
            { [] { return startedBy(ESP_RST_SW);        }, [] { NOTE(INFO,  "software restart"); } },
            { [] { return startedBy(ESP_RST_DEEPSLEEP); }, [] { NOTE(INFO,  "woke from deep sleep"); } },
            { [] { return startedBy(ESP_RST_PANIC);     }, [] { NOTE(ERROR, "CRASH (panic)"); } },
            { [] { return startedBy(ESP_RST_TASK_WDT);  }, [] { NOTE(ERROR, "CRASH (task watchdog)"); } },
            { [] { return startedBy(ESP_RST_BROWNOUT);  }, [] { NOTE(ERROR, "BROWNOUT"); } },
        },
        [] {
            ESP32STATE_LOG(ESP32State::LogLevel::WARN, "#%lu unplanned start, reason code %d",
                           (unsigned long)bootNo, (int)ESP32State::HAL::getResetReason());
        }
    );
    boot.analyze();

    Serial.println("c crash | r restart | s sleep | d dump black box | x erase");
}

void loop() {
    switch (Serial.read()) {
        case 'c': abort(); break;
        case 'r': ESP.restart(); break;
        case 's': esp_sleep_enable_timer_wakeup(3ULL * 1000000ULL); esp_deep_sleep_start(); break;
        case 'x': blackBox.erase(); Serial.println("erased"); break;
        case 'd':
            Serial.println("----- black box, oldest first -----");
            blackBox.dumpTo(Serial);
            Serial.println("----- end -----");
            break;
        default: delay(20);
    }
}
