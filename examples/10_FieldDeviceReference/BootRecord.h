/**
 * @file    BootRecord.h
 * @brief   The device's own service history, kept in NVS.
 * @version 2.3.0
 *
 * Three numbers answer most support tickets: how often did it start, how
 * often per class, and how many faults in a row right now.
 */

#ifndef BOOT_RECORD_H
#define BOOT_RECORD_H

#include <Arduino.h>
#include <Preferences.h>
#include "BootCause.h"

class BootRecord {
public:
    void begin() {
        nvs_.begin("bootrecord", false);
        boots_       = nvs_.getUInt("boots", 0);
        faultStreak_ = nvs_.getUInt("streak", 0);
    }

    /// Call once per start, before the rules run.
    void note(const BootCause& cause) {
        nvs_.putUInt("boots", ++boots_);
        const char* key = nameOf(cause.cls);
        nvs_.putUInt(key, nvs_.getUInt(key, 0) + 1);
    }

    void addFault()        { nvs_.putUInt("streak", ++faultStreak_); }
    void clearFaultStreak() { if (faultStreak_) nvs_.putUInt("streak", faultStreak_ = 0); }

    uint32_t boots() const       { return boots_; }
    uint32_t faultStreak() const { return faultStreak_; }
    uint32_t countOf(StartClass c) { return nvs_.getUInt(nameOf(c), 0); }

    void erase() { nvs_.clear(); boots_ = faultStreak_ = 0; }

private:
    Preferences nvs_;
    uint32_t    boots_       = 0;
    uint32_t    faultStreak_ = 0;
};

#endif // BOOT_RECORD_H
