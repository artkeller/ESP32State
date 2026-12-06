/**
 * @file    10_FieldDeviceReference.ino
 * @brief   Level 10 of 10 - the boot path of a product, start to finish.
 * @version 2.3.0
 *
 * THE SITUATION
 *   Two hundred devices in the field. Support asks: "Why did unit 0147
 *   restart eleven times last week?" Development asks: "Which firmware?"
 *   The auditor asks: "Show me what the device does after a watchdog
 *   reset." With boot logic scattered through setup(), each question costs
 *   a day - and the answers are guesses.
 *
 * WHAT THIS SHOWS - everything from levels 1 to 9, as one structure:
 *   BootCause.h   every reset reason classified once, gaps found at build time
 *   BootRecord.h  service history in NVS: starts, starts per class, fault streak
 *   BootRules.h   five rules that turn a start cause into a mission
 *   this file     setup() = classify, record, decide, report. loop() = mission.
 *
 *   Each start prints one line of JSON. Send it to your backend and the
 *   fleet answers the support question by itself.
 *
 * TRY IT (Serial Monitor, 115200 baud)
 *   c crash   r restart   s sleep 3 s   h history   x erase history
 *   Crash three times: safe mode. Let it run 15 s in normal mode: streak cleared.
 *   Jumper GPIO 4 to GND and power up: service mode.
 */

#include <Arduino.h>
#include <ESP32State.h>
#include "BootCause.h"
#include "BootRecord.h"
#include "BootRules.h"

constexpr char     FIRMWARE_VERSION[] = "1.0.0";
constexpr uint32_t HEALTHY_AFTER_MS   = 15000;

// -------------------------------------------------------------------- report

void printBootReport() {
    Serial.printf("{\"boot\":%lu,\"cause\":\"%s\",\"class\":\"%s\",\"wake\":%d,"
                  "\"fault_streak\":%lu,\"mission\":\"%s\",\"fw\":\"%s\",\"chip\":\"%s\"}\n",
                  (unsigned long)bootCtx.record.boots(), bootCtx.cause.name, nameOf(bootCtx.cause.cls),
                  (int)bootCtx.cause.wake, (unsigned long)bootCtx.record.faultStreak(),
                  nameOf(bootCtx.mission), FIRMWARE_VERSION, ESP32State::HAL::getTargetName());
}

void printHistory() {
    Serial.printf("starts: %lu\n", (unsigned long)bootCtx.record.boots());
    for (uint8_t c = 0; c < (uint8_t)StartClass::COUNT; c++) {
        Serial.printf("  %-16s %lu\n", nameOf((StartClass)c), (unsigned long)bootCtx.record.countOf((StartClass)c));
    }
}

// --------------------------------------------------------------------- setup

void setup() {
    Serial.begin(115200);
    for (uint32_t t = millis(); !Serial && millis() - t < 2000;) delay(10);
    pinMode(SERVICE_PIN, INPUT_PULLUP);
    delay(10);

    ESP32State::configure(nullptr);                 // the library stays silent; the report speaks

    bootCtx.record.begin();                         // 1. load the service history
    bootCtx.cause = readBootCause();                // 2. classify this start
    bootCtx.record.note(bootCtx.cause);             // 3. record it

    ESP32State boot(bootRules());                   // 4. decide the mission
    boot.analyze();

    printBootReport();                              // 5. one line for the fleet backend
    Serial.println("c crash | r restart | s sleep | h history | x erase history");
}

// ------------------------------------------------------------------ missions

void runNormal()   { /* measure, actuate, transmit */ }
void runDegraded() { /* measure and store only     */ }
void runSafe()     { /* wait for update or service */ }
void runService()  { /* configuration interface    */ }

void loop() {
    switch (bootCtx.mission) {
        case Mission::Normal:   runNormal();   break;
        case Mission::Degraded: runDegraded(); break;
        case Mission::Safe:     runSafe();     break;
        case Mission::Service:  runService();  break;
    }

    // A run that survives long enough proves the device is healthy again.
    if (bootCtx.mission != Mission::Safe && millis() > HEALTHY_AFTER_MS) {
        bootCtx.record.clearFaultStreak();
    }

    switch (Serial.read()) {
        case 'c': abort(); break;
        case 'r': ESP.restart(); break;
        case 's': esp_sleep_enable_timer_wakeup(3ULL * 1000000ULL); esp_deep_sleep_start(); break;
        case 'h': printHistory(); break;
        case 'x': bootCtx.record.erase(); Serial.println("history erased"); break;
        default:  delay(20);
    }
}
