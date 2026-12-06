/**
 * @file    ESP32State.cpp
 * @brief   Implementation of the ESP32State engine and logger.
 * @version 2.3.0
 */

#include "ESP32State.h"

#include <cstdarg>
#include <cstdio>
#include <cstring>
#include <utility>

ESP32State::Config ESP32State::globalConfig;

// --------------------------------------------------------------------- logging

#if !defined(ESP32STATE_DISABLE_LOGGING)

void ESP32State::log(LogLevel level, const char* format, ...) {
    // Read the target once: another task may call configure(nullptr) while
    // this line is being formatted.
    Print* const out = globalConfig.outputStream;
    if (out == nullptr || level > globalConfig.logLevel) {
        return;
    }

    static const char   PREFIX[]   = "[ESP32State] ";
    static const size_t PREFIX_LEN = sizeof(PREFIX) - 1;

    char   line[PREFIX_LEN + LOG_MESSAGE_MAX + 3];        // prefix + text + CR LF + NUL
    size_t used = 0;

    if (globalConfig.enablePrefix) {
        memcpy(line, PREFIX, PREFIX_LEN);
        used = PREFIX_LEN;
    }

    va_list args;
    va_start(args, format);
    const int wanted = vsnprintf(line + used, LOG_MESSAGE_MAX + 1, format, args);
    va_end(args);
    if (wanted < 0) {
        return;
    }
    used += (static_cast<size_t>(wanted) > LOG_MESSAGE_MAX) ? LOG_MESSAGE_MAX : static_cast<size_t>(wanted);

    line[used++] = '\r';
    line[used++] = '\n';

    // One call per line, so lines from different tasks do not mix inside
    // this library. Whether the target itself is task-safe is its business.
    out->write(reinterpret_cast<const uint8_t*>(line), used);
}

#endif // !ESP32STATE_DISABLE_LOGGING

// ---------------------------------------------------------------------- engine

ESP32State::ESP32State(std::vector<ConditionPair> conditions, Callback defaultCallback, const char* tableName)
    : conditions_(std::move(conditions)), defaultCallback_(std::move(defaultCallback)), tableName_(tableName) {}

ESP32State::ESP32State(const ESP32State& other)
    : conditions_(other.conditions_), defaultCallback_(other.defaultCallback_), tableName_(other.tableName_) {}

ESP32State& ESP32State::operator=(const ESP32State& other) {
    if (this != &other && !busy_.exchange(true, std::memory_order_acquire)) {
        conditions_      = other.conditions_;
        defaultCallback_ = other.defaultCallback_;
        tableName_       = other.tableName_;
        busy_.store(false, std::memory_order_release);
    }
    return *this;
}

ESP32State::AnalysisResult ESP32State::analyze() {
    AnalysisResult result;

    if (busy_.exchange(true, std::memory_order_acquire)) {
        ESP32STATE_LOG(LogLevel::ERROR, "analyze() refused: this object is already being analysed");
        result.rejected = true;
        return result;
    }

    // Released on every way out of this function.
    struct Release {
        std::atomic<bool>& flag;
        ~Release() { flag.store(false, std::memory_order_release); }
    } release{busy_};

    // (void): unused when logging is compiled out
    const char* const table = tableName_ ? tableName_ : "rules";
    (void)table;

    size_t index = 0;
    for (const ConditionPair& rule : conditions_) {
        if (rule.condition && rule.condition()) {
            // Name the rule before its action runs: if the action never
            // returns, the trace still says which one it was.
            if (rule.name) {
                ESP32STATE_LOG(LogLevel::VERBOSE, "%s: rule %u '%s' matched", table, (unsigned)index, rule.name);
            } else {
                ESP32STATE_LOG(LogLevel::VERBOSE, "%s: rule %u matched", table, (unsigned)index);
            }
            if (index < 64) {
                result.matched_mask |= (uint64_t)1 << index;
            }
            if (rule.callback) {
                rule.callback();
            }
            result.matched++;
        } else {
            result.unmatched++;
        }
        index++;
    }
    result.total_evaluated = result.matched + result.unmatched;

    if (result.matched == 0) {
        if (defaultCallback_) {
            ESP32STATE_LOG(LogLevel::VERBOSE, "%s: no rule matched, default handler runs", table);
            result.default_ran = true;
            defaultCallback_();
        } else {
            ESP32STATE_LOG(LogLevel::VERBOSE, "%s: no rule matched", table);
        }
    }

    return result;
}

bool ESP32State::addCondition(Condition condition, Callback callback, const char* name) {
    // Appending while analyze() walks the list would move the rule that is
    // running at this moment. Taking the flag also keeps a second task out
    // while the list grows.
    if (busy_.exchange(true, std::memory_order_acquire)) {
        ESP32STATE_LOG(LogLevel::ERROR, "addCondition() refused: this object is being analysed");
        return false;
    }
    conditions_.push_back({std::move(condition), std::move(callback), name});
    busy_.store(false, std::memory_order_release);
    return true;
}
