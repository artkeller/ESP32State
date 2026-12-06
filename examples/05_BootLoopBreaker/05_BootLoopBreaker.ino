/**
 * @file    05_BootLoopBreaker.ino
 * @brief   Level 5 of 10 - three crashes in a row, then stop trying.
 * @version 2.3.0
 *
 * THE SITUATION
 *   A bad configuration, a dead sensor or a corrupt file makes the
 *   application crash a few seconds after every start. The device reboots,
 *   crashes, reboots - for weeks, until the battery is empty or someone
 *   drives out to it. Nothing on the device ever notices the pattern.
 *
 * WHAT THIS SHOWS
 *   - state that survives a crash: a counter in NVS (Preferences)
 *   - rule order matters: first count the crash, then judge the count
 *   - a safe mode that keeps the device reachable instead of crashing again
 *   - only a stable run clears the counter - a power cycle does not,
 *     because the bad configuration is still there afterwards
 *
 * TRY IT (Serial Monitor, 115200 baud)
 *   Just watch. The "application" below has a bug and crashes after 4 s.
 *   After the third crash the device starts in safe mode and stays up.
 *   In safe mode: f + Enter "fixes" the bug and restarts.
 */

#include <Arduino.h>
#include <ESP32State.h>
#include <Preferences.h>

constexpr uint32_t MAX_CRASHES_IN_A_ROW = 3;
constexpr uint32_t STABLE_AFTER_MS      = 15000;   // this long without a crash = healthy

Preferences store;
bool        safeMode = false;

// ------------------------------------------------------- persistent counters

uint32_t crashesInARow()             { return store.getUInt("crashes", 0); }
void     setCrashesInARow(uint32_t n) { store.putUInt("crashes", n); }
bool     bugIsFixed()                { return store.getBool("fixed", false); }

// ---------------------------------------------------------------- conditions

bool lastRunCrashed() {
    switch (ESP32State::HAL::getResetReason()) {
        case ESP_RST_PANIC:
        case ESP_RST_INT_WDT:
        case ESP_RST_TASK_WDT:
        case ESP_RST_WDT:
#if ESP32STATE_HAS_RESET_CPU_LOCKUP
        case ESP_RST_CPU_LOCKUP:
#endif
            return true;
        default:
            return false;
    }
}

bool tooManyCrashes() {
    return crashesInARow() >= MAX_CRASHES_IN_A_ROW;
}

// ------------------------------------------------------------------- actions

void countCrash() {
    setCrashesInARow(crashesInARow() + 1);
    Serial.printf("Last run crashed. Crashes in a row: %lu of %lu\n",
                  (unsigned long)crashesInARow(), (unsigned long)MAX_CRASHES_IN_A_ROW);
}

void enterSafeMode() {
    safeMode = true;
    Serial.println();
    Serial.println("SAFE MODE - the application is NOT started.");
    Serial.println("The device stays reachable for diagnosis or an update.");
    Serial.println("Type f + Enter to fix the bug and restart.");
}

// --------------------------------------------------------------------- setup

void setup() {
    Serial.begin(115200);
    for (uint32_t t = millis(); !Serial && millis() - t < 2000;) delay(10);

    store.begin("bootloop", false);

    ESP32State boot({
        //  IF                THEN            (order is part of the logic)
        { lastRunCrashed,   countCrash    },
        { tooManyCrashes,   enterSafeMode },
    });
    boot.analyze();

    if (!safeMode) {
        Serial.println("Starting application...");
    }
}

// ---------------------------------------------------------------------- loop

void buggyApplication() {
    if (!bugIsFixed() && millis() > 4000) {
        Serial.println("Application: reading sensor... null pointer!");
        Serial.flush();
        abort();                                   // the bug
    }
}

void loop() {
    if (safeMode) {
        if (Serial.read() == 'f') {
            store.putBool("fixed", true);
            setCrashesInARow(0);
            ESP.restart();
        }
        delay(20);
        return;
    }

    buggyApplication();

    static bool markedStable = false;
    if (!markedStable && millis() > STABLE_AFTER_MS) {
        markedStable = true;
        setCrashesInARow(0);
        Serial.println("Running stable - crash counter cleared.");
        Serial.println("Type b + Enter to bring the bug back.");
    }
    if (Serial.read() == 'b') {
        store.putBool("fixed", false);
        ESP.restart();
    }
    delay(20);
}
