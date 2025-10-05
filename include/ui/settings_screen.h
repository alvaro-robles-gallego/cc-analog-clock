#ifndef SETTINGS_SCREEN_H
#define SETTINGS_SCREEN_H

#include <Arduino.h>
#include <lvgl.h>

namespace settings_screen {

/**
 * @brief Create the settings screen with tabbed interface
 * Creates a full-screen settings UI with Time, WiFi, Display, and About tabs
 */
void create();

/**
 * @brief Open settings screen with animation
 * Transitions from clock screen to settings screen
 */
void open();

/**
 * @brief Close settings screen and return to clock
 * Saves any pending changes and transitions back to clock
 */
void close();

/**
 * @brief Save all settings to NVS
 * Persists current settings to non-volatile storage
 */
void saveSettings();

/**
 * @brief Load settings from NVS
 * Restores settings from non-volatile storage
 */
void loadSettings();

/**
 * @brief Update WiFi connection status display
 * Updates the status label in the WiFi tab with current connection info
 * Call periodically (e.g., every 1-2 seconds) to keep status current
 */
void updateWiFiStatus();

/**
 * @brief Update NTP sync status display
 * Updates the status label in the Time tab with current sync info
 * Call periodically (e.g., every 2-5 seconds) to keep status current
 */
void updateNTPStatus();

/**
 * @brief Get POSIX timezone string for current timezone selection
 * @return POSIX timezone string (e.g., "PST8PDT,M3.2.0,M11.1.0")
 */
String getTimezonePosix();

// Tab creation functions (internal, but exposed for modularity)
namespace tabs {
    void createTimeTab(lv_obj_t* parent);
    void createWiFiTab(lv_obj_t* parent);
    void createDisplayTab(lv_obj_t* parent);
    void createAboutTab(lv_obj_t* parent);
}

} // namespace settings_screen

#endif // SETTINGS_SCREEN_H
