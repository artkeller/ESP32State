# ESP32State

[![CRA Status](https://img.shields.io/badge/CRA-Exempt%20(pure%20OSS)-informational)](./CRA-EXEMPTION.md)
[![License](https://img.shields.io/badge/License-MIT-blue?style=flat-square)](./LICENSE)
[![Version](https://img.shields.io/badge/Version-2.3.0-brightgreen?style=flat-square)](./README.md)
[![Status](https://img.shields.io/badge/Status-In%20Progress-orange?style=flat-square)](https://github.com/artkeller/ESP32State)

![](assets/social/d5befd26-6023-4565-adab-ef1f0197d0db-2.jpg)

**Every ESP32 firmware has to answer one question first: _how did I get here?_**

Cold boot. Deep-sleep timer. Brownout. Watchdog. Panic. Same `setup()`, completely different situations.

## You know this code

```cpp
RTC_DATA_ATTR int bootCount = 0;
bool wasCrash = false;                          // lost again on the next reset

void setup() {
    Serial.begin(115200);
    bootCount++;

    esp_reset_reason_t       r = esp_reset_reason();
    esp_sleep_wakeup_cause_t w = esp_sleep_get_wakeup_cause();

    if (r == ESP_RST_POWERON || r == ESP_RST_EXT) {
        initSensors();
        calibrate();
    } else if (r == ESP_RST_DEEPSLEEP) {
        if (w == ESP_SLEEP_WAKEUP_TIMER) {
            initSensors();                      // copy of the block above
        }
#if !defined(CONFIG_IDF_TARGET_ESP32C3)         // added when the C3 board arrived
        else if (w == ESP_SLEEP_WAKEUP_EXT0) {
            handleButton();
        }
#endif
        // GPIO? touch? ULP? -> falls through, silently
    } else if (r == ESP_RST_BROWNOUT) {
        delay(5000);                            // "let the battery recover"
        ESP.restart();                          // battery still low -> boot loop
    } else if (r == ESP_RST_PANIC || r == ESP_RST_TASK_WDT) {
        wasCrash = true;
        Serial.println("crash?!");              // nobody is listening in the field
    }
    // ESP_RST_INT_WDT, ESP_RST_WDT, ESP_RST_SW, ESP_RST_SDIO, ... : undefined

    connectWiFi();                              // runs in EVERY case - also after a crash
    sendData();
}
```

It works on the bench. It is also in every project, slightly different each time, and nobody can answer these questions without reading all of it:

* **What happens after a watchdog reset?** – Scroll and trace.
* **What happens on a start cause nobody thought of?** – It runs the normal path.
* **Does it behave the same on the next chip variant?** – Depends on the `#if`s.
* **Who reviewed the boot logic, and against which version?** – It is not a component. It has no version. It appears in no SBOM.

That was acceptable for a hobby sketch. For a product that has to demonstrate robust, auditable start-up behaviour – CRA, SBOM, security review – it is no longer state of the art.

## The same boot, with ESP32State

**`BootRules.h`** – the whole start-up behaviour, one line per case:

```cpp
#include <ESP32State.h>

inline std::vector<ESP32State::ConditionPair> bootRules() {
    return {
        //  IF              THEN
        { isColdBoot,     onColdBoot    },   // init + calibrate
        { isTimerWakeup,  onTimerWakeup },   // measure, send, back to sleep
        { isBrownout,     onBrownout    },   // no radio, count in NVS, back off
        { isCrash,        onCrash       },   // panic room: log to NVS, safe mode
    };
}
```

**`main.ino`**

```cpp
#include "BootRules.h"

void setup() {
    Serial.begin(115200);

    ESP32State boot(bootRules(), onUnknownStart);   // nothing matched -> explicit, never silent
    boot.analyze();
}
```

Each condition is a small named function that reads state and changes nothing:

```cpp
inline bool isCrash() {
    auto r = ESP32State::HAL::getResetReason();
    return r == ESP_RST_PANIC || r == ESP_RST_INT_WDT
        || r == ESP_RST_TASK_WDT || r == ESP_RST_WDT;
}
```

## What changes for the person who maintains it

| | Hand-rolled `setup()` | ESP32State |
| --- | --- | --- |
| **Where is the boot logic?** | Spread over `setup()`, mixed with application code | One table, one file |
| **Unknown start cause** | Falls through into the normal path | Explicit default handler |
| **New chip variant** | More `#if` in application code | Capability layer, resolved at compile time |
| **Review / audit** | Read and trace every branch | Read the table: condition → action |
| **Test** | Provoke a real brownout | Call the condition and the action separately |
| **Supply chain** | Anonymous copy-paste, no version | Named, versioned dependency – shows up in your SBOM |

No hidden state machine, no magic: every condition that is true runs its action, in the order you wrote them. If none is true, the default handler runs. That is the entire engine.

> `ESP32State` is a building block for robust boot-state handling. It is not itself a CRA conformity artifact – see [CRA-EXEMPTION.md](./CRA-EXEMPTION.md).

---

## Background

ESP-IDF provides two raw enum functions for this (`esp_reset_reason()`, `esp_sleep_get_wakeup_cause()`) – interpreting what follows from them for the application is left entirely to the developer, and in practice is almost always rewritten as a copy-pasted `switch`/`case` block per project (see the countless one-off examples in Espressif's own `arduino-esp32` documentation and across the community). A chip-agnostic, declarative library that systematizes this is not one I'm aware of, despite looking. `ESP32State` closes this gap: a side-effect-free check matrix that registers restart and wakeup causes, as well as critical hardware conditions, explicitly, transparently, and auditably.

### Why this is particularly safety-relevant with deep sleep

This topic comes up predominantly in the context of deep-sleep applications – battery-powered sensor nodes, self-contained field devices, industrial IoT endpoints – and that's no coincidence: **the operating environment can change during the sleep cycle without the firmware knowing about it.** Battery voltage may have dropped below the brownout threshold and recovered, temperature may have gone outside specified operating limits, a sensor may have physically come loose, RTC memory may have been corrupted by a voltage dip. A device that blindly resumes at `setup()` after waking, as if nothing happened, skips exactly the checks that would be needed in a changed environment before measuring, transmitting, or actuating as usual again.

**This makes robust boot-state handling a matter of operational safety, not convenience** – and this is where the actual connection to product regulation lies: the Cyber Resilience Act's essential requirements (Annex I) call for, among other things, products with digital elements to be designed to provide an appropriate level of protection regarding availability and resilience against operational disruptions. Similar robustness expectations show up in adjacent regulatory frameworks too (general product safety, sector-specific safety standards). `ESP32State` itself – as laid out in [CRA-EXEMPTION.md](./CRA-EXEMPTION.md) – is, as an unpaid open-source project by a private individual, not directly covered by the CRA and makes no conformity claim. The connection is a different one: anyone building a product that must satisfy such requirements needs robust, auditable boot-state logic as a building block anyway – `ESP32State` provides exactly that building block, without itself being a compliance artifact.

* **Normal deep sleep?** → Send readings and go straight back to sleep.
* **Power failure (power-on / brownout)?** → Recalibrate peripherals, check RTC RAM.
* **Critical crash (watchdog / panic)?** → Switch to the safe emergency mode (*panic room*), log the error to NVS, and prepare for re-flashing.

Instead of writing unreadable `if-else` nesting over Espressif's C registers, `ESP32State` wraps this evaluation into clean, declarative **ConditionPairs** (condition + action).

---

## And then you can do this

Because the rules are data, the device can run them against **every** start cause it knows – as a dry run, on the desk, in milliseconds. This is the output of [`08_DecisionMatrix`](examples/08_DecisionMatrix) (shortened), for a rule set that looked complete:

```text
BOOT DECISION MATRIX - ESP32-S3
start cause            | rules that answer
-----------------------+------------------------------------
POWERON                | cold-start
EXT (reset pin)        | -- no rule --  (default handler)
SW (restart)           | after-update
PANIC                  | crash-recovery
INT_WDT                | crash-recovery + watchdog-report
TASK_WDT               | crash-recovery + watchdog-report
WDT (other watchdog)   | -- no rule --  (default handler)
BROWNOUT               | power-warning
...
DEEPSLEEP + TIMER      | resume-measuring
DEEPSLEEP + EXT0       | alarm-input
DEEPSLEEP + GPIO       | -- no rule --  (default handler)
-----------------------+------------------------------------
12 start causes without a rule, 2 answered by more than one rule.
```

Nobody pulled a supply rail down for this. Try getting that table out of an `if`/`else` chain.

---

## Ten examples, ten real situations

Each one starts with a problem you have probably shipped, and gets one step more professional. Details in [`examples/README.md`](examples/README.md).

| Level | Example | The situation | What you learn |
| --- | --- | --- | --- |
| 1 | [`01_HowDidIGetHere`](examples/01_HowDidIGetHere) | `setup()` looks the same after power-on, restart, sleep and crash | Rule = condition + action, default handler |
| 2 | [`02_BootRulesFile`](examples/02_BootRulesFile) | Sensor node calibrates on every wake-up – or never again | Named conditions and actions, one table, three-line `setup()` |
| 3 | [`03_WhoWokeMe`](examples/03_WhoWokeMe) | Doorbell rings on its own heartbeat; stops compiling on the next chip | Wake-up causes, pin wake-up on every chip that has it |
| 4 | [`04_FactoryResetButton`](examples/04_FactoryResetButton) | Jammed button + watchdog reset = customer configuration wiped | Combined conditions, rule order |
| 5 | [`05_BootLoopBreaker`](examples/05_BootLoopBreaker) | Device crash-loops for weeks until the battery is empty | Counter in NVS, safe mode |
| 6 | [`06_BrownoutBackoff`](examples/06_BrownoutBackoff) | Weak battery, radio on, brownout, repeat | Validated RTC memory, self-healing back-off |
| 7 | [`07_BlackBoxRecorder`](examples/07_BlackBoxRecorder) | "It restarts sometimes" – and nobody was watching | Custom log target, log levels, logging compiled out |
| 8 | [`08_DecisionMatrix`](examples/08_DecisionMatrix) | Nobody tests the brownout path because nobody can provoke it | Dry run over all start causes, gap and overlap report |
| 9 | [`09_PreflightGates`](examples/09_PreflightGates) | The world changed during sleep; the firmware carries on regardless | Several analyzers as gates, `addCondition()`, result evaluation |
| 10 | [`10_FieldDeviceReference`](examples/10_FieldDeviceReference) | "Why did unit 0147 restart eleven times last week?" | Complete product boot path: classify, record, decide, report |

Most examples need nothing but a board and the Serial Monitor: you trigger restarts, sleep, crashes and even a brownout from the keyboard. Examples 3 and 4 want a push button or a jumper wire.

---

## Working with an AI assistant?

Give it [`AI-FRAMEWORK-PROMPT.md`](./AI-FRAMEWORK-PROMPT.md) before it writes the first line. The file tells any assistant how boot handling is done with this library and in which order to work: understand the device, show the start tables, choose patterns, write the boot path – and only then the application.

---

## Installation

**Arduino IDE** – download the repository as `.zip`, then **Sketch → Include Library → Add .ZIP Library...**

**PlatformIO** – in `platformio.ini`:

```ini
lib_deps =
    ESP32State
```

Requires the Arduino core for ESP32 (`arduino-esp32`), including the "Arduino as an ESP-IDF component" build. Pure ESP-IDF without the Arduino component is not supported yet.

---

## The API in one minute

```cpp
#include <ESP32State.h>

ESP32State boot(rules, defaultHandler, "boot");  // rules: std::vector<ESP32State::ConditionPair>; table name optional
bool ok = boot.addCondition(condition, action, "name");   // optional: add a rule at run time
ESP32State::AnalysisResult r = boot.analyze();   // r.matched, r.unmatched, r.total_evaluated, r.rejected,
                                                 // r.matched_mask, r.default_ran
```

A rule is `{ condition, action }` or `{ condition, action, "name" }`.

* **Condition** – any `bool()` function or lambda. A reset reason, a wake-up cause, a pin, a counter, a voltage, or a combination.
* **Action** – any `void()` function or lambda.
* **`analyze()`** – evaluates the rules in the order given. Every rule whose condition is true runs its action. If none is true, the default handler runs. No rule can hide a later one: a protective rule further down always gets its turn.

**What did it decide?** Two answers, both from the library:

```text
[ESP32State] Reset: BROWNOUT.
[ESP32State] boot: rule 5 'startedByBrownout' matched
[ESP32State] energy: rule 2 'battReducedOrUnknown' matched
```

* **The trace.** At log level `VERBOSE` every matched rule is named in its own line, *before* its action runs. If the action never returns, the trace still shows which rule it was.
* **The record.** `r.matched_mask` has bit *n* set when rule *n* matched – independent of logging. Store it in your boot record or send it with the first message, and the decision of every start can be read afterwards.

**Rules from outside.** `addCondition()` works at run time, so a device can receive a new check without new firmware. Build such rules from a closed list of facts and actions that your firmware defines – a loaded line selects and compares, it brings no code. Let loaded rules only *withdraw* clearances, and check where they come from before you store them.

**Chip access** through `ESP32State::HAL`:

```cpp
ESP32State::HAL::getResetReason();               // why did the chip start?
ESP32State::HAL::getWakeupCause();               // what ended the sleep?
ESP32State::HAL::getTargetName();                // "ESP32-C3", ...

ESP32State::HAL::armPinWakeup(1ULL << 4, true);  // before sleeping: wake when GPIO 4 is high
ESP32State::HAL::wokenByPin(4);                  // after waking: was it GPIO 4?
ESP32State::HAL::getWakeupPins();                // all pins that were active, as a bit mask
```

**Logging** is optional and goes to any `Print` target:

```cpp
ESP32State::configure(&Serial, ESP32State::LogLevel::INFO);   // or a file, a ring buffer, ...
ESP32State::configure(nullptr);                               // silent
ESP32STATE_LOG(ESP32State::LogLevel::WARN, "battery at %d mV", mv);
```

The compiler checks the arguments against the format string. A line holds up to 127 characters of text and reaches the target in one `write()` call. Build with `-DESP32STATE_DISABLE_LOGGING` and every `ESP32STATE_LOG` call, including its format string, is removed from the binary.

**Ready-made rules** live in `src/conditions/`:

```cpp
#include <conditions/ESP32State_Defaults.h>
ESP32StateDefaults::runDefaultDiagnostics();     // logs reset reason and, after deep sleep, the wake-up cause and pins.
                                                 // Fixed table, no heap; the same wording on every device.

#include <conditions/ESP32State_PowerDown.h>
ESP32StateDefaults::applyPowerDownPlan({         // your plan; the result counts what the chip refused
    { ESP_PD_DOMAIN_XTAL, ESP_PD_OPTION_OFF, "XTAL" },
});
```

---

## Tasks, re-entrancy, interrupts

| Situation | What happens |
| --- | --- |
| Different `ESP32State` objects in different tasks | Independent. No shared state apart from the logging configuration. |
| `analyze()` on an object that is already being analysed – from another task, or from one of its own actions | Refused: nothing runs, the result has `rejected == true`. Never a half-evaluated table. |
| `addCondition()` on an object that is being analysed | Refused: returns `false`, the rule is not added. |
| `ESP32State::HAL` functions | Read only. Safe from any task. |
| Logging from several tasks | Each line is one `write()` call, so lines do not mix inside the library. Whether the target itself is task-safe is the target's business. |
| `configure()` while other tasks log | Do it before those tasks start. |
| Interrupt handlers | Never call the library from an ISR. |

Your conditions and actions run in the task that called `analyze()`. What they touch is yours to protect.

---

## Chip and ESP-IDF differences

Not every chip can wake up the same way, and not every ESP-IDF version knows the same reset reasons. The library gives you one verified macro per difference:

```cpp
#if ESP32STATE_HAS_PIN_WAKEUP                    // chip: can be woken from deep sleep by a pin
        { wokenByButton, ringTheBell },
#endif

#if ESP32STATE_HAS_RESET_CPU_LOCKUP              // ESP-IDF: enumerator exists (v5.3+)
        case ESP_RST_CPU_LOCKUP:
#endif
```

A rule for something the chip or the toolchain does not have is not compiled.

**Pin wake-up is one call on every chip that has it.** Most chips use EXT1; chips without it, such as the ESP32-C3, use deep-sleep GPIO wake-up. `HAL::armPinWakeup()` and `HAL::wokenByPin()` pick the right one. Where neither exists, the functions do not exist either – no stub that quietly does nothing.

Most macros come from a **generated** header (`variants/ESP32State_Capabilities.h`), built from the real `espressif/esp-idf` and `espressif/arduino-esp32` sources (reset reasons and wake-up sources per ESP-IDF version from v5.0, `soc_caps.h` per target) instead of being typed by hand. Two are maintained in `ESP32State.h` until the generator produces them: `ESP32STATE_HAS_GPIO_DEEPSLEEP_WAKEUP` and `ESP32STATE_HAS_PIN_WAKEUP`.

**Targets covered by the capability data (13):**
`ESP32` | `ESP32-S2` | `ESP32-S3` | `ESP32-S31` | `ESP32-C2` | `ESP32-C3` | `ESP32-C5` | `ESP32-C6` | `ESP32-C61` | `ESP32-H2` | `ESP32-H4` | `ESP32-H21` | `ESP32-P4`

Three limits, stated plainly:

* `ESP32-H4`, `ESP32-H21` and `ESP32-S31` had no `arduino-esp32` board support at the time of the last harvest. The capability data is there; an Arduino build is not possible until the core supports them.
* `ESP32-C2` and `ESP32-C61` are only usable through "Arduino as an ESP-IDF component".
* On the original `ESP32`, EXT1 can wake on *any pin high* or on *all pins low*, not on *any pin low*. `armPinWakeup()` returns `false` for "low" with more than one pin on that chip instead of arming something else.

> **Hardware reference:** chip specifications, register requirements and deep-sleep characteristics are collected in the [**ESP32Features**](https://github.com/artkeller/ESP32Features) repository.

---

## What it costs

* **Nothing you do not use.** HAL functions are inline; an unused one produces no code. The logger is one function; with `-DESP32STATE_DISABLE_LOGGING` it is not in the binary at all, and neither are the trace, the rule names' use in it, or the start diagnostics. A "hello world" with `runDefaultDiagnostics()` and logging compiled out has the size of one without (measured in a PC build).
* **Memory:** one heap block for the rule list when the object is built. Rules that are plain functions or small lambdas are stored inside that block (measured in a PC build; how small "small" is depends on the toolchain). `analyze()` itself allocates nothing.
* **Time:** one call per condition, one per action that runs, and one atomic flag per `analyze()`.

---

## License

MIT – see [LICENSE](./LICENSE). Free to use in private and commercial projects.

For the regulatory position of this project see [CRA-EXEMPTION.md](./CRA-EXEMPTION.md).
