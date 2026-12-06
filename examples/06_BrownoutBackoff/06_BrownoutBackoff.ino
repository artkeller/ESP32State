/**
 * @file    06_BrownoutBackoff.ino
 * @brief   Level 6 of 10 - a weak battery, a radio, and the death spiral.
 * @version 2.3.0
 *
 * THE SITUATION
 *   Solar or battery node. The battery is weak after a cloudy week. The
 *   device starts, switches the radio on, the voltage dips, brownout reset.
 *   It starts again, switches the radio on... Each attempt burns the little
 *   charge that came in, so the battery never recovers. The classic "fix"
 *   is delay(5000) before restarting. It changes nothing.
 *
 * WHAT THIS SHOWS
 *   - memory that survives a reset but not a power loss (RTC_NOINIT_ATTR),
 *     validated with a magic number and a checksum before it is trusted
 *   - a brownout raises a back-off level: no radio, sleep twice as long
 *   - every quiet wake-up lowers the level again; at level 0 the radio is
 *     back. The node recovers on its own.
 *
 * TRY IT (Serial Monitor, 115200 baud)
 *   No bench supply needed: type b + Enter while the countdown runs. The
 *   sketch restarts and treats that start as a brownout. Do it three
 *   times and watch the sleep time double, then leave it alone and watch
 *   it come back.
 */

#include <Arduino.h>
#include <ESP32State.h>

constexpr uint8_t  MAX_LEVEL          = 5;
constexpr uint32_t BASE_SLEEP_SECONDS = 4;         // level 1: 8 s, level 2: 16 s, ...

// ----------------------------------------------- memory that survives a reset

struct PowerHistory {
    uint32_t magic;
    uint8_t  level;            // 0 = healthy
    uint8_t  pretendBrownout;  // demo only: set by the 'b' key
    uint16_t check;
};

RTC_NOINIT_ATTR static PowerHistory powerHistory;

constexpr uint32_t HISTORY_MAGIC = 0xB0A7C0DE;

uint16_t checksumOf(const PowerHistory& h) {
    return (uint16_t)(0x5A5A ^ (h.magic & 0xFFFF) ^ (h.magic >> 16) ^ h.level ^ (h.pretendBrownout << 8));
}

bool historyIsValid() {
    return powerHistory.magic == HISTORY_MAGIC && powerHistory.check == checksumOf(powerHistory) && powerHistory.level <= MAX_LEVEL;
}

void saveHistory() {
    powerHistory.magic = HISTORY_MAGIC;
    powerHistory.check = checksumOf(powerHistory);
}

// ---------------------------------------------------------------- conditions

// Decided once per start. Actions change the power history while the rules run;
// every rule must still see the same answer to "was this a brownout?".
bool startedByBrownout() {
    static const bool answer =
        (historyIsValid() && powerHistory.pretendBrownout) ||               // demo hook, see 'b' key
        ESP32State::HAL::getResetReason() == ESP_RST_BROWNOUT;
    return answer;
}

bool historyLost()     { return !historyIsValid(); }
bool onProbation()     { return historyIsValid() && powerHistory.level > 0 && !startedByBrownout(); }

// ------------------------------------------------------------------- actions

void startFresh() {
    powerHistory = PowerHistory{};
    saveHistory();
    Serial.println("No valid power history (power was lost) - starting at level 0.");
}

void backOff() {
    powerHistory.pretendBrownout = 0;
    if (powerHistory.level < MAX_LEVEL) powerHistory.level++;
    saveHistory();
    Serial.printf("BROWNOUT. Back-off level raised to %u.\n", powerHistory.level);
}

void recoverOneStep() {
    powerHistory.level--;
    saveHistory();
    Serial.printf("Quiet wake-up. Back-off level lowered to %u.\n", powerHistory.level);
}

// --------------------------------------------------------------------- setup

void setup() {
    Serial.begin(115200);
    for (uint32_t t = millis(); !Serial && millis() - t < 2000;) delay(10);

    ESP32State power({
        //  IF                  THEN
        { historyLost,        startFresh     },    // must come first: the rules below trust the history
        { startedByBrownout,  backOff        },
        { onProbation,        recoverOneStep },
    });
    power.analyze();

    Serial.println("Measuring (cheap, always allowed).");

    if (powerHistory.level == 0) {
        Serial.println("Radio ON  - transmitting.");
    } else {
        Serial.println("Radio OFF - the battery gets time to recover.");
    }

    const uint32_t sleepSeconds = BASE_SLEEP_SECONDS << powerHistory.level;
    Serial.printf("Sleeping %lu s. Type b + Enter now to simulate a brownout.\n", (unsigned long)sleepSeconds);

    for (uint32_t t = millis(); millis() - t < 3000;) {
        if (Serial.read() == 'b') {
            powerHistory.pretendBrownout = 1;
            saveHistory();
            ESP.restart();
        }
        delay(20);
    }

    Serial.flush();
    esp_sleep_enable_timer_wakeup((uint64_t)sleepSeconds * 1000000ULL);
    esp_deep_sleep_start();
}

void loop() {}
