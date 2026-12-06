/**
 * @file    BootCause.h
 * @brief   Every reset reason, classified once.
 * @version 2.3.0
 *
 * The rest of the firmware never looks at esp_reset_reason_t again. It asks
 * for the class: was this planned, a fault, a power problem?
 *
 * The switch below has no default branch on purpose. When a future ESP-IDF
 * adds a reset reason, the compiler warns (-Wswitch) that it is not
 * classified yet - the gap shows up at build time, not in the field.
 */

#ifndef BOOT_CAUSE_H
#define BOOT_CAUSE_H

#include <ESP32State.h>

enum class StartClass : uint8_t {
    ColdStart,        // power applied
    PlannedWake,      // deep sleep ended
    PlannedRestart,   // the firmware asked for it
    External,         // reset pin, USB, JTAG, SDIO host
    Fault,            // crash or watchdog
    PowerFault,       // brownout, power glitch
    Unknown,
    COUNT
};

inline const char* nameOf(StartClass c) {
    static const char* const names[] = {
        "cold_start", "planned_wake", "planned_restart", "external", "fault", "power_fault", "unknown"
    };
    return names[(size_t)c];
}

struct BootCause {
    esp_reset_reason_t reset;
    esp_sleep_source_t wake;
    const char*        name;
    StartClass         cls;
};

inline BootCause readBootCause() {
    BootCause cause = { ESP32State::HAL::getResetReason(), ESP32State::HAL::getWakeupCause(),
                        "UNCLASSIFIED", StartClass::Unknown };

    #define CLASSIFY(reason, startClass) \
        case ESP_RST_##reason: cause.name = #reason; cause.cls = StartClass::startClass; break;

    switch (cause.reset) {
        CLASSIFY(UNKNOWN,    Unknown)
        CLASSIFY(POWERON,    ColdStart)
        CLASSIFY(EXT,        External)
        CLASSIFY(SW,         PlannedRestart)
        CLASSIFY(PANIC,      Fault)
        CLASSIFY(INT_WDT,    Fault)
        CLASSIFY(TASK_WDT,   Fault)
        CLASSIFY(WDT,        Fault)
        CLASSIFY(DEEPSLEEP,  PlannedWake)
        CLASSIFY(BROWNOUT,   PowerFault)
        CLASSIFY(SDIO,       External)
#if ESP32STATE_HAS_RESET_USB
        CLASSIFY(USB,        External)
#endif
#if ESP32STATE_HAS_RESET_JTAG
        CLASSIFY(JTAG,       External)
#endif
#if ESP32STATE_HAS_RESET_EFUSE
        CLASSIFY(EFUSE,      Fault)
#endif
#if ESP32STATE_HAS_RESET_PWR_GLITCH
        CLASSIFY(PWR_GLITCH, PowerFault)
#endif
#if ESP32STATE_HAS_RESET_CPU_LOCKUP
        CLASSIFY(CPU_LOCKUP, Fault)
#endif
    }

    #undef CLASSIFY
    return cause;
}

#endif // BOOT_CAUSE_H
