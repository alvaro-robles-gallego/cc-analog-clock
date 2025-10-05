#include "navigation.h"
#include "rtc_pcf85063.h"
#include "settings_manager.h"
#include "settings_screen.h"
#include "hardware/input/boot_button.h"
#include "hardware/connectivity/wifi_manager.h"
#include "connectivity/ntp_client.h"
#include <Arduino.h>

namespace navigation {

// Global state
static NavState g_nav_state;

// Cached time to avoid I2C reads every second
static rtc::Time g_cached_time = {0, 0, 0, 0, 0, 0, 0, false};
static uint32_t g_last_rtc_read_ms = 0;
static const uint32_t RTC_READ_INTERVAL_MS = 30000; // Read RTC every 30 seconds

// Timezone offset (loaded once at boot)
static int16_t g_timezone_offset_minutes = 0;

NavState& getNavState() {
    return g_nav_state;
}

bool init() {
    // Initialize navigation state
    g_nav_state.touch_x = 240;
    g_nav_state.touch_y = 240;
    g_nav_state.touch_pressed = false;
    g_nav_state.flush_count = 0;
    g_nav_state.first_frame_done = false;

    // Load timezone offset from settings
    g_timezone_offset_minutes = settings_manager::getTimezone(0);  // Default 0 = UTC
    int hours = g_timezone_offset_minutes / 60;
    int minutes = abs(g_timezone_offset_minutes % 60);
    if (minutes == 0) {
        Serial.printf("[NAVIGATION] Timezone offset: UTC%+d:00 (%d minutes)\n", hours, g_timezone_offset_minutes);
    } else {
        Serial.printf("[NAVIGATION] Timezone offset: UTC%+d:%02d (%d minutes)\n", hours, minutes, g_timezone_offset_minutes);
    }

    Serial.println("[NAVIGATION] Initialized successfully");
    return true;
}

// Boot button event handler
static void onBootButtonEvent(boot_button::Event event) {
    switch (event) {
        case boot_button::Event::SHORT_PRESS:
            Serial.println("[BOOT_BTN] Short press - Future: Toggle backlight/sleep");
            // Future: Implement screen sleep/wake toggle
            break;

        case boot_button::Event::LONG_PRESS:
            Serial.println("[BOOT_BTN] Long press - Opening settings screen");
            settings_screen::open();
            break;

        case boot_button::Event::DOUBLE_PRESS:
            Serial.println("[BOOT_BTN] Double press - Future: Screenshot or special function");
            // Future: Implement screenshot or other special function
            break;

        case boot_button::Event::PRESS_START:
            // Immediate feedback when button pressed (optional)
            break;

        case boot_button::Event::PRESS_END:
            // Button released (optional)
            break;

        default:
            break;
    }
}

void connectEventHandlers() {
    // Register boot button callback
    boot_button::setEventCallback(onBootButtonEvent);
    Serial.println("[NAVIGATION] Boot button event handler registered");
}

// Clock timer callback - updates clock hands every second
void clockTimerCallback(lv_timer_t*) {
    ui_manager::UIState& ui = ui_manager::getUIState();

    uint32_t now = millis();

    // Weekday names for date display (0=Sunday)
    static const char* WEEKDAY_NAMES[] = {"SUN", "MON", "TUE", "WED", "THU", "FRI", "SAT"};

    // Read RTC only every 30 seconds to avoid I2C blocking
    if (now - g_last_rtc_read_ms >= RTC_READ_INTERVAL_MS || !g_cached_time.valid) {
        rtc::Time rtc_data;
        if (rtc::read(rtc_data) && rtc_data.valid) {
            g_cached_time = rtc_data;
            g_last_rtc_read_ms = now;
            // Logging removed from timer callback to prevent timing irregularities (001.md Issue #1)
            // Serial.printf("[CLOCK] RTC sync: %02d:%02d:%02d\n",
            //              rtc_data.hour, rtc_data.minute, rtc_data.second);
        } else if (!g_cached_time.valid) {
            // First time init failed, use default
            g_cached_time.hour = 10;
            g_cached_time.minute = 10;
            g_cached_time.second = 0;
            g_cached_time.valid = true;
            g_last_rtc_read_ms = now;
        }
    } else {
        // Increment cached time locally (no I2C operation!)
        g_cached_time.second++;

        // Handle rollovers
        if (g_cached_time.second >= 60) {
            g_cached_time.second = 0;
            g_cached_time.minute++;

            if (g_cached_time.minute >= 60) {
                g_cached_time.minute = 0;
                g_cached_time.hour++;

                if (g_cached_time.hour >= 24) {
                    g_cached_time.hour = 0;
                }
            }
        }
    }

    // Use cached time for display (zero I2C overhead!)
    rtc::Time& time_data = g_cached_time;

    // RTC is now updated with LOCAL time from NTP (POSIX timezone handles DST automatically)
    // No timezone offset needed - display RTC time directly
    int display_hour = time_data.hour;
    int display_minute = time_data.minute;
    int display_second = time_data.second;

    // Only update display if second has changed (avoid redundant redraws)
    static uint8_t last_second = 255;
    if (display_second == last_second) {
        return; // No change, skip redraw
    }
    last_second = display_second;

    // Calculate angles for clock hands using display time (with timezone offset applied)
    // Hour: 30 degrees per hour + 0.5 degrees per minute
    // Minute: 6 degrees per minute
    // Second: 6 degrees per second
    float hour_angle = (display_hour % 12) * 30.0f + display_minute * 0.5f;
    float minute_angle = display_minute * 6.0f;
    float second_angle = display_second * 6.0f;

    // Convert to LVGL angle units (tenths of degrees)
    int16_t hour_angle_lvgl = (int16_t)(hour_angle * 10.0f);
    int16_t minute_angle_lvgl = (int16_t)(minute_angle * 10.0f);
    int16_t second_angle_lvgl = (int16_t)(second_angle * 10.0f);

    // Update clock hands with proper angles
    if (ui.clock_hour_hand) {
        lv_img_set_angle(ui.clock_hour_hand, hour_angle_lvgl);
        lv_obj_invalidate(ui.clock_hour_hand);  // Invalidate only hour hand area
    }

    if (ui.clock_minute_hand) {
        lv_img_set_angle(ui.clock_minute_hand, minute_angle_lvgl);
        lv_obj_invalidate(ui.clock_minute_hand);  // Invalidate only minute hand area
    }

    // Seconds hand (red rectangle uses transform rotation, not image rotation)
    if (ui.clock_second_hand) {
        lv_obj_set_style_transform_angle(ui.clock_second_hand, second_angle_lvgl, 0);

        // Invalidate sweep area for rotating second hand (200px radius from center at 240,240)
        // Standard invalidation doesn't account for rotation, causing ghosting
        lv_area_t sweep_area;
        sweep_area.x1 = 240 - 210;  // Center X - radius - margin
        sweep_area.y1 = 240 - 210;  // Center Y - radius - margin
        sweep_area.x2 = 240 + 210;  // Center X + radius + margin
        sweep_area.y2 = 240 + 210;  // Center Y + radius + margin
        lv_obj_invalidate_area(ui.screen_clock, &sweep_area);
    }

    // NOTE: Removed full screen invalidation - now only invalidating changed objects
    // This significantly reduces redraw area and improves performance

    // ========================================================================
    // Date Display Widget Update (WiFi+NTP only)
    // ========================================================================
    // Only show date when WiFi is connected AND NTP sync is successful
    bool should_show_date = wifi_manager::isConnected() &&
                           (ntp_client::getSyncResult() == ntp_client::SyncResult::SUCCESS);

    if (ui.date_bezel) {  // Control bezel visibility (which contains the window)
        if (should_show_date) {
            // Show date widget if hidden
            if (lv_obj_has_flag(ui.date_bezel, LV_OBJ_FLAG_HIDDEN)) {
                lv_obj_clear_flag(ui.date_bezel, LV_OBJ_FLAG_HIDDEN);
            }

            // Update date only when day changes (optimize redraws)
            static uint8_t last_day = 255;
            static uint8_t last_wday = 255;

            if (time_data.day != last_day || time_data.wday != last_wday) {
                // Update weekday (top half - black text on white)
                if (ui.date_weekday && time_data.wday >= 0 && time_data.wday <= 6) {
                    lv_label_set_text(ui.date_weekday, WEEKDAY_NAMES[time_data.wday]);
                }

                // Update day of month (bottom half - white text on black)
                if (ui.date_day) {
                    char day_str[3];
                    snprintf(day_str, sizeof(day_str), "%d", time_data.day);
                    lv_label_set_text(ui.date_day, day_str);
                }

                last_day = time_data.day;
                last_wday = time_data.wday;
            }
        } else {
            // Hide date widget when WiFi or NTP is not available
            if (!lv_obj_has_flag(ui.date_bezel, LV_OBJ_FLAG_HIDDEN)) {
                lv_obj_add_flag(ui.date_bezel, LV_OBJ_FLAG_HIDDEN);
            }
        }
    }
}

} // namespace navigation