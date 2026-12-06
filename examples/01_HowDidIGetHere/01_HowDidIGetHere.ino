/**
 * @file    01_HowDidIGetHere.ino
 * @brief   Level 1 of 10 - the first question every firmware has to answer.
 * @version 2.3.0
 *
 * THE SITUATION
 *   setup() runs after power-on, after ESP.restart(), after deep sleep and
 *   after a crash. It looks the same every time. It is not.
 *
 * WHAT THIS SHOWS
 *   A rule is a pair: IF (condition) THEN (action).
 *   Every rule whose condition is true runs. If none is true, the default
 *   handler runs. That is the whole engine.
 *
 * TRY IT (Serial Monitor, 115200 baud)
 *   r + Enter   restart by software
 *   s + Enter   deep sleep for 3 seconds
 *   c + Enter   crash on purpose
 *   ...and unplug the board once. Read the first line after each start.
 */

#include <Arduino.h>
#include <ESP32State.h>

static bool startedBy(esp_reset_reason_t reason) {
    return ESP32State::HAL::getResetReason() == reason;
}

void setup() {
    Serial.begin(115200);
    for (uint32_t t = millis(); !Serial && millis() - t < 2000;) delay(10);  // never wait forever

    ESP32State boot(
        {
            //  IF                                        THEN
            { [] { return startedBy(ESP_RST_POWERON);   }, [] { Serial.println("Power was just applied."); } },
            { [] { return startedBy(ESP_RST_SW);        }, [] { Serial.println("Somebody called ESP.restart()."); } },
            { [] { return startedBy(ESP_RST_DEEPSLEEP); }, [] { Serial.println("Good morning - I was in deep sleep."); } },
            { [] { return startedBy(ESP_RST_PANIC);     }, [] { Serial.println("I crashed. Let's not pretend nothing happened."); } },
        },
        [] { Serial.println("Started for a reason nobody wrote a rule for."); }   // default handler
    );

    boot.analyze();

    Serial.println("Type r (restart), s (sleep) or c (crash).");
}

void loop() {
    switch (Serial.read()) {
        case 'r': ESP.restart(); break;
        case 's': esp_sleep_enable_timer_wakeup(3ULL * 1000000ULL); esp_deep_sleep_start(); break;
        case 'c': abort(); break;
        default:  delay(20);
    }
}
