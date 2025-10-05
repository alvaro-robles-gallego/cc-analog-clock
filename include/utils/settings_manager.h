#ifndef SETTINGS_MANAGER_H
#define SETTINGS_MANAGER_H

#include <Arduino.h>

/**
 * @file settings_manager.h
 * @brief Settings persistence using ESP32 NVS (Non-Volatile Storage)
 *
 * This module provides a clean API for saving and loading user settings
 * that persist across power cycles. Uses the ESP32 Preferences library
 * which wraps the NVS Flash API.
 *
 * Storage Architecture:
 * - Namespace "settings": timezone, display preferences
 * - Namespace "wifi": network credentials (future)
 * - Namespace "alarms": alarm configurations (future)
 *
 * Usage Pattern:
 * 1. Call init() once at boot (in main.cpp setup())
 * 2. Use get*() functions to retrieve settings (fast, cached)
 * 3. Use save*() functions when user changes settings
 * 4. No need to call end() - library handles cleanup
 */

namespace settings_manager {

/**
 * @brief Initialize settings manager
 * @return true if initialization successful, false otherwise
 *
 * Must be called before any other settings_manager functions.
 * Safe to call multiple times (subsequent calls are no-op).
 */
bool init();

// ============================================================================
// Timezone Settings
// ============================================================================

/**
 * @brief Save timezone offset to NVS
 * @param offset_minutes Timezone offset in minutes from UTC (-720 to +720)
 *                       Examples: -480 = UTC-8 (PST), 0 = UTC, +330 = UTC+5:30 (IST)
 * @return true if save successful, false otherwise
 *
 * Range: -12 hours (-720 min) to +12 hours (+720 min)
 * Supports half-hour and quarter-hour timezones
 */
bool saveTimezone(int16_t offset_minutes);

/**
 * @brief Get timezone offset from NVS
 * @param default_val Default value if not found (default: 0 = UTC)
 * @return Timezone offset in minutes from UTC
 *
 * Returns saved value, or default_val if never saved
 */
int16_t getTimezone(int16_t default_val = 0);

// ============================================================================
// WiFi Settings (M3.3)
// ============================================================================

/**
 * @brief Save WiFi credentials to NVS
 * @param ssid Network SSID (max 32 characters)
 * @param password Network password (max 64 characters)
 * @return true if save successful, false otherwise
 *
 * WARNING: Credentials stored in PLAIN TEXT
 * Physical access to device = access to credentials
 */
bool saveWiFi(const String& ssid, const String& password);

/**
 * @brief Load WiFi credentials from NVS
 * @param ssid Output parameter for SSID
 * @param password Output parameter for password
 * @return true if credentials found, false otherwise
 */
bool getWiFi(String& ssid, String& password);

/**
 * @brief Check if WiFi credentials are saved
 * @return true if credentials exist in NVS
 */
bool hasWiFi();

/**
 * @brief Clear WiFi credentials from NVS
 * @return true if successful
 *
 * Use this for "Forget Network" functionality
 */
bool clearWiFi();

// ============================================================================
// NTP Settings (M3.4)
// ============================================================================

/**
 * @brief Save NTP auto-sync enabled state to NVS
 * @param enabled true to enable auto-sync, false to disable
 * @return true if save successful, false otherwise
 */
bool saveNTPAutoSync(bool enabled);

/**
 * @brief Get NTP auto-sync enabled state from NVS
 * @param default_val Default value if not found (default: false)
 * @return true if auto-sync enabled, false otherwise
 */
bool getNTPAutoSync(bool default_val = false);

// ============================================================================
// Display Settings
// ============================================================================

/**
 * @brief Save display brightness to NVS
 * @param level Brightness level (0-255)
 * @return true if save successful, false otherwise
 */
bool saveBrightness(uint8_t level);

/**
 * @brief Get display brightness from NVS
 * @param default_val Default value if not found (default: 200)
 * @return Brightness level (0-255)
 */
uint8_t getBrightness(uint8_t default_val = 200);

/**
 * @brief Save auto-brightness enabled state to NVS
 * @param enabled true to enable, false to disable
 * @return true if save successful
 */
bool saveAutoBrightnessEnabled(bool enabled);

/**
 * @brief Get auto-brightness enabled state from NVS
 * @param default_val Default value if not found (default: false)
 * @return true if enabled
 */
bool getAutoBrightnessEnabled(bool default_val = false);

/**
 * @brief Save night brightness level to NVS
 * @param level Night brightness percentage (1-50%)
 * @return true if save successful
 */
bool saveNightBrightness(uint8_t level);

/**
 * @brief Get night brightness level from NVS
 * @param default_val Default value if not found (default: 1%)
 * @return Night brightness percentage (1-50%)
 */
uint8_t getNightBrightness(uint8_t default_val = 1);

// Future display settings:
// bool saveDateFormat(uint8_t format);
// uint8_t getDateFormat(uint8_t default_val = 0);

// ============================================================================
// Diagnostic/Utility Functions
// ============================================================================

/**
 * @brief Clear all settings (factory reset)
 * @return true if successful
 *
 * WARNING: This erases ALL saved settings!
 * Use only for factory reset or troubleshooting.
 */
bool clearAll();

/**
 * @brief Print all current settings to Serial
 *
 * For debugging and diagnostics
 */
void printSettings();

} // namespace settings_manager

#endif // SETTINGS_MANAGER_H
