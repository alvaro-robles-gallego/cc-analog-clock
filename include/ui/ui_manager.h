#ifndef UI_MANAGER_H
#define UI_MANAGER_H

#include <lvgl.h>
#include "system_config.h"

namespace ui_manager {

// UI Configuration - uses central system configuration with override capability
struct Config {
    int screen_width = system_config::display::SCREEN_WIDTH;
    int screen_height = system_config::display::SCREEN_HEIGHT;
    int header_height = system_config::ui::HEADER_HEIGHT;
    int circle_radius = system_config::display::SCREEN_WIDTH / 2;  // Half screen width
    int safe_margin = system_config::ui::SAFE_MARGIN;
    const lv_font_t* font = &lv_font_montserrat_14;
};

// UI State - holds references to all UI objects
struct UIState {
    // Screens
    lv_obj_t* screen_loading = nullptr;  // Loading screen
    lv_obj_t* loading_label = nullptr;   // Loading text label
    lv_obj_t* screen_clock = nullptr;    // Main clock screen
    lv_obj_t* screen_settings = nullptr; // Settings screen

    // Clock screen elements
    lv_obj_t* clock_face = nullptr;
    lv_obj_t* clock_canvas = nullptr;        // Pre-rendered background (bg + body)
    lv_obj_t* clock_second_hand = nullptr;
    lv_obj_t* clock_minute_hand = nullptr;
    lv_obj_t* clock_hour_hand = nullptr;
    lv_obj_t* btn_settings = nullptr;        // Settings button

    // Date display widget (only visible when WiFi+NTP active)
    lv_obj_t* date_bezel = nullptr;          // Outer silver bezel frame
    lv_obj_t* date_window = nullptr;         // Inner container for date display
    lv_obj_t* date_weekday = nullptr;        // Day of week label (MON-SUN)
    lv_obj_t* date_day = nullptr;            // Day of month label (1-31)

    // Settings screen elements
    lv_obj_t* settings_tabview = nullptr;    // Tabview container
    lv_obj_t* settings_tab_time = nullptr;   // Time & Timezone tab
    lv_obj_t* settings_tab_wifi = nullptr;   // WiFi tab
    lv_obj_t* settings_tab_display = nullptr;// Display tab
    lv_obj_t* settings_tab_about = nullptr;  // About tab

    // Timers
    lv_timer_t* clock_timer = nullptr;
};

// Initialize the UI system and create all screens
bool init(const Config& config = Config{});

// Get reference to UI state (for external access to UI objects)
UIState& getUIState();

// Screen creation functions
void createLoadingScreen();
void updateLoadingText(const char* text);
void createClockScreen();

// Memory management functions
void stopAllTimers();

} // namespace ui_manager

#endif // UI_MANAGER_H