/**
 * @file    09_PreflightGates.ino
 * @brief   Level 9 of 10 - the world changed while you were asleep.
 * @version 2.3.0
 *
 * THE SITUATION
 *   A field device wakes up and carries on where it left off: measure,
 *   switch the valve, transmit. But during the sleep the battery sagged,
 *   the enclosure heated up in the sun, or the last run ended in a crash.
 *   The usual sketch checks none of that - or all of it, in one long
 *   if/else chain where a new check silently disables an old one.
 *
 * WHAT THIS SHOWS
 *   - several small analyzers ("gates") instead of one big rule set
 *   - the default handler as the "all clear" of a gate
 *   - AnalysisResult.matched as the number of findings
 *   - addCondition(): a rule is only added if the hardware for it exists
 *   - clearances can only be withdrawn, never granted back. Whatever the
 *     order of the rules, the result can only get more careful.
 *
 * TRY IT (Serial Monitor, 115200 baud)
 *   Start it: all gates clear, full mission, repeat every 10 s.
 *   Then set MAX_CHIP_TEMP_C to 20 and flash again: the valve stays shut.
 *   If you have a battery divider on an ADC pin, set BATTERY_SENSE_PIN.
 */

#include <Arduino.h>
#include <ESP32State.h>

// --- Board specific. -1 = not fitted, the matching rule is never added. ------
constexpr int   BATTERY_SENSE_PIN   = -1;      // ADC pin behind a 1:2 divider
constexpr float BATTERY_DIVIDER     = 2.0f;
constexpr float MIN_BATTERY_VOLTS   = 3.40f;
constexpr float MIN_CHIP_TEMP_C     = -10.0f;
constexpr float MAX_CHIP_TEMP_C     = 70.0f;

// --- What the mission may do. Starts permissive, only ever gets stricter. ----
struct Clearance {
    bool measure  = true;
    bool actuate  = true;     // valve, relay, motor
    bool transmit = true;
} clearance;

void withdraw(bool& permission, const char* what, const char* why) {
    permission = false;
    Serial.printf("   finding: %s -> no %s\n", why, what);
}

// ---------------------------------------------------------------- conditions

bool lastRunCrashed() {
    const esp_reset_reason_t r = ESP32State::HAL::getResetReason();
    return r == ESP_RST_PANIC || r == ESP_RST_INT_WDT || r == ESP_RST_TASK_WDT || r == ESP_RST_WDT;
}

bool lastRunBrownedOut() {
    return ESP32State::HAL::getResetReason() == ESP_RST_BROWNOUT;
}

float chipTemperature() {
    static const float celsius = temperatureRead();     // one reading per start
    return celsius;
}

bool tooHot()  { return !isnan(chipTemperature()) && chipTemperature() > MAX_CHIP_TEMP_C; }
bool tooCold() { return !isnan(chipTemperature()) && chipTemperature() < MIN_CHIP_TEMP_C; }

float batteryVolts() {
    static const float volts = analogReadMilliVolts((uint8_t)BATTERY_SENSE_PIN) / 1000.0f * BATTERY_DIVIDER;
    return volts;
}

bool batteryLow() { return batteryVolts() < MIN_BATTERY_VOLTS; }

// --------------------------------------------------------------------- gates

size_t runGate(const char* name, ESP32State& gate) {
    Serial.printf("Gate '%s'\n", name);
    const ESP32State::AnalysisResult result = gate.analyze();
    return result.matched;
}

void allClear() { Serial.println("   clear"); }

void setup() {
    Serial.begin(115200);
    for (uint32_t t = millis(); !Serial && millis() - t < 2000;) delay(10);

    // Gate 1: how did the last run end?
    ESP32State history({
        { lastRunCrashed,    [] { withdraw(clearance.actuate,  "actuators", "last run crashed");    } },
        { lastRunBrownedOut, [] { withdraw(clearance.transmit, "radio",     "last run browned out"); } },
    }, allClear);

    // Gate 2: what is the world like right now?
    ESP32State environment({
        { tooHot,  [] { withdraw(clearance.actuate, "actuators",   "chip too hot");  } },
        { tooCold, [] { withdraw(clearance.measure, "measurement", "chip too cold"); } },
    }, allClear);

    if (BATTERY_SENSE_PIN >= 0) {                                   // only if the board has it
        environment.addCondition(batteryLow, [] {
            withdraw(clearance.transmit, "radio",     "battery low");
            withdraw(clearance.actuate,  "actuators", "battery low");
        });
    }

    const size_t findings = runGate("history", history) + runGate("environment", environment);

    // The mission itself knows nothing about reset reasons or sensors.
    Serial.printf("Mission with %u finding(s), chip at %.1f C:\n", (unsigned)findings, chipTemperature());
    Serial.println(clearance.measure  ? "   measure"       : "   (measurement skipped)");
    Serial.println(clearance.actuate  ? "   switch valve"  : "   (valve stays as it is)");
    Serial.println(clearance.transmit ? "   transmit"      : "   (stored for later)");

    Serial.println("Sleeping 10 s.\n");
    Serial.flush();
    esp_sleep_enable_timer_wakeup(10ULL * 1000000ULL);
    esp_deep_sleep_start();
}

void loop() {}
