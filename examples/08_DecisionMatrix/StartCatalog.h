/**
 * @file    StartCatalog.h
 * @brief   Every way this chip and this ESP-IDF version can start.
 * @version 2.3.0
 *
 * Reset reasons that only exist in newer ESP-IDF versions are guarded by
 * the library's generated ESP32STATE_HAS_RESET_* macros. The catalog grows
 * with the toolchain - and so does the matrix.
 */

#ifndef START_CATALOG_H
#define START_CATALOG_H

#include <ESP32State.h>
#include "BootSource.h"

struct CatalogEntry {
    const char*       name;
    bootsource::Start start;
};

inline std::vector<CatalogEntry> startCatalog() {
    const esp_sleep_source_t none = ESP_SLEEP_WAKEUP_UNDEFINED;

    std::vector<CatalogEntry> c = {
        { "POWERON",              { ESP_RST_POWERON,   none } },
        { "EXT (reset pin)",      { ESP_RST_EXT,       none } },
        { "SW (restart)",         { ESP_RST_SW,        none } },
        { "PANIC",                { ESP_RST_PANIC,     none } },
        { "INT_WDT",              { ESP_RST_INT_WDT,   none } },
        { "TASK_WDT",             { ESP_RST_TASK_WDT,  none } },
        { "WDT (other watchdog)", { ESP_RST_WDT,       none } },
        { "BROWNOUT",             { ESP_RST_BROWNOUT,  none } },
        { "SDIO",                 { ESP_RST_SDIO,      none } },
        { "UNKNOWN",              { ESP_RST_UNKNOWN,   none } },
    };

#if ESP32STATE_HAS_RESET_USB
    c.push_back({ "USB",        { ESP_RST_USB,        none } });
#endif
#if ESP32STATE_HAS_RESET_JTAG
    c.push_back({ "JTAG",       { ESP_RST_JTAG,       none } });
#endif
#if ESP32STATE_HAS_RESET_EFUSE
    c.push_back({ "EFUSE",      { ESP_RST_EFUSE,      none } });
#endif
#if ESP32STATE_HAS_RESET_PWR_GLITCH
    c.push_back({ "PWR_GLITCH", { ESP_RST_PWR_GLITCH, none } });
#endif
#if ESP32STATE_HAS_RESET_CPU_LOCKUP
    c.push_back({ "CPU_LOCKUP", { ESP_RST_CPU_LOCKUP, none } });
#endif

    c.push_back({ "DEEPSLEEP + TIMER",    { ESP_RST_DEEPSLEEP, ESP_SLEEP_WAKEUP_TIMER    } });
    c.push_back({ "DEEPSLEEP + EXT0",     { ESP_RST_DEEPSLEEP, ESP_SLEEP_WAKEUP_EXT0     } });
    c.push_back({ "DEEPSLEEP + EXT1",     { ESP_RST_DEEPSLEEP, ESP_SLEEP_WAKEUP_EXT1     } });
    c.push_back({ "DEEPSLEEP + GPIO",     { ESP_RST_DEEPSLEEP, ESP_SLEEP_WAKEUP_GPIO     } });
    c.push_back({ "DEEPSLEEP + TOUCHPAD", { ESP_RST_DEEPSLEEP, ESP_SLEEP_WAKEUP_TOUCHPAD } });
    c.push_back({ "DEEPSLEEP + ULP",      { ESP_RST_DEEPSLEEP, ESP_SLEEP_WAKEUP_ULP      } });

    return c;
}

#endif // START_CATALOG_H
