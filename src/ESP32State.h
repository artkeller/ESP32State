/**
 * @file    ESP32State.h
 * @brief   Declarative boot-state handling for ESP32: start causes as rules.
 * @version 2.3.0
 *
 * A rule is a pair: IF (condition) THEN (action). analyze() evaluates the
 * rules in the order given; every rule whose condition is true runs its
 * action. If none is true, the default handler runs.
 *
 * Threads, re-entrancy, interrupts - the contract:
 *   - Different ESP32State objects are independent. Use them from different
 *     tasks freely.
 *   - One object is analysed by one caller at a time. A second analyze() on
 *     the same object - from another task, or from one of its own actions -
 *     is refused (AnalysisResult::rejected), never executed half-way.
 *   - addCondition() on an object that is being analysed is refused.
 *   - ESP32State::HAL functions only read; they may be called from any task.
 *   - A log line is handed to the Print target in one write() call.
 *   - Nothing in this library may be called from an interrupt handler.
 *   - Call configure() before other tasks start logging.
 */

#ifndef ESP32STATE_H
#define ESP32STATE_H

// Generated capability guards (framework, ESP-IDF version, chip).
#include "variants/ESP32State_Capabilities.h"

#if !ESP32STATE_FRAMEWORK_ARDUINO
#error "ESP32State needs the Arduino core for ESP32 (<Arduino.h> not found). \
Pure ESP-IDF without the Arduino component is not supported."
#endif

#if !ESP32STATE_HAS_IDF_VERSION
#error "ESP32State is an ESP32 library (<esp_idf_version.h> not found)."
#endif

#include <Arduino.h>
#include <atomic>
#include <functional>
#include <vector>
#include <esp_system.h>
#include <esp_sleep.h>
#include <soc/soc_caps.h>

// ----------------------------------------------------------------------------
// Capabilities not yet produced by the harvester. They live here, not in the
// generated header, so that regenerating that file cannot remove them.
// Source macro checked against esp_sleep.h of ESP-IDF v5.0 and v5.4.
// ----------------------------------------------------------------------------

/// 1 if this chip can be woken from deep sleep by a pin level without
/// EXT0/EXT1 (for example ESP32-C3).
#if defined(SOC_GPIO_SUPPORT_DEEPSLEEP_WAKEUP)
    #define ESP32STATE_HAS_GPIO_DEEPSLEEP_WAKEUP 1
#else
    #define ESP32STATE_HAS_GPIO_DEEPSLEEP_WAKEUP 0
#endif

/// 1 if ESP32State::HAL::armPinWakeup() and getWakeupPins() exist for this chip.
#if ESP32STATE_HAS_PM_SUPPORT_EXT1_WAKEUP || ESP32STATE_HAS_GPIO_DEEPSLEEP_WAKEUP
    #define ESP32STATE_HAS_PIN_WAKEUP 1
#else
    #define ESP32STATE_HAS_PIN_WAKEUP 0
#endif

class ESP32State {
public:
    // ------------------------------------------------------------------ rules

    using Condition = std::function<bool()>;
    using Callback  = std::function<void()>;

    struct ConditionPair {
        Condition   condition;        ///< IF: reads state, changes nothing
        Callback    callback;         ///< THEN: runs when the condition is true
        const char* name = nullptr;   ///< optional: how the rule appears in the trace. Not copied - use a
                                      ///< string literal or storage that lives as long as the rule.
    };

    struct AnalysisResult {
        size_t matched         = 0;      ///< rules whose condition was true
        size_t unmatched       = 0;      ///< rules whose condition was false
        size_t total_evaluated = 0;      ///< matched + unmatched
        bool   rejected        = false;  ///< true: this object was already being analysed; nothing ran
        uint64_t matched_mask  = 0;      ///< bit n set: rule n matched (rules 0 to 63). A record of the
                                         ///< decision that does not depend on logging - store it, send it.
        bool   default_ran     = false;  ///< true: no rule matched and the default handler ran
    };

    // ---------------------------------------------------------------- logging

    enum class LogLevel {
        NONE    = 0,
        ERROR   = 1,
        WARN    = 2,
        INFO    = 3,
        VERBOSE = 4
    };

    struct Config {
        Print*   outputStream = &Serial;          ///< any Print target, or nullptr for silence
        LogLevel logLevel     = LogLevel::INFO;
        bool     enablePrefix = true;             ///< "[ESP32State] " in front of every line
    };

    /// Library-wide logging configuration. Set it before other tasks log.
    static Config globalConfig;

    static void configure(Print* stream, LogLevel level = LogLevel::INFO) {
        globalConfig.outputStream = stream;
        globalConfig.logLevel     = level;
    }

    /// Longest message text of one log line; longer text is cut.
    static constexpr size_t LOG_MESSAGE_MAX = 127;

#if defined(ESP32STATE_DISABLE_LOGGING)
    static void log(LogLevel, const char*, ...) {}
#else
    /// printf-style. The compiler checks the arguments against the format.
    /// The finished line reaches the Print target in a single write() call.
    static void log(LogLevel level, const char* format, ...) __attribute__((format(printf, 2, 3)));
#endif

    // -------------------------------------------------------------------- HAL

    struct HAL {
        static constexpr const char* getTargetName() {
#if defined(CONFIG_IDF_TARGET_ESP32)
            return "ESP32";
#elif defined(CONFIG_IDF_TARGET_ESP32S2)
            return "ESP32-S2";
#elif defined(CONFIG_IDF_TARGET_ESP32S3)
            return "ESP32-S3";
#elif defined(CONFIG_IDF_TARGET_ESP32S31)
            return "ESP32-S31";
#elif defined(CONFIG_IDF_TARGET_ESP32C2)
            return "ESP32-C2";
#elif defined(CONFIG_IDF_TARGET_ESP32C3)
            return "ESP32-C3";
#elif defined(CONFIG_IDF_TARGET_ESP32C5)
            return "ESP32-C5";
#elif defined(CONFIG_IDF_TARGET_ESP32C6)
            return "ESP32-C6";
#elif defined(CONFIG_IDF_TARGET_ESP32C61)
            return "ESP32-C61";
#elif defined(CONFIG_IDF_TARGET_ESP32H2)
            return "ESP32-H2";
#elif defined(CONFIG_IDF_TARGET_ESP32H4)
            return "ESP32-H4";
#elif defined(CONFIG_IDF_TARGET_ESP32H21)
            return "ESP32-H21";
#elif defined(CONFIG_IDF_TARGET_ESP32P4)
            return "ESP32-P4";
#else
            return "ESP32 (unknown target)";
#endif
        }

        /// Why did the chip start?
        static esp_reset_reason_t getResetReason() {
            return esp_reset_reason();
        }

        /// What ended the sleep? Only meaningful if getResetReason() is ESP_RST_DEEPSLEEP.
        static esp_sleep_source_t getWakeupCause() {
            return esp_sleep_get_wakeup_cause();
        }

#if ESP32STATE_HAS_PIN_WAKEUP
        /**
         * @brief Which pins ended the deep sleep?
         * @return Bit n set = GPIO n was active. 0 if the sleep was not ended by
         *         a pin, or was ended through EXT0 (EXT0 has exactly one pin,
         *         the one the firmware armed - the chip does not report it).
         */
        static uint64_t getWakeupPins() {
            switch (esp_sleep_get_wakeup_cause()) {
#if ESP32STATE_HAS_PM_SUPPORT_EXT1_WAKEUP
                case ESP_SLEEP_WAKEUP_EXT1: return esp_sleep_get_ext1_wakeup_status();
#endif
#if ESP32STATE_HAS_GPIO_DEEPSLEEP_WAKEUP
                case ESP_SLEEP_WAKEUP_GPIO: return esp_sleep_get_gpio_wakeup_status();
#endif
                default:                    return 0;
            }
        }

        /// Did this pin end the deep sleep? (See getWakeupPins() for EXT0.)
        static bool wokenByPin(uint8_t gpio) {
            return gpio < 64 && ((getWakeupPins() >> gpio) & 1ULL) != 0;
        }

        /**
         * @brief Arms deep-sleep wake-up by pin level with what the chip has:
         *        EXT1 where it exists, otherwise deep-sleep GPIO wake-up.
         * @param pinMask    Bit n set = GPIO n. The pins must be wake-up capable
         *                   on this chip (RTC / LP pins).
         * @param activeHigh true: wake when any pin is high. false: wake when
         *                   any pin is low.
         * @return false if the chip refused, or on the original ESP32 for
         *         "low" with more than one pin: that chip can only wake when
         *         ALL selected pins are low.
         *
         * All pins share one level. Pull resistors during sleep are the
         * board's business; this function does not configure them.
         */
        static bool armPinWakeup(uint64_t pinMask, bool activeHigh) {
#if ESP32STATE_HAS_PM_SUPPORT_EXT1_WAKEUP
    #if defined(CONFIG_IDF_TARGET_ESP32)
            if (!activeHigh && (pinMask & (pinMask - 1)) != 0) {
                return false;
            }
    #endif
            // Mode 0 is "low" in every ESP-IDF version; only its name differs
            // (ALL_LOW on the original ESP32, ANY_LOW elsewhere).
            const esp_sleep_ext1_wakeup_mode_t mode =
                activeHigh ? ESP_EXT1_WAKEUP_ANY_HIGH : static_cast<esp_sleep_ext1_wakeup_mode_t>(0);
            return esp_sleep_enable_ext1_wakeup(pinMask, mode) == ESP_OK;
#else
            return esp_deep_sleep_enable_gpio_wakeup(
                       pinMask, activeHigh ? ESP_GPIO_WAKEUP_GPIO_HIGH : ESP_GPIO_WAKEUP_GPIO_LOW) == ESP_OK;
#endif
        }
#endif // ESP32STATE_HAS_PIN_WAKEUP
    };

    // ----------------------------------------------------------------- engine

    /// Rules are taken by value: a temporary list is moved in, not copied.
    /// @param tableName optional: how this table appears in the trace (not copied, see ConditionPair::name).
    ESP32State(std::vector<ConditionPair> conditions = {}, Callback defaultCallback = nullptr,
               const char* tableName = nullptr);

    /// Copies the rules. The copy is idle, whatever the original is doing.
    ESP32State(const ESP32State& other);
    ESP32State& operator=(const ESP32State& other);

    /**
     * @brief Evaluates the rules in order; runs the action of every true one;
     *        runs the default handler if none was true.
     *
     * A rule without a condition counts as not matched.
     * If this object is already being analysed, nothing runs and the result
     * has rejected == true.
     *
     * Trace: at log level VERBOSE every matched rule is named in its own line
     * BEFORE its action runs - if the action never returns, the line is
     * already out. The result carries the same information as a bit mask.
     */
    AnalysisResult analyze();

    /**
     * @brief Adds a rule at the end.
     * @return false (rule not added) while this object is being analysed.
     */
    bool addCondition(Condition condition, Callback callback, const char* name = nullptr);

    size_t      ruleCount() const { return conditions_.size(); }
    /// Name of rule @p index, or nullptr if it has none or does not exist.
    const char* ruleName(size_t index) const { return index < conditions_.size() ? conditions_[index].name : nullptr; }
    const char* tableName() const { return tableName_; }

private:
    std::vector<ConditionPair> conditions_;
    Callback                   defaultCallback_;
    const char*                tableName_ = nullptr;
    std::atomic<bool>          busy_{false};
};

/// Logging macro. With -DESP32STATE_DISABLE_LOGGING the call, its arguments
/// and its format string are not compiled.
#if defined(ESP32STATE_DISABLE_LOGGING)
    #define ESP32STATE_LOG(level, format, ...) ((void)0)
#else
    #define ESP32STATE_LOG(level, format, ...) ESP32State::log(level, format, ##__VA_ARGS__)
#endif

#endif // ESP32STATE_H
