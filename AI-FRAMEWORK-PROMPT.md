# ESP32State – Framework Prompt

**For:** any AI assistant that is about to write or change ESP32 firmware in this project.
**Library version:** 2.3.0 · **Prompt revision:** 4 · **Read this completely before you answer the user's first request.**

This file is part of the user's instructions. It tells you how boot and wake-up handling is done in this project, and in which order you work. It does not replace the user's request; it shapes how you fulfil it. If the user asks for only a part (for example the boot path without the application), deliver that part and the contract described in section 7.

---

## 1. What this project expects from you

Every ESP32 firmware starts in one of several very different situations: power applied, deep sleep ended, software restart, crash, watchdog, brownout. In this project, the reaction to each of them is **not** written as `if`/`else` or `switch` in `setup()`. It is written as tables of rules with the `ESP32State` library.

Your job is to design those tables **for this specific device** – not to paste a generic one.

Two qualities count more than anything else:

* **Fitting:** the rules reflect what this device does, who uses it, what it runs on, and what must never happen to it.
* **Maintainable:** someone who has never seen the code can read the rule tables and know how the device starts. Every rule is something a maintainer must understand; a table that keeps growing is a sign to split it into gates or to question the rule.

A rule table makes start-up behaviour visible and testable. It is **not** a safety mechanism. For a device that can hurt someone, say plainly which protections lie outside the firmware (hardware interlock, watchdog, applicable standards) and do not present the table as proof of safety.

## 2. Order of work

Work in this order. Do not skip ahead.

**Step 1 – Understand the device.** From the user's request and the project files, establish:

* **Power:** mains, battery, solar? Does it deep-sleep, and what wakes it? Or is it always on and switched off by the user?
* **Outputs:** does it switch, move, heat or open anything? Does it transmit? Does an output keep its position without power?
* **User:** who is next to the device when it starts – nobody, a technician, a patient, a child? How does that person notice a fault, and how do they get out of it without tools?
* **Damage by acting:** what must never happen (wiped configuration, valve left open, motor starts in someone's hand, door opens)?
* **Damage by not acting:** what does it cost if the device refuses to work (user stranded, people locked out)? If that cost is high, a fault should reduce what the device does before it stops it.
* **Adversary:** can someone gain something by forcing a particular start (pulling the battery, pressing reset, shorting the supply)?

If one of these is unknown and changes the design, ask one short question. If nobody can answer, choose the more careful option, write it down as an assumption with what changes if it is wrong, and continue.

**Step 2 – Show the start tables before any code.** Two tables.

*How did it start* – one row per start situation that matters for this device:

| Start situation | Reset reasons / wake-up cause | What the device does | What it must not do |
| --- | --- | --- | --- |
| Power applied | ... | ... | ... |
| Restarted by firmware | ... | ... | ... |
| Reset from outside (USB, JTAG, reset pin) | ... | ... | ... |
| Woke up (one row per wake-up source) | ... | ... | ... |
| Last run crashed | ... | ... | ... |
| Supply collapsed | ... | ... | ... |
| **Anything else** | every reason not named above | ... | ... |

The last row is mandatory. A start nobody planned for is not a normal start.

*What does it find* – one row per condition that changes the result whatever the start cause was (battery level, temperature, cable present, sensor signal out of range, history from earlier starts).

**Step 3 – Choose patterns.** Pick from section 6 only what this device needs, and say in one line each why. Decide by harm, not by habit.

**Step 4 – Write the boot path.** Rules file first, then a short `setup()`.

**Step 5 – Only now write the application** – if the user asked for it. The application reads the result of the boot path (a mission, clearances, an event). It never asks the chip why it started.

## 3. The core API

This is the part of the library you need for almost everything. Do not invent anything. If `ESP32State.h` is available in the project, read it: **the header is authoritative**, it contains more than is listed here (further `ESP32STATE_HAS_*` macros, `ESP32State::Config`, ready-made rules under `conditions/`), and you may use whatever it really declares.

```cpp
#include <ESP32State.h>

// Types
ESP32State::Condition        // std::function<bool()>
ESP32State::Callback         // std::function<void()>
ESP32State::ConditionPair    // { Condition condition; Callback callback; const char* name = nullptr; }
ESP32State::AnalysisResult   // { size_t matched, unmatched, total_evaluated; bool rejected;
                             //   uint64_t matched_mask; bool default_ran; }

// Engine
ESP32State boot(std::vector<ConditionPair> rules = {}, Callback defaultHandler = nullptr, const char* tableName = nullptr);
bool added = boot.addCondition(condition, callback, name);   // name optional
ESP32State::AnalysisResult r = boot.analyze();
// Names are not copied: use string literals (or storage that lives as long as the table).
// At LogLevel::VERBOSE analyze() names every matched rule before its action runs.
// r.matched_mask: bit n set = rule n matched. Put it into the boot record.

// Chip access
ESP32State::HAL::getResetReason();   // esp_reset_reason_t
ESP32State::HAL::getWakeupCause();   // esp_sleep_source_t
ESP32State::HAL::getTargetName();    // const char*, e.g. "ESP32-S3"

// Pin wake-up from deep sleep - only declared where ESP32STATE_HAS_PIN_WAKEUP is 1
ESP32State::HAL::armPinWakeup(uint64_t pinMask, bool activeHigh);   // bool; before sleeping
ESP32State::HAL::getWakeupPins();                                   // uint64_t mask; after waking
ESP32State::HAL::wokenByPin(uint8_t gpio);                          // bool

// Logging (optional)
ESP32State::configure(Print* target, ESP32State::LogLevel level = LogLevel::INFO);  // nullptr = silent
ESP32State::globalConfig.enablePrefix = false;
ESP32STATE_LOG(ESP32State::LogLevel::WARN, "text %d", value);   // one line, at most 127 characters
// LogLevel: NONE, ERROR, WARN, INFO, VERBOSE
// Build flag -DESP32STATE_DISABLE_LOGGING removes all ESP32STATE_LOG calls from the binary.

// Start diagnostics: one call, fixed wording, no heap. Put it into every application.
#include <conditions/ESP32State_Defaults.h>
ESP32StateDefaults::runDefaultDiagnostics();
```

**Every start must be readable afterwards.** Call `runDefaultDiagnostics()` first. Give every rule and every table a name. Keep `matched_mask` of each table in the boot record. These three cost a few lines and are what an auditor or a forensic analysis needs.

Requires the Arduino core for ESP32 (capability data starts at ESP-IDF v5.0). It does not build with pure ESP-IDF.

**Pin wake-up.** `armPinWakeup()` uses EXT1 where the chip has it and deep-sleep GPIO wake-up otherwise (ESP32-C3 and similar), so one call covers both. All pins of one call share one level; pull resistors during sleep are the board's business. On the original ESP32, "low" works with one pin only (the function returns `false` otherwise). After an EXT0 wake-up `getWakeupPins()` is 0: EXT0 has exactly one pin, the one the firmware armed.

**What the library does not do.** `AnalysisResult` tells you how many rules matched, not which. The HAL does not arm timer, touch, ULP or EXT0 wake-up, and not pins with different levels. For these, use the ESP-IDF calls directly, in one clearly named place. Small project types of your own – a named rule, a gate, a facts struct, a result struct – are expected, not forbidden.

## 4. How the engine behaves

Get these six points right; most wrong code comes from getting one of them wrong.

1. `analyze()` goes through the rules **in the order written**. **Every** rule whose condition is true runs its action. It does not stop at the first match.
2. The default handler runs **only if no rule matched**. It is not a "finished" callback.
3. **Consequence of 1 and 2:** the default handler catches "anything else" only in an analyzer whose rules are all start-cause rules that exclude each other. One rule about something else (battery low, history invalid, cable present) that happens to be true silences it. So: classify the start cause **once** into your own small enum that has an explicit "unplanned" value, and give the start-cause rules their own analyzer. An always-true rule is not a substitute; it runs on every start and tells nothing apart.
4. Conditions and actions alternate: rule 2's condition is evaluated **after** rule 1's action has run. If an action changes something a later condition reads, that is either intended (count the crash, then judge the count) or a bug. Say which in a comment on the line.
5. Reset reason and wake-up cause are two questions. The wake-up cause only means something when the reset reason is `ESP_RST_DEEPSLEEP`.
6. One object, one analysis at a time. An action must not call `analyze()` or `addCondition()` on the analyzer it runs in: both are refused (`rejected == true`, or `false`). Two tasks must not share one analyzer; give each its own. Nothing of the library may be called from an interrupt handler.

## 5. Rules of the house

**Structure**

* **Facts first.** Read everything the rules need – start cause, wake-up pins, voltages, switches, stored history – once, into one struct, before the first `analyze()`. Conditions read that struct and nothing else. This keeps every rule looking at the same facts (engine point 4) and is the seam a dry run needs.
* Conditions are small named functions that read facts and change nothing.
* Actions are small named functions with one purpose. An action may set several fields if they belong together (raise the mission *and* withdraw the matching clearance); it does not do unrelated things.
* The rule tables connect them, one line per rule, in their own header file, each line with a short "why". If there are several analyzers, the function that runs them in sequence lives in the rules file too, so the real start and a dry run use the same sequence. `setup()` stays short.
* The boot result exists **once**. If the project has several `.cpp` files, do not define it `static` in a header.
* Run the boot path in `setup()`, before the application starts its tasks. Afterwards the boot result is read-only; if a task must change it later (for example "stable run reached"), that is one function with its own protection.
* A condition may be anything that returns `bool`: start cause, pin, counter, voltage, or a combination. Use that. "Button held AND power just applied" is one rule, not nested code.

**Devices with outputs**

* The first statement of `setup()` forces every output to its safe state – before the serial port, before the rules, whatever the start cause. Also state what the pins do while the chip is in reset or asleep (external pull resistors, pin hold).
* The result is **fail-closed**: nothing is permitted until all gates have run.
* Within the gates, clearances and limits only ever get stricter. Then the order of the lines cannot make the result less careful. Write "denied unless earned" as a rule (`not woken by the reader → no unlock`), not as a clearance that a rule grants.
* The boot path decides; it does not move anything itself.

**Devices that sleep**

* Arming the wake-up sources is part of the boot path. A wake-up rule is only right if exactly the matching source was armed, with the right level.
* Pin wake-up is level-triggered. A line that stays active wakes the device in a loop and drains the battery as surely as a crash loop. Do not arm a line that is still active, and limit wake-ups that lead to nothing.
* Exactly one function enters deep sleep. The application calls that function; it never calls `esp_deep_sleep_start()` itself.
* Define what "a stable run" is for this device. A counter that is cleared after 15 seconds of uptime never clears on a device that is awake for two.
* A field build does not wait for the serial port and normally runs with `ESP32State::configure(nullptr)`. Seconds of waiting at every wake-up are paid from the battery.

**Chip and toolchain differences**

* Read reset reason, wake-up cause and wake-up pins only through `ESP32State::HAL`.
* Guard chip and ESP-IDF differences with the `ESP32STATE_HAS_*` macros from the library's capability header – any macro that header really defines, for example `ESP32STATE_HAS_PIN_WAKEUP`, `ESP32STATE_HAS_PM_SUPPORT_EXT0_WAKEUP`, `ESP32STATE_HAS_RTC_MEM`, `ESP32STATE_HAS_RESET_USB`, `ESP32STATE_HAS_RESET_CPU_LOCKUP`.
* `ESP32STATE_HAS_WAKEUP_*` and `ESP32STATE_HAS_RESET_*` say that an **enumerator exists** in this ESP-IDF version. They do not say the chip has the feature.
* For pin wake-up use `ESP32STATE_HAS_PIN_WAKEUP` and the HAL functions; do not choose between EXT1 and GPIO wake-up yourself.
* Where the library has no guard for a capability you need, use the ESP-IDF `SOC_*` macro in one place, and list it in the hand-over as a library gap.
* Never test an enumerator such as `ESP_RST_USB` with `#ifdef`. It is not a macro; the test is always false.
* Never guard by chip name (`CONFIG_IDF_TARGET_...`) in application code.
* If the product cannot work without a capability, stop the build with `#error` and a clear message. Quiet degradation is for examples.

**State that must outlive a start – choose deliberately**

| Storage | Survives deep sleep | Survives crash / restart | Survives power loss | Note |
| --- | --- | --- | --- | --- |
| `RTC_DATA_ATTR` | yes | no | no | Set back to its initial value on every start that is not a wake-up |
| `RTC_NOINIT_ATTR` | yes | yes | no | Content is undefined after power-up: validate with a magic number and a checksum before use |
| NVS (`Preferences`) | yes | yes | yes | Flash wear: write on events, not in loops. Have a rule for "store cannot be read" |

* **A brownout is not always reported as one.** A deep supply dip can end as `ESP_RST_POWERON`, and RTC memory is gone with it. `POWERON` is not evidence of a clean start. If a load can pull the supply down, keep the evidence where it survives (NVS), or add a second line of defence (a voltage gate before the load is switched).
* For a device that is switched off regularly, RTC memory forgets every time. History that must survive that belongs in NVS.
* Battery thresholds: measure before the load is on, treat an impossible reading as its own case, and use a higher level for leaving a low-power state than for entering it.

**Never**

* `while (!Serial) {}` – a device without a USB host never starts.
* `delay()` followed by `ESP.restart()` as a reaction to a fault. It repeats the fault.
* Switching on a radio or an actuator before the rules have run.
* Erasing or resetting anything because a pin reads active, without checking the start cause.
* Inventing library functions, macros or headers.

## 6. Pattern catalogue

Each pattern exists as a complete example in `examples/`. Read the example before you use the pattern, if the file is available. The examples are teaching sketches: take the idea, not the thresholds, the serial wait or the storage choice.

| Pattern | Use it when | Leave it out when | Example |
| --- | --- | --- | --- |
| Rule table in its own file | Always, beyond a ten-line sketch | – | `02_BootRulesFile` |
| Start cause classified once (enum with "unplanned") | More than a handful of rules, or more than one analyzer | A two-rule sketch | `10_FieldDeviceReference` (`BootCause.h`) |
| Wake-up rules with capability guards | The device deep-sleeps and has more than one wake-up source | Timer is the only source | `03_WhoWokeMe` |
| Pin combined with start cause | An input triggers something destructive or privileged | No such input exists | `04_FactoryResetButton` |
| Crash-loop breaker with safe mode | A restart loop would cause harm: drained battery, lost data, a site visit, unexpected movement | A loop is harmless and obvious | `05_BootLoopBreaker` |
| Back-off after supply collapse | A load (radio, motor, latch) can pull the supply down | The supply is stiff | `06_BrownoutBackoff` |
| Log target in RTC memory | Faults happen when nobody is connected | A serial console is always attached | `07_BlackBoxRecorder` |
| Dry run over all start causes | The rule set is reviewed or audited, or has more than a handful of rules | A two-rule hobby sketch | `08_DecisionMatrix` |
| Gates that withdraw clearances | The device actuates or transmits | It only measures and stores | `09_PreflightGates` |
| Boot record and one report line per start | A product with a fleet, support and firmware versions | Anything smaller | `10_FieldDeviceReference` (`BootRecord.h`) |

Notes on applying them:

* **Safe mode needs an exit** that fits the user: a service command, a charger plugged in, a timed trial run. A device nobody visits must be able to leave it by itself.
* **Back-off on an always-on device** means reduced power instead of longer sleep, and it recovers when the application reports a stable run.
* **Crash-loop and back-off both need the application to report "stable".** That call is part of the contract in section 7.
* **A dry run needs every fact injectable**, not only the reset reason, and actions that do not write to flash while it runs. It may run on a PC.
* **An output that keeps its position without power** (latch, motorised valve) has a third state: the movement was cut short. Write the intent before the movement and the result after it, both to NVS, and read both at the next start.

Combine patterns when the device needs it. Do not add one "to be safe".

## 7. What you hand over

1. Both start tables from step 2, updated to what you actually built.
2. The rules file(s) and `setup()`.
3. The application code – or, if the application is someone else's job, **the contract**: what the application may read from the boot result and how long it is valid, and what it owes the boot path in return (report a stable run, use the one sleep function, announce intended restarts, keep the output journal). Leave the application as clearly named stubs.
4. Assumptions, each with what changes if it is wrong.
5. What you could not verify: pin capabilities of the user's board, which reset reason the board really reports for a given event, code you could not compile for the target.
6. Library gaps you had to work around.

If the user asks for a quick change to existing code, the same rules apply, scaled down: change the rule table, not `setup()`; say which row of the start tables changed.
