/**
 * @file    03_WhoWokeMe.ino
 * @brief   Level 3 of 10 - timer or button? Wake-up causes without chip #ifs.
 * @version 2.3.0
 *
 * THE SITUATION
 *   A battery doorbell. It sleeps, wakes on a button press ("ding dong")
 *   and every 20 s on a timer ("still alive"). The usual sketch treats both
 *   the same and rings on every heartbeat - or it works on the ESP32 and
 *   stops compiling the day the board is replaced by a C3.
 *
 * WHAT THIS SHOWS
 *   - reset reason and wake-up cause are two different questions
 *   - ESP32State::HAL arms the pin wake-up and tells which pin woke the
 *     chip - with EXT1 or deep-sleep GPIO wake-up, whatever the chip has
 *   - this file and WakeRules.h compile unchanged for ESP32, S2, S3, C3, C6
 *
 * TRY IT (Serial Monitor, 115200 baud)
 *   Wire a button between GPIO 4 and 3V3 and a 10 k resistor from GPIO 4 to
 *   GND. Wait for a heartbeat, then press.
 */

#include <Arduino.h>
#include <ESP32State.h>
#include "WakeRules.h"

void setup() {
    Serial.begin(115200);
    for (uint32_t t = millis(); !Serial && millis() - t < 2000;) delay(10);

    ESP32State wake(wakeRules(), [] { Serial.println("woke up, but not by timer or button"); });
    wake.analyze();

    sleepUntilSomethingHappens();
}

void loop() {}
