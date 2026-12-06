/**
 * @file    BlackBox.h
 * @brief   A flight recorder: a Print target that writes into RTC memory.
 * @version 2.3.0
 *
 * The text survives crashes, watchdog resets, software restarts and deep
 * sleep. It is lost only when power is lost. No flash wear, no file system.
 */

#ifndef BLACK_BOX_H
#define BLACK_BOX_H

#include <Arduino.h>

struct BlackBoxMemory {
    uint32_t magic;
    uint16_t head;             // next write position
    uint16_t used;             // number of valid bytes
    uint32_t bootNo;
    char     text[1024];
};

RTC_NOINIT_ATTR static BlackBoxMemory blackBoxMemory;

class BlackBox : public Print {
public:
    /// Call once per start. Returns the number of this start since power-up.
    uint32_t begin() {
        if (blackBoxMemory.magic != MAGIC || blackBoxMemory.head >= SIZE || blackBoxMemory.used > SIZE) {
            erase();
        }
        return ++blackBoxMemory.bootNo;
    }

    void erase() {
        blackBoxMemory.magic  = MAGIC;
        blackBoxMemory.head   = 0;
        blackBoxMemory.used   = 0;
        blackBoxMemory.bootNo = 0;
    }

    /// Optional second target, e.g. &Serial while a developer is connected.
    void alsoPrintTo(Print* mirror) { mirror_ = mirror; }

    size_t write(uint8_t c) override {
        blackBoxMemory.text[blackBoxMemory.head] = (char)c;
        blackBoxMemory.head = (uint16_t)((blackBoxMemory.head + 1) % SIZE);
        if (blackBoxMemory.used < SIZE) blackBoxMemory.used++;
        if (mirror_) mirror_->write(c);
        return 1;
    }

    /// Oldest entry first.
    void dumpTo(Print& out) const {
        const uint16_t start = (uint16_t)((blackBoxMemory.head + SIZE - blackBoxMemory.used) % SIZE);
        for (uint16_t i = 0; i < blackBoxMemory.used; i++) {
            out.write((uint8_t)blackBoxMemory.text[(start + i) % SIZE]);
        }
    }

private:
    static constexpr uint32_t MAGIC = 0xB1ACB0C5;
    static constexpr uint16_t SIZE  = sizeof(blackBoxMemory.text);
    Print* mirror_ = nullptr;
};

#endif // BLACK_BOX_H
