/**
 * @file    ESP32State_Defaults.h
 * @brief   Start diagnostics: every reset reason and wake-up cause, as a log line.
 * @version 2.3.0
 *
 * Two ways to use it:
 *
 *   runDefaultDiagnostics()        One call. Says how the chip started, in the
 *                                  same wording on every device. Works from a
 *                                  fixed table: no heap, small.
 *
 *   getResetConditions(),          The same knowledge as rules, as a starting
 *   getWakeupConditions()          point for your own table.
 *
 * Chip and ESP-IDF differences are guarded with the library's
 * ESP32STATE_HAS_* macros.
 */

#ifndef ESP32STATE_DEFAULTS_H
#define ESP32STATE_DEFAULTS_H

#include "../ESP32State.h"

namespace ESP32StateDefaults {

// ------------------------------------------------------- the knowledge, once
// X-macro lists: one line per reason, used by the diagnostics table and by the
// rule tables below. X(enumerator, log level, text)

#define ESP32STATE_RESET_LIST_BASE(X) \
    X(ESP_RST_POWERON,   INFO,  "Reset: power-on.") \
    X(ESP_RST_EXT,       INFO,  "Reset: external pin.") \
    X(ESP_RST_SW,        INFO,  "Reset: software restart.") \
    X(ESP_RST_DEEPSLEEP, INFO,  "Reset: woke from deep sleep.") \
    X(ESP_RST_SDIO,      INFO,  "Reset: SDIO.") \
    X(ESP_RST_PANIC,     ERROR, "Reset: PANIC (exception).") \
    X(ESP_RST_INT_WDT,   ERROR, "Reset: interrupt watchdog.") \
    X(ESP_RST_TASK_WDT,  ERROR, "Reset: task watchdog.") \
    X(ESP_RST_WDT,       ERROR, "Reset: other watchdog.") \
    X(ESP_RST_BROWNOUT,  ERROR, "Reset: BROWNOUT.") \
    X(ESP_RST_UNKNOWN,   WARN,  "Reset: reason could not be determined.")

#if ESP32STATE_HAS_RESET_USB
    #define ESP32STATE_RESET_LIST_USB(X) X(ESP_RST_USB, INFO, "Reset: USB peripheral.")
#else
    #define ESP32STATE_RESET_LIST_USB(X)
#endif
#if ESP32STATE_HAS_RESET_JTAG
    #define ESP32STATE_RESET_LIST_JTAG(X) X(ESP_RST_JTAG, INFO, "Reset: JTAG.")
#else
    #define ESP32STATE_RESET_LIST_JTAG(X)
#endif
#if ESP32STATE_HAS_RESET_EFUSE
    #define ESP32STATE_RESET_LIST_EFUSE(X) X(ESP_RST_EFUSE, ERROR, "Reset: eFuse error.")
#else
    #define ESP32STATE_RESET_LIST_EFUSE(X)
#endif
#if ESP32STATE_HAS_RESET_PWR_GLITCH
    #define ESP32STATE_RESET_LIST_PWR_GLITCH(X) X(ESP_RST_PWR_GLITCH, ERROR, "Reset: power glitch.")
#else
    #define ESP32STATE_RESET_LIST_PWR_GLITCH(X)
#endif
#if ESP32STATE_HAS_RESET_CPU_LOCKUP
    #define ESP32STATE_RESET_LIST_CPU_LOCKUP(X) X(ESP_RST_CPU_LOCKUP, ERROR, "Reset: CPU lock-up.")
#else
    #define ESP32STATE_RESET_LIST_CPU_LOCKUP(X)
#endif

#define ESP32STATE_RESET_LIST(X) \
    ESP32STATE_RESET_LIST_BASE(X) \
    ESP32STATE_RESET_LIST_USB(X) \
    ESP32STATE_RESET_LIST_JTAG(X) \
    ESP32STATE_RESET_LIST_EFUSE(X) \
    ESP32STATE_RESET_LIST_PWR_GLITCH(X) \
    ESP32STATE_RESET_LIST_CPU_LOCKUP(X)

// Wake-up causes. X(enumerator, text) for plain lines, XP(enumerator, format) for
// lines that also report the pin mask.
#if ESP32STATE_HAS_PM_SUPPORT_EXT0_WAKEUP
    #define ESP32STATE_WAKE_LIST_EXT0(X, XP) X(ESP_SLEEP_WAKEUP_EXT0, "Wake-up: EXT0 pin.")
#else
    #define ESP32STATE_WAKE_LIST_EXT0(X, XP)
#endif
#if ESP32STATE_HAS_PM_SUPPORT_EXT1_WAKEUP
    #define ESP32STATE_WAKE_LIST_EXT1(X, XP) XP(ESP_SLEEP_WAKEUP_EXT1, "Wake-up: EXT1, pin mask 0x%llX.")
#else
    #define ESP32STATE_WAKE_LIST_EXT1(X, XP)
#endif
#if ESP32STATE_HAS_GPIO_DEEPSLEEP_WAKEUP
    #define ESP32STATE_WAKE_LIST_GPIO(X, XP) XP(ESP_SLEEP_WAKEUP_GPIO, "Wake-up: GPIO, pin mask 0x%llX.")
#else
    #define ESP32STATE_WAKE_LIST_GPIO(X, XP)
#endif
#if ESP32STATE_HAS_TOUCH_SENSOR
    #define ESP32STATE_WAKE_LIST_TOUCH(X, XP) X(ESP_SLEEP_WAKEUP_TOUCHPAD, "Wake-up: touch pad.")
#else
    #define ESP32STATE_WAKE_LIST_TOUCH(X, XP)
#endif
#if ESP32STATE_HAS_ULP
    #define ESP32STATE_WAKE_LIST_ULP(X, XP) X(ESP_SLEEP_WAKEUP_ULP, "Wake-up: ULP co-processor.")
#else
    #define ESP32STATE_WAKE_LIST_ULP(X, XP)
#endif

#define ESP32STATE_WAKE_LIST(X, XP) \
    X(ESP_SLEEP_WAKEUP_TIMER, "Wake-up: timer.") \
    ESP32STATE_WAKE_LIST_EXT0(X, XP) \
    ESP32STATE_WAKE_LIST_EXT1(X, XP) \
    ESP32STATE_WAKE_LIST_GPIO(X, XP) \
    ESP32STATE_WAKE_LIST_TOUCH(X, XP) \
    ESP32STATE_WAKE_LIST_ULP(X, XP)

// ------------------------------------------------------------- as rule tables

/// One named rule per reset reason this ESP-IDF version knows. The rules
/// exclude each other, so a default handler on this table means "unknown reason".
inline std::vector<ESP32State::ConditionPair> getResetConditions() {
    #define ESP32STATE_X(reason, level, text) \
        { [] { return ESP32State::HAL::getResetReason() == (reason); }, \
          [] { ESP32STATE_LOG(ESP32State::LogLevel::level, text); }, #reason },
    return { ESP32STATE_RESET_LIST(ESP32STATE_X) };
    #undef ESP32STATE_X
}

/// One named rule per wake-up cause this chip can produce. Only meaningful
/// after a deep-sleep reset.
inline std::vector<ESP32State::ConditionPair> getWakeupConditions() {
    #define ESP32STATE_X(cause, text) \
        { [] { return ESP32State::HAL::getWakeupCause() == (cause); }, \
          [] { ESP32STATE_LOG(ESP32State::LogLevel::INFO, text); }, #cause },
    #define ESP32STATE_XP(cause, format) \
        { [] { return ESP32State::HAL::getWakeupCause() == (cause); }, \
          [] { ESP32STATE_LOG(ESP32State::LogLevel::INFO, format, (unsigned long long)ESP32State::HAL::getWakeupPins()); }, #cause },
    return { ESP32STATE_WAKE_LIST(ESP32STATE_X, ESP32STATE_XP) };
    #undef ESP32STATE_X
    #undef ESP32STATE_XP
}

// ------------------------------------------------------------ as one call

/**
 * @brief Logs how the chip started: the reset reason, and after a deep
 *        sleep also the wake-up cause.
 *
 * Works from a fixed table in flash: no heap, no rule objects. The wording
 * is the same on every device that uses this library, so one parser reads
 * the start line of a whole fleet.
 *
 * @return matched / unmatched / total_evaluated over both tables;
 *         default_ran = true if a code had no entry (it is reported as such).
 *         With -DESP32STATE_DISABLE_LOGGING the call does nothing and returns
 *         zeros, so it can stay in the application in every build.
 */
inline ESP32State::AnalysisResult runDefaultDiagnostics() {
    ESP32State::AnalysisResult total;
#if !defined(ESP32STATE_DISABLE_LOGGING)
    struct ResetEntry { esp_reset_reason_t reason; ESP32State::LogLevel level; const char* text; };
    #define ESP32STATE_X(reason, level, text) { reason, ESP32State::LogLevel::level, text },
    static const ResetEntry resets[] = { ESP32STATE_RESET_LIST(ESP32STATE_X) };
    #undef ESP32STATE_X

    const esp_reset_reason_t reason = ESP32State::HAL::getResetReason();
    for (const ResetEntry& entry : resets) {
        if (entry.reason == reason) {
            ESP32STATE_LOG(entry.level, "%s", entry.text);
            total.matched++;
        } else {
            total.unmatched++;
        }
    }
    if (total.matched == 0) {
        ESP32STATE_LOG(ESP32State::LogLevel::WARN, "Reset: reason code %d has no rule in this library version.", (int)reason);
        total.default_ran = true;
    }

    if (reason == ESP_RST_DEEPSLEEP) {
        struct WakeEntry { esp_sleep_wakeup_cause_t cause; const char* text; bool withPins; };
        #define ESP32STATE_X(cause, text)    { cause, text, false },
        #define ESP32STATE_XP(cause, format) { cause, format, true },
        static const WakeEntry wakes[] = { ESP32STATE_WAKE_LIST(ESP32STATE_X, ESP32STATE_XP) };
        #undef ESP32STATE_X
        #undef ESP32STATE_XP

        const esp_sleep_wakeup_cause_t cause = ESP32State::HAL::getWakeupCause();
        bool known = false;
        for (const WakeEntry& entry : wakes) {
            if (entry.cause != cause) {
                total.unmatched++;
                continue;
            }
            known = true;
            total.matched++;
            if (entry.withPins) {
#if ESP32STATE_HAS_PIN_WAKEUP
                // The format string comes from the table above; its one
                // argument is the pin mask.
                char line[64];
                snprintf(line, sizeof(line), entry.text, (unsigned long long)ESP32State::HAL::getWakeupPins());
                ESP32STATE_LOG(ESP32State::LogLevel::INFO, "%s", line);
#endif
            } else {
                ESP32STATE_LOG(ESP32State::LogLevel::INFO, "%s", entry.text);
            }
        }
        if (!known) {
            ESP32STATE_LOG(ESP32State::LogLevel::WARN, "Wake-up: cause code %d has no rule for this chip.", (int)cause);
            total.default_ran = true;
        }
    }
    total.total_evaluated = total.matched + total.unmatched;
#endif
    return total;
}

} // namespace ESP32StateDefaults

#endif // ESP32STATE_DEFAULTS_H
