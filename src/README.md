# ESP32State – Source Layout

| File | Purpose |
| --- | --- |
| `ESP32State.h` / `ESP32State.cpp` | The engine (`ConditionPair`, `analyze()`, `addCondition()`), the logger, and `ESP32State::HAL` |
| `variants/ESP32State_Capabilities.h` | **Generated.** `ESP32STATE_HAS_*` guards for ESP-IDF version and chip differences. Included by `ESP32State.h`; do not edit by hand |
| `conditions/ESP32State_Defaults.h` | Ready-made rules for every reset reason and wake-up cause, plus `runDefaultDiagnostics()` |
| `conditions/ESP32State_PowerDown.h` | `applyPowerDownPlan()`: applies your power-domain settings before deep sleep and reports what the chip refused |

## Smallest possible use

```cpp
#include <Arduino.h>
#include <ESP32State.h>
#include <conditions/ESP32State_Defaults.h>

void setup() {
    Serial.begin(115200);
    ESP32State::configure(&Serial, ESP32State::LogLevel::INFO);
    ESP32StateDefaults::runDefaultDiagnostics();
}

void loop() {}
```

## Notes for maintainers

* **No stubs, no dead branches.** A function that a chip cannot support is not declared for that chip (`ESP32STATE_HAS_PIN_WAKEUP`). Code that depends on it is guarded by the caller.
* **Nothing unused in the binary.** HAL functions are inline. `ESP32State::log()` is defined in the `.cpp` and is left out completely with `-DESP32STATE_DISABLE_LOGGING`.
* **Capability guards** come from the generated header, not from raw `SOC_*` or `ESP_RST_*` names. Enumerators cannot be tested with `#if defined()`; guards written that way are always false.
* **Hand-maintained capabilities** (`ESP32STATE_HAS_GPIO_DEEPSLEEP_WAKEUP`, `ESP32STATE_HAS_PIN_WAKEUP`) live in `ESP32State.h` so that regenerating the capability header cannot remove them. They should move into the generator.
* **One analysis at a time per object.** `analyze()` and `addCondition()` take an atomic flag; a second caller is refused, not queued. See the contract at the top of `ESP32State.h`.
* **EXT1 arming** uses `esp_sleep_enable_ext1_wakeup()`. ESP-IDF announces its deprecation for v6.0 in favour of `esp_sleep_enable_ext1_wakeup_io()`, which does not exist in v5.0. The switch needs a version guard from the generator.
