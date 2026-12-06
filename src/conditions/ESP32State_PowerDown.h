/**
 * @file    ESP32State_PowerDown.h
 * @brief   Apply a power-domain plan before deep sleep and report what the chip refused.
 * @version 2.3.0
 *
 * The plan is yours: which domain stays on and which goes off depends on the
 * board, not on this library. The domains that exist differ per chip
 * (esp_sleep_pd_domain_t); name only those your chip has.
 *
 *   ESP32StateDefaults::applyPowerDownPlan({
 *       { ESP_PD_DOMAIN_XTAL, ESP_PD_OPTION_OFF, "XTAL" },
 *   });
 */

#ifndef ESP32STATE_POWERDOWN_H
#define ESP32STATE_POWERDOWN_H

#include "../ESP32State.h"

namespace ESP32StateDefaults {

struct PowerDomainSetting {
    esp_sleep_pd_domain_t domain;
    esp_sleep_pd_option_t option;
    const char*           name;     ///< for the log line
};

/**
 * @brief Applies every setting of the plan, then reports each refused one.
 * @return matched = number of settings the chip refused (0 = plan applied).
 *
 * The settings are applied first, in a plain loop. The rules that follow
 * only read the outcome, so they stay free of side effects.
 */
inline ESP32State::AnalysisResult applyPowerDownPlan(const std::vector<PowerDomainSetting>& plan) {
    std::vector<esp_err_t> outcome;
    outcome.reserve(plan.size());
    for (const PowerDomainSetting& setting : plan) {
        outcome.push_back(esp_sleep_pd_config(setting.domain, setting.option));
    }

    ESP32State report({}, [] {
        ESP32STATE_LOG(ESP32State::LogLevel::INFO, "Power-down plan applied.");
    });
    for (size_t i = 0; i < plan.size(); i++) {
        const char* const name = plan[i].name;
        const esp_err_t   err  = outcome[i];
        report.addCondition(
            [err] { return err != ESP_OK; },
            [name, err] {
                ESP32STATE_LOG(ESP32State::LogLevel::ERROR, "Power-down setting for %s refused (0x%X).",
                               name, (unsigned)err);
            });
    }
    return report.analyze();
}

} // namespace ESP32StateDefaults

#endif // ESP32STATE_POWERDOWN_H
