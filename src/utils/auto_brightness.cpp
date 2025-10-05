#include "auto_brightness.h"
#include "backlight.h"
#include "rtc_pcf85063.h"
#include "settings_manager.h"
#include <Arduino.h>

namespace auto_brightness {

// Module state
static Config g_config;
static Mode g_current_mode = Mode::OFF;
static uint32_t g_boost_start_time = 0;
static bool g_initialized = false;

// Helper: Convert percentage to backlight value (0-255)
static uint8_t percentToBacklight(uint8_t percent) {
    if (percent < 1) percent = 1;    // Enforce minimum (1% for night mode)
    if (percent > 100) percent = 100;
    return (percent * 255) / 100;
}

// Helper: Check if current hour is in night mode range
static bool isNightHour(uint8_t hour) {
    // Handle wrap-around (e.g., night_start=0, night_end=6)
    if (g_config.night_start_hour < g_config.night_end_hour) {
        // Normal range (e.g., 0am to 6am)
        return (hour >= g_config.night_start_hour && hour < g_config.night_end_hour);
    } else {
        // Wrap-around range (shouldn't happen with default 0-6 but support it)
        return (hour >= g_config.night_start_hour || hour < g_config.night_end_hour);
    }
}

// Helper: Check if in evening dimming period (8pm-midnight)
static bool isEveningHour(uint8_t hour) {
    return (hour >= g_config.evening_start_hour && hour < 24);
}

// Helper: Calculate gradual dimming for evening hours
// From 8pm (20:00) to midnight (00:00) - 4 hour period
// Gradually dims from day_brightness to night_brightness
static uint8_t calculateEveningBrightness(uint8_t hour) {
    // Calculate hours into evening period (0-3 for 20:00-23:59)
    uint8_t hours_into_evening = hour - g_config.evening_start_hour;

    // Total evening hours (20, 21, 22, 23 = 4 steps)
    const uint8_t total_evening_hours = 24 - g_config.evening_start_hour;

    // Linear interpolation from day brightness to night brightness
    // At 8pm: 100% of day brightness
    // At 9pm: 75% of day brightness
    // At 10pm: 50% of day brightness
    // At 11pm: 25% of day brightness
    // At midnight: night brightness (1%)

    int brightness_range = g_config.day_brightness_percent - g_config.night_brightness_percent;
    int reduction = (brightness_range * hours_into_evening) / total_evening_hours;
    int current_brightness = g_config.day_brightness_percent - reduction;

    // Clamp to valid range
    if (current_brightness < g_config.night_brightness_percent) {
        current_brightness = g_config.night_brightness_percent;
    }
    if (current_brightness > g_config.day_brightness_percent) {
        current_brightness = g_config.day_brightness_percent;
    }

    return (uint8_t)current_brightness;
}

// Helper: Apply brightness based on current mode
static void applyBrightness() {
    static uint8_t last_evening_hour = 255;  // Track evening hour for logging
    uint8_t target_percent;

    switch (g_current_mode) {
        case Mode::DAY_MODE:
            target_percent = g_config.day_brightness_percent;
            last_evening_hour = 255;  // Reset evening tracker
            break;

        case Mode::EVENING_MODE: {
            // Get current hour for evening calculation
            rtc::Time current_time;
            if (rtc::read(current_time) && current_time.valid) {
                target_percent = calculateEveningBrightness(current_time.hour);
                // Only log when hour changes to avoid spam
                if (current_time.hour != last_evening_hour) {
                    Serial.printf("[AUTO_BRIGHTNESS] Evening mode - hour %d: %d%%\n",
                                  current_time.hour, target_percent);
                    last_evening_hour = current_time.hour;
                }
            } else {
                target_percent = g_config.day_brightness_percent;  // Fallback
            }
            break;
        }

        case Mode::NIGHT_MODE_DIM:
            target_percent = g_config.night_brightness_percent;
            last_evening_hour = 255;  // Reset evening tracker
            break;

        case Mode::NIGHT_MODE_BOOSTED:
            target_percent = g_config.temp_boost_percent;
            break;

        case Mode::OFF:
        default:
            // Don't change brightness when disabled
            return;
    }

    uint8_t backlight_value = percentToBacklight(target_percent);
    backlight::set(backlight_value);

    if (g_current_mode != Mode::EVENING_MODE || last_evening_hour == 255) {
        Serial.printf("[AUTO_BRIGHTNESS] Mode: %d, Brightness: %d%% (raw: %d)\n",
                      (int)g_current_mode, target_percent, backlight_value);
    }
}

bool init(const Config& cfg) {
    g_config = cfg;
    g_initialized = true;

    // Load saved settings from NVS
    g_config.enabled = settings_manager::getAutoBrightnessEnabled(false);
    g_config.night_brightness_percent = settings_manager::getNightBrightness(1);  // Default 1%
    g_config.day_brightness_percent = settings_manager::getBrightness(200) * 100 / 255;  // Convert from raw

    if (g_config.enabled) {
        Serial.println("[AUTO_BRIGHTNESS] Initialized (ENABLED)");
        Serial.printf("  Day: %d%%, Night: %d%%, Boost: %d%% for %dms\n",
                      g_config.day_brightness_percent,
                      g_config.night_brightness_percent,
                      g_config.temp_boost_percent,
                      g_config.boost_duration_ms);
        Serial.printf("  Schedule: %02d:00 to %02d:00\n",
                      g_config.night_start_hour,
                      g_config.night_end_hour);

        // Do initial update
        update();
    } else {
        Serial.println("[AUTO_BRIGHTNESS] Initialized (DISABLED)");
        g_current_mode = Mode::OFF;
    }

    return true;
}

void update() {
    if (!g_initialized || !g_config.enabled) {
        g_current_mode = Mode::OFF;
        return;
    }

    // Read current time from RTC
    rtc::Time current_time;
    if (!rtc::read(current_time) || !current_time.valid) {
        Serial.println("[AUTO_BRIGHTNESS] ERROR: Cannot read RTC time");
        return;
    }

    // Determine current time period
    bool is_night = isNightHour(current_time.hour);
    bool is_evening = isEveningHour(current_time.hour);

    // Handle boost timeout
    if (g_current_mode == Mode::NIGHT_MODE_BOOSTED) {
        uint32_t elapsed = millis() - g_boost_start_time;
        if (elapsed >= g_config.boost_duration_ms) {
            // Boost expired, return to dim
            Serial.println("[AUTO_BRIGHTNESS] Boost expired, returning to dim");
            g_current_mode = Mode::NIGHT_MODE_DIM;
            applyBrightness();
        }
        return;  // Don't change mode while boosted
    }

    // Update mode based on time
    Mode new_mode;
    if (is_night) {
        new_mode = Mode::NIGHT_MODE_DIM;
    } else if (is_evening) {
        new_mode = Mode::EVENING_MODE;
    } else {
        new_mode = Mode::DAY_MODE;
    }

    // Apply brightness if mode changed OR if in evening mode (gradual change)
    if (new_mode != g_current_mode) {
        g_current_mode = new_mode;
        applyBrightness();

        const char* mode_name;
        if (is_night) mode_name = "NIGHT";
        else if (is_evening) mode_name = "EVENING";
        else mode_name = "DAY";

        Serial.printf("[AUTO_BRIGHTNESS] Mode changed: %s at %02d:%02d\n",
                      mode_name, current_time.hour, current_time.minute);
    } else if (g_current_mode == Mode::EVENING_MODE) {
        // In evening mode, reapply brightness every update to handle hourly steps
        applyBrightness();
    }
}

void onTouch() {
    if (!g_initialized || !g_config.enabled) {
        return;
    }

    // Only boost if currently in dimmed night mode
    if (g_current_mode == Mode::NIGHT_MODE_DIM) {
        Serial.println("[AUTO_BRIGHTNESS] Touch detected in night mode - activating boost");
        g_current_mode = Mode::NIGHT_MODE_BOOSTED;
        g_boost_start_time = millis();
        applyBrightness();
    } else if (g_current_mode == Mode::NIGHT_MODE_BOOSTED) {
        // Reset boost timer on subsequent touches
        g_boost_start_time = millis();
        Serial.println("[AUTO_BRIGHTNESS] Touch in boosted mode - resetting timer");
    }
}

bool isNightMode() {
    return (g_current_mode == Mode::NIGHT_MODE_DIM ||
            g_current_mode == Mode::NIGHT_MODE_BOOSTED);
}

bool isBoosted() {
    return (g_current_mode == Mode::NIGHT_MODE_BOOSTED);
}

Mode getMode() {
    return g_current_mode;
}

void setEnabled(bool enabled) {
    if (!g_initialized) return;

    g_config.enabled = enabled;
    settings_manager::saveAutoBrightnessEnabled(enabled);

    if (enabled) {
        Serial.println("[AUTO_BRIGHTNESS] Enabled");
        update();  // Apply immediately
    } else {
        Serial.println("[AUTO_BRIGHTNESS] Disabled");
        g_current_mode = Mode::OFF;
        // Restore manual brightness
        uint8_t manual_brightness = settings_manager::getBrightness(200);
        backlight::set(manual_brightness);
    }
}

bool isEnabled() {
    return g_config.enabled;
}

void setConfig(const Config& cfg) {
    g_config = cfg;

    // Save to NVS
    settings_manager::saveAutoBrightnessEnabled(cfg.enabled);
    settings_manager::saveNightBrightness(cfg.night_brightness_percent);

    Serial.println("[AUTO_BRIGHTNESS] Configuration updated");
    if (cfg.enabled) {
        update();  // Apply immediately
    }
}

Config getConfig() {
    return g_config;
}

} // namespace auto_brightness
