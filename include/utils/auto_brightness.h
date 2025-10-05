#pragma once
#include <Arduino.h>

/**
 * @file auto_brightness.h
 * @brief Time-based automatic brightness control with smart touch boost
 *
 * Features:
 * - Day/Night mode based on RTC time
 * - Configurable night brightness (default 10%)
 * - Smart touch boost: First touch in night mode temporarily increases brightness
 * - Configurable night schedule (default: midnight to 6am)
 * - Settings persist in NVS
 */

namespace auto_brightness {

/**
 * @brief Auto-brightness configuration
 */
struct Config {
    bool enabled = false;                    ///< Enable/disable auto-brightness
    uint8_t night_brightness_percent = 1;    ///< Night mode brightness (1-50%, default 1%)
    uint8_t day_brightness_percent = 78;     ///< Day mode brightness (saved manual setting)
    uint8_t night_start_hour = 0;            ///< Full night mode start (0-23, default 0 = midnight)
    uint8_t night_end_hour = 6;              ///< Night mode end (0-23, default 6 = 6am)
    uint8_t evening_start_hour = 20;         ///< Evening dimming start (default 20 = 8pm)
    uint8_t temp_boost_percent = 40;         ///< Temporary boost brightness on touch (%)
    uint32_t boost_duration_ms = 30000;      ///< Boost duration in milliseconds (default 30s)
};

/**
 * @brief Auto-brightness operating modes
 */
enum class Mode {
    DAY_MODE,              ///< Daytime: use day_brightness_percent
    EVENING_MODE,          ///< Evening (8pm-midnight): gradual dimming
    NIGHT_MODE_DIM,        ///< Night mode: dimmed to night_brightness_percent
    NIGHT_MODE_BOOSTED,    ///< Night mode: temporarily boosted after touch
    OFF                    ///< Auto-brightness disabled
};

/**
 * @brief Initialize auto-brightness system
 * @param cfg Configuration structure
 * @return true if initialization successful
 */
bool init(const Config& cfg);

/**
 * @brief Update auto-brightness state (call periodically, e.g., every second)
 *
 * Checks RTC time, determines day/night mode, manages boost timer,
 * and updates backlight accordingly.
 */
void update();

/**
 * @brief Handle touch event (call on any screen touch)
 *
 * If in night mode dim state, this will activate temporary brightness boost.
 * Boost lasts for configured duration (default 30s) before returning to dim.
 */
void onTouch();

/**
 * @brief Check if currently in night mode (any night state)
 * @return true if night mode active (dim or boosted)
 */
bool isNightMode();

/**
 * @brief Check if currently in boosted state
 * @return true if temporarily boosted after touch
 */
bool isBoosted();

/**
 * @brief Get current operating mode
 * @return Current Mode enum value
 */
Mode getMode();

/**
 * @brief Enable or disable auto-brightness
 * @param enabled true to enable, false to disable
 */
void setEnabled(bool enabled);

/**
 * @brief Check if auto-brightness is enabled
 * @return true if enabled
 */
bool isEnabled();

/**
 * @brief Update configuration (and save to NVS)
 * @param cfg New configuration
 */
void setConfig(const Config& cfg);

/**
 * @brief Get current configuration
 * @return Current Config structure
 */
Config getConfig();

} // namespace auto_brightness
