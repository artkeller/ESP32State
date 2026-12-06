/**
 * @file    04_FactoryResetButton.ino
 * @brief   Level 4 of 10 - conditions are more than reset reasons.
 * @version 2.3.0
 *
 * THE SITUATION
 *   "Hold the button while powering up to restore factory settings."
 *   The usual sketch checks the pin in setup(). One day a watchdog reset
 *   happens while the button is jammed, wet or shorted - and the device
 *   wipes the customer's configuration on its own.
 *
 * WHAT THIS SHOWS
 *   A condition is any function that returns bool. Combine a pin with the
 *   start cause and the bug becomes impossible to write:
 *       button held AND power was just applied  ->  factory reset
 *       button held AND any other start         ->  refuse, report
 *
 * TRY IT (Serial Monitor, 115200 baud)
 *   Wiring: a jumper wire from GPIO 4 to GND is the "button".
 *   1. Start normally: the boot counter in NVS goes up on each start.
 *   2. Jumper in place, then power the board: factory reset, counting starts again at 1.
 *   3. Jumper in place, type r + Enter (software restart): refused.
 */

#include <Arduino.h>
#include <ESP32State.h>
#include <Preferences.h>

constexpr uint8_t  BUTTON_PIN = 4;        // active low, internal pull-up
constexpr uint32_t HOLD_MS    = 3000;     // must stay pressed this long

Preferences config;

// ---------------------------------------------------------------- conditions

bool buttonHeld() {
    return digitalRead(BUTTON_PIN) == LOW;
}

bool powerJustApplied() {
    return ESP32State::HAL::getResetReason() == ESP_RST_POWERON;
}

bool resetRequested()   { return buttonHeld() &&  powerJustApplied(); }
bool buttonSuspicious() { return buttonHeld() && !powerJustApplied(); }

// ------------------------------------------------------------------- actions

void factoryReset() {
    Serial.println("Button held at power-up. Keep holding for 3 s to confirm...");
    for (uint32_t t = millis(); millis() - t < HOLD_MS;) {
        if (!buttonHeld()) {
            Serial.println("Released too early - nothing changed.");
            return;
        }
        delay(20);
    }
    config.clear();
    Serial.println("FACTORY RESET done. Configuration erased.");
}

void refuseReset() {
    Serial.println("Button reads 'held', but this is not a power-up.");
    Serial.println("Refusing factory reset - check the button for a short or moisture.");
}

void countBoot() {
    const uint32_t boots = config.getUInt("boots", 0) + 1;
    config.putUInt("boots", boots);
    Serial.printf("Configuration intact. This is start #%lu.\n", (unsigned long)boots);
}

// --------------------------------------------------------------------- setup

void setup() {
    Serial.begin(115200);
    for (uint32_t t = millis(); !Serial && millis() - t < 2000;) delay(10);

    pinMode(BUTTON_PIN, INPUT_PULLUP);
    delay(10);                                     // let the pull-up settle
    config.begin("demo-config", false);

    ESP32State boot({
        //  IF                 THEN
        { resetRequested,    factoryReset },
        { buttonSuspicious,  refuseReset  },
        { [] { return true; }, countBoot  },       // rules run in order: count after a possible reset
    });
    boot.analyze();

    Serial.println("Type r + Enter to restart by software.");
}

void loop() {
    if (Serial.read() == 'r') ESP.restart();
    delay(20);
}
