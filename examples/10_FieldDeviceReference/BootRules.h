/**
 * @file    BootRules.h
 * @brief   From start cause to mission - the reviewable part of the firmware.
 * @version 2.3.0
 *
 * Read the table at the bottom first.
 */

#ifndef BOOT_RULES_H
#define BOOT_RULES_H

#include <Arduino.h>
#include <ESP32State.h>
#include "BootCause.h"
#include "BootRecord.h"

// --- Board / product constants -------------------------------------------------
constexpr uint8_t  SERVICE_PIN       = 4;      // jumper to GND at power-up = service mode
constexpr uint32_t FAULT_STREAK_LIMIT = 3;

/// Ordered by severity. A rule can raise the mission, never lower it.
enum class Mission : uint8_t {
    Normal,      // measure, actuate, transmit
    Degraded,    // measure and store, radio and actuators off
    Safe,        // application not started, device reachable
    Service      // a person asked for it
};

inline const char* nameOf(Mission m) {
    static const char* const names[] = { "normal", "degraded", "safe", "service" };
    return names[(size_t)m];
}

struct BootContext {
    BootCause  cause;
    BootRecord record;
    Mission    mission = Mission::Normal;

    void raise(Mission m) { if (m > mission) mission = m; }
};

static BootContext bootCtx;

// ---------------------------------------------------------------- conditions

inline bool startClassIs(StartClass c) { return bootCtx.cause.cls == c; }

inline bool isFault()            { return startClassIs(StartClass::Fault); }
inline bool isPowerFault()       { return startClassIs(StartClass::PowerFault); }
inline bool isUnclassified()     { return startClassIs(StartClass::Unknown); }
inline bool faultStreakTooLong() { return bootCtx.record.faultStreak() >= FAULT_STREAK_LIMIT; }
inline bool serviceRequested()   { return startClassIs(StartClass::ColdStart) && digitalRead(SERVICE_PIN) == LOW; }

// ------------------------------------------------------------------- actions

inline void recordFault()   { bootCtx.record.addFault(); bootCtx.raise(Mission::Degraded); }
inline void sparePower()    { bootCtx.raise(Mission::Degraded); }
inline void beCareful()     { bootCtx.raise(Mission::Degraded); }
inline void goSafe()        { bootCtx.raise(Mission::Safe); }
inline void goService()     { bootCtx.raise(Mission::Service); }

// --------------------------------------------------------------------- table

inline std::vector<ESP32State::ConditionPair> bootRules() {
    return {
        //  IF                    THEN            WHY
        { isFault,              recordFault },  // one crash: carry on carefully, remember it
        { faultStreakTooLong,   goSafe      },  // crash loop: stop feeding it (after recordFault!)
        { isPowerFault,         sparePower  },  // no radio on a weak supply
        { isUnclassified,       beCareful   },  // a start nobody can explain is not "normal"
        { serviceRequested,     goService   },  // only a real power-up counts - not a restart
    };
}

#endif // BOOT_RULES_H
