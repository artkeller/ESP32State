/**
 * @file    08_DecisionMatrix.ino
 * @brief   Level 8 of 10 - test every start cause without provoking one.
 * @version 2.3.0
 *
 * THE SITUATION
 *   "What does the device do after a brownout?" With boot logic inside
 *   setup(), the honest answer is: build a test rig, pull the supply down,
 *   and hope the scope triggers. So nobody tests it. The same goes for the
 *   RTC watchdog, a JTAG reset, a wake-up by the wrong source...
 *
 * WHAT THIS SHOWS
 *   Rules are data. So the device can run its own rules against every start
 *   cause this chip knows - as a dry run, in a few milliseconds, on the
 *   desk - and print the result:
 *     - which rule answers which start cause
 *     - start causes NO rule answers (gaps)
 *     - start causes several rules answer (intended? then it is documented)
 *   Paste the matrix into the design review. Re-run it after every change.
 *
 * TRY IT (Serial Monitor, 115200 baud)
 *   Just start it. Then add a rule for "WDT (other watchdog)" in Rules.h
 *   and watch the gap close.
 */

#include <Arduino.h>
#include <ESP32State.h>
#include "BootSource.h"
#include "Rules.h"
#include "StartCatalog.h"

/// Runs the product rules against one injected start. Actions are replaced
/// by a recorder, so nothing happens - we only learn which rules would fire.
std::vector<const char*> dryRun(bootsource::Start start, bool& defaultHandlerRan) {
    std::vector<const char*> fired;
    defaultHandlerRan = false;

    ESP32State probe({}, [&] { defaultHandlerRan = true; });
    for (const NamedRule& rule : productRules()) {
        const char* name = rule.name;
        probe.addCondition(rule.when, [&fired, name] { fired.push_back(name); });
    }

    bootsource::inject(start);
    probe.analyze();
    bootsource::useHardware();
    return fired;
}

void printDecisionMatrix() {
    size_t gaps = 0, shared = 0;

    Serial.println();
    Serial.printf("BOOT DECISION MATRIX - %s\n", ESP32State::HAL::getTargetName());
    Serial.println("start cause            | rules that answer");
    Serial.println("-----------------------+------------------------------------");

    for (const CatalogEntry& entry : startCatalog()) {
        bool unanswered = false;
        const std::vector<const char*> fired = dryRun(entry.start, unanswered);

        Serial.printf("%-22s | ", entry.name);
        if (unanswered) {
            Serial.print("-- no rule --  (default handler)");
            gaps++;
        }
        for (size_t i = 0; i < fired.size(); i++) {
            Serial.printf("%s%s", i ? " + " : "", fired[i]);
        }
        if (fired.size() > 1) shared++;
        Serial.println();
    }

    Serial.println("-----------------------+------------------------------------");
    Serial.printf("%u start causes without a rule, %u answered by more than one rule.\n\n",
                  (unsigned)gaps, (unsigned)shared);
}

void setup() {
    Serial.begin(115200);
    for (uint32_t t = millis(); !Serial && millis() - t < 2000;) delay(10);

    printDecisionMatrix();

    // And now for real: the very same rules, against the actual hardware.
    std::vector<ESP32State::ConditionPair> pairs;
    for (const NamedRule& rule : productRules()) {
        pairs.push_back({ rule.when, rule.then });
    }
    Serial.println("This start, for real:");
    ESP32State boot(pairs, [] { Serial.println("-> no rule for this start: default handler"); });
    boot.analyze();
}

void loop() {
    delay(1000);
}
