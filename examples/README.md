# ESP32State – Examples

Ten sketches, ordered from "first contact" to "boot path of a product". Each one starts from a situation that goes wrong with hand-written boot logic in `setup()`, and solves it with a few rules.

Every sketch explains itself in its header: **the situation**, **what it shows**, **how to try it**.

## The ten levels

| Level | Example | The situation | Library features | You need |
| --- | --- | --- | --- | --- |
| 1 | [01_HowDidIGetHere](./01_HowDidIGetHere/) | `setup()` cannot tell power-on, restart, sleep and crash apart | rules, default handler, `HAL::getResetReason()` | board |
| 2 | [02_BootRulesFile](./02_BootRulesFile/) | Sensor node calibrates on every wake-up – or never again after a power cut | rules in their own file, named conditions and actions | board |
| 3 | [03_WhoWokeMe](./03_WhoWokeMe/) | Doorbell cannot tell button from heartbeat timer; sketch breaks on the next chip | `HAL::getWakeupCause()`, `HAL::armPinWakeup()`, `HAL::wokenByPin()`, `ESP32STATE_HAS_PIN_WAKEUP` | board, push button, 10 k resistor |
| 4 | [04_FactoryResetButton](./04_FactoryResetButton/) | Jammed button plus watchdog reset wipes the configuration | combined conditions, rule order | board, jumper wire |
| 5 | [05_BootLoopBreaker](./05_BootLoopBreaker/) | Endless crash loop in the field | state in NVS, order-dependent rules, safe mode | board |
| 6 | [06_BrownoutBackoff](./06_BrownoutBackoff/) | Weak battery, radio on, brownout, repeat | validated `RTC_NOINIT_ATTR` memory, self-healing back-off | board |
| 7 | [07_BlackBoxRecorder](./07_BlackBoxRecorder/) | The crash happened when no serial cable was attached | `configure()` with a custom `Print` target, log levels, prefix, `ESP32STATE_DISABLE_LOGGING` | board |
| 8 | [08_DecisionMatrix](./08_DecisionMatrix/) | Boot paths that nobody can provoke are never tested | dry run with injected start causes, `addCondition()`, default handler as gap detector | board |
| 9 | [09_PreflightGates](./09_PreflightGates/) | The environment changed during sleep | several analyzers, default handler as "all clear", optional rules via `addCondition()` | board |
| 10 | [10_FieldDeviceReference](./10_FieldDeviceReference/) | Support, development and audit ask why devices restart | everything above as one structure, version-guarded classification of all reset reasons | board |

## Suggested path

* **Ten minutes:** 1, then 2. You have seen the whole idea.
* **Battery devices:** 3, 6, 9.
* **Devices that must not brick themselves:** 4, 5.
* **Maintenance, test and audit:** 7, 8, 10.

## Running an example

**Arduino IDE** – **File → Examples → ESP32State**, pick a level, select your board, open the Serial Monitor at **115200 baud**.

**PlatformIO** – copy the example folder's files into `src/` of a project that has `ESP32State` in `lib_deps`.

Where an example reads a key ("type `c` + Enter"), set the Serial Monitor to send a line ending or just press Enter after the letter.

## Conventions used in all examples

* Chip access goes through `ESP32State::HAL`, never through raw ESP-IDF calls in a rule.
* Chip and ESP-IDF differences are guarded with the generated `ESP32STATE_HAS_*` macros only.
* No sketch waits for the serial port forever. A field device without a USB host must still start.
* Conditions read state and change nothing. Actions do one thing.
* Pin numbers and thresholds are constants at the top of the file that uses them.
