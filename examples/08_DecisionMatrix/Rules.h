/**
 * @file    Rules.h
 * @brief   The product's boot rules - written the way a team would write them.
 * @version 2.3.0
 *
 * They look complete. Run the sketch to find out.
 */

#ifndef RULES_H
#define RULES_H

#include <Arduino.h>
#include <ESP32State.h>
#include "BootSource.h"

struct NamedRule {
    const char*           name;
    ESP32State::Condition when;
    ESP32State::Callback  then;
};

inline bool resetIs(esp_reset_reason_t r) { return bootsource::reset() == r; }
inline bool wakeIs(esp_sleep_source_t w)  { return bootsource::reset() == ESP_RST_DEEPSLEEP && bootsource::wake() == w; }

inline const std::vector<NamedRule>& productRules() {
    static const std::vector<NamedRule> rules = {
        { "cold-start",
          [] { return resetIs(ESP_RST_POWERON); },
          [] { Serial.println("-> full initialisation and self-test"); } },

        { "resume-measuring",
          [] { return wakeIs(ESP_SLEEP_WAKEUP_TIMER); },
          [] { Serial.println("-> take a reading, go back to sleep"); } },

        { "alarm-input",
          [] { return wakeIs(ESP_SLEEP_WAKEUP_EXT0) || wakeIs(ESP_SLEEP_WAKEUP_EXT1); },
          [] { Serial.println("-> alarm contact triggered, report now"); } },

        { "crash-recovery",
          [] { return resetIs(ESP_RST_PANIC) || resetIs(ESP_RST_INT_WDT) || resetIs(ESP_RST_TASK_WDT); },
          [] { Serial.println("-> safe state, keep outputs off"); } },

        { "watchdog-report",
          [] { return resetIs(ESP_RST_INT_WDT) || resetIs(ESP_RST_TASK_WDT); },
          [] { Serial.println("-> count watchdog event for the service report"); } },

        { "power-warning",
          [] { return resetIs(ESP_RST_BROWNOUT); },
          [] { Serial.println("-> radio off, battery warning"); } },

        { "after-update",
          [] { return resetIs(ESP_RST_SW); },
          [] { Serial.println("-> verify the new firmware, then continue"); } },
    };
    return rules;
}

#endif // RULES_H
