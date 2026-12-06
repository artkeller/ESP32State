# Changelog

## 2.3.0

Aim of this release: a start that can be read afterwards. What the device decided, and why, is visible in the trace and available as a record.

### Added
* **Named rules and tables.** A rule can carry a name (`{ condition, action, "name" }`), a table too (third constructor argument). Both are optional; existing code compiles unchanged.
* **`analyze()` says what it decided.** At log level `VERBOSE` every matched rule is named in its own line, before its action runs: if the action never returns, the trace still shows which rule it was. A table without a match reports that the default handler runs.
* **`AnalysisResult::matched_mask` and `default_ran`.** The decision as a bit mask (rule n matched), independent of logging. Store it in the boot record or send it with the first message.
* `ruleCount()`, `ruleName(index)`, `tableName()`; `addCondition()` takes an optional name.

### Changed
* **`runDefaultDiagnostics()` works from a fixed table** instead of building two rule tables on the heap. Same lines, same wording, no heap, a fraction of the code size. An application as small as "hello world" can afford to say how it started.
* `getResetConditions()` and `getWakeupConditions()` return named rules (the enumerator's name).

## 2.2.1

### Fixed
* `ESP32State_Defaults.h` compiles without warnings when logging is disabled (`-DESP32STATE_DISABLE_LOGGING` with `-Wall`; two unused type aliases).

### Changed
* With logging disabled, `runDefaultDiagnostics()` builds and evaluates nothing and returns an empty result. Its rules only log; before, the tables were still built on the heap and walked. An application can leave the call in place in every build.

## 2.2.0

### Added
* **Pin wake-up on every chip that has it.** `ESP32State::HAL::armPinWakeup(pinMask, activeHigh)`, `HAL::getWakeupPins()` and `HAL::wokenByPin(gpio)`. They use EXT1 where it exists and deep-sleep GPIO wake-up otherwise (ESP32-C3 and similar).
* `ESP32STATE_HAS_GPIO_DEEPSLEEP_WAKEUP` and `ESP32STATE_HAS_PIN_WAKEUP`.
* `AnalysisResult::rejected`.
* `ESP32StateDefaults::applyPowerDownPlan()`.
* `AI-FRAMEWORK-PROMPT.md`: working instructions for AI assistants that write firmware with this library.

### Changed
* **Defined behaviour under concurrency and re-entrancy.** A second `analyze()` on an object that is already being analysed (other task, or its own action) is refused instead of running half-way. `addCondition()` during an analysis is refused and now returns `bool`. Before, both were undefined behaviour.
* **Logging:** a line is written with one `write()` call (was: up to three), so lines from different tasks no longer mix inside the library. The output stream is read once per call; a concurrent `configure(nullptr)` can no longer lead to a null dereference. The compiler now checks log arguments against the format string.
* The constructor takes the rule list by value and moves it; a temporary list is no longer copied.
* A rule without a condition counts as "not matched" instead of crashing.
* `ESP32State_Defaults.h` covers every reset reason and every wake-up cause the chip has, and reports the wake-up pins. `runDefaultDiagnostics()` uses two tables, so an unknown reset reason is reported instead of being hidden by a wake-up rule.
* Example `03_WhoWokeMe` works with the button on the ESP32-C3 as well; it no longer treats that chip as "timer only".

### Removed
* `ESP32StateConfig.h` and `variants/ESP32State_HAL.h` (deprecated include shims without content). Include `ESP32State.h`.
* `getPowerDownDomainConditions()` and `auditPowerDownDomains()`. Their guards tested enumerators with `#if defined()`, so all rules but one were never compiled, and the remaining one used a deprecated alias. They also changed the power configuration from inside conditions. Replaced by `applyPowerDownPlan()`.
* The "no ESP-IDF headers" build branch. The library is ESP32 only and now says so with `#error`.

## 2.1.0

### Examples – rewritten from scratch
The previous ten examples overlapped heavily (three NVS counters, four near-identical reset-reason lists) and several had not been migrated to the 2.0 API. They are replaced by ten graded scenarios, each with its own problem:

`01_HowDidIGetHere`, `02_BootRulesFile`, `03_WhoWokeMe`, `04_FactoryResetButton`, `05_BootLoopBreaker`, `06_BrownoutBackoff`, `07_BlackBoxRecorder`, `08_DecisionMatrix`, `09_PreflightGates`, `10_FieldDeviceReference`.

Removed with the old examples:
* raw `esp_reset_reason()` / `esp_sleep_get_wakeup_cause()` calls inside rules (now `ESP32State::HAL`)
* `#ifndef CONFIG_IDF_TARGET_ESP32` as a guard for newer reset reasons (wrong axis: these depend on the ESP-IDF version, not the chip; now `ESP32STATE_HAS_RESET_*`)
* `while (!Serial) {}` – blocks forever on native-USB boards without a host
* `#include <driver/adc.h>` (legacy driver) and hard-coded "sensor" values
* a default handler described as "completion callback" – it only runs when no rule matched

### Fixed
* `conditions/ESP32State_Defaults.h` used the include guard `ESP32STATE_CONDITIONS_H`, the same name as a header in the old example 10. Including both silently dropped one of them. The guard is now `ESP32STATE_DEFAULTS_H`.
* `library.json` listed `espidf` as a framework although the library stops with `#error` without the Arduino API; it also exported a deprecated header.

### Documentation
* README restructured: the problem and the solution first, reference material after.
* README example table now matches the folders.
* README no longer lists `ESP32-E22` (ESP-IDF has no SoC target for it) and states which targets lack Arduino core support.
* README code that did not compile (string literal concatenated with a function call) removed.
* Version badge follows the library version.
