#include "ui_manager.h"
#include "settings_screen.h"
#include "system_config.h"
#include "assets/hand_hour.h"
#include "assets/hand_min.h"
#include <Arduino.h>
#include <FFat.h>
#include <cmath>

// Forward declaration for settings button callback
static void onSettingsButtonClicked(lv_event_t* e);

namespace ui_manager {

// Global state
static Config g_config;
static UIState g_ui_state;

UIState& getUIState() {
    return g_ui_state;
}

bool init(const Config& config) {
    g_config = config;

    // Create loading screen first
    createLoadingScreen();

    // Load loading screen to show immediately
    if (g_ui_state.screen_loading) {
        lv_scr_load(g_ui_state.screen_loading);
        Serial.println("[UI] Loading screen displayed");
    }

    return true;
}

void createLoadingScreen() {
    if (g_ui_state.screen_loading) return; // Already created

    Serial.println("[UI] Creating loading screen...");

    // Create loading screen with black background
    g_ui_state.screen_loading = lv_obj_create(NULL);
    lv_obj_set_style_bg_color(g_ui_state.screen_loading, lv_color_hex(0x000000), 0);
    lv_obj_set_style_bg_opa(g_ui_state.screen_loading, LV_OPA_COVER, 0);

    // Create centered white text label
    g_ui_state.loading_label = lv_label_create(g_ui_state.screen_loading);
    lv_label_set_text(g_ui_state.loading_label, "Loading...");
    lv_obj_set_style_text_color(g_ui_state.loading_label, lv_color_hex(0xFFFFFF), 0);
    lv_obj_set_style_text_font(g_ui_state.loading_label, &lv_font_montserrat_14, 0);
    lv_obj_align(g_ui_state.loading_label, LV_ALIGN_CENTER, 0, 0);

    Serial.println("[UI] Loading screen created");
}

void updateLoadingText(const char* text) {
    if (g_ui_state.loading_label) {
        lv_label_set_text(g_ui_state.loading_label, text);
        Serial.printf("[UI] Loading text updated: %s\n", text);
    }
}

void createClockScreen() {
    if (g_ui_state.screen_clock) return; // Already created

    // Create screen with black background
    g_ui_state.screen_clock = lv_obj_create(NULL);
    lv_obj_set_style_bg_color(g_ui_state.screen_clock, lv_color_hex(0x000000), 0);
    lv_obj_set_style_bg_opa(g_ui_state.screen_clock, LV_OPA_COVER, 0);

    const int screen_size = g_config.screen_width;  // 480x480
    const int img_center = screen_size / 2;  // 240 (pivot relative to image)

    Serial.println("[UI] Creating clock layers...");

    // Layer 1: Background
    Serial.println("[UI] Layer 1: Background...");
    lv_obj_t* img_bg = lv_img_create(g_ui_state.screen_clock);
    if (!img_bg) {
        Serial.println("[UI] ERROR: Failed to create background object");
        return;
    }
    lv_obj_set_pos(img_bg, 0, 0);
    lv_obj_set_size(img_bg, LV_SIZE_CONTENT, LV_SIZE_CONTENT);
    lv_img_set_src(img_bg, "F:/clock_bg.bin");
    lv_obj_add_flag(img_bg, LV_OBJ_FLAG_IGNORE_LAYOUT);
    Serial.println("[UI] Background layer created");

    // Layer 2: Body
    Serial.println("[UI] Layer 2: Body...");
    lv_obj_t* img_body = lv_img_create(g_ui_state.screen_clock);
    if (!img_body) {
        Serial.println("[UI] ERROR: Failed to create body object");
        return;
    }
    lv_obj_set_pos(img_body, 0, 0);
    lv_obj_set_size(img_body, LV_SIZE_CONTENT, LV_SIZE_CONTENT);
    lv_img_set_src(img_body, "F:/clock_body.bin");
    lv_obj_add_flag(img_body, LV_OBJ_FLAG_IGNORE_LAYOUT);
    Serial.println("[UI] Body layer created");

    // Layer 3: Full-screen touch area for settings (behind hands)
    Serial.println("[UI] Layer 3: Full-screen touch area...");
    lv_obj_t* touch_area = lv_obj_create(g_ui_state.screen_clock);
    lv_obj_set_size(touch_area, 480, 480);  // Full screen
    lv_obj_set_pos(touch_area, 0, 0);
    lv_obj_set_style_bg_opa(touch_area, LV_OPA_TRANSP, 0);  // Fully transparent
    lv_obj_set_style_border_width(touch_area, 0, 0);  // No border
    lv_obj_add_event_cb(touch_area, onSettingsButtonClicked, LV_EVENT_CLICKED, NULL);
    Serial.println("[UI] Full-screen touch area created (tap anywhere for settings)");

    // Layer 3.5: Reserved UI space (left side) - Hidden placeholder for future features
    // Note: This area at (120, 240) is validated as "clear space" - available for widgets/icons
    Serial.println("[UI] Layer 3.5: Reserved UI space (hidden placeholder)...");
    g_ui_state.btn_settings = lv_obj_create(g_ui_state.screen_clock);
    lv_obj_set_size(g_ui_state.btn_settings, 50, 50);
    lv_obj_set_pos(g_ui_state.btn_settings, 120 - 25, 240 - 25);  // Centered at (120, 240)
    lv_obj_set_style_bg_opa(g_ui_state.btn_settings, LV_OPA_TRANSP, 0);  // Fully transparent (hidden)
    lv_obj_set_style_bg_color(g_ui_state.btn_settings, lv_color_hex(0x0000FF), 0);  // Blue (when visible)
    lv_obj_set_style_border_width(g_ui_state.btn_settings, 0, 0);  // No border
    lv_obj_set_style_radius(g_ui_state.btn_settings, 0, 0);  // Square (no rounding)
    lv_obj_clear_flag(g_ui_state.btn_settings, LV_OBJ_FLAG_CLICKABLE);  // Not clickable
    lv_obj_add_flag(g_ui_state.btn_settings, LV_OBJ_FLAG_HIDDEN);  // Hidden - preserves layout space
    Serial.println("[UI] Reserved UI space created (50x50 @ 120,240 - hidden, available for future use)");

    // Layer 3.6: Date display widget (right side, replaces green square)
    // Only visible when WiFi+NTP active - styled like vintage clock date window
    // Side-by-side layout: "MON 5" (100x40px) with silver bezel frame
    Serial.println("[UI] Layer 3.6: Date display widget with silver bezel...");

    // Outer silver bezel frame (watch-style metal frame)
    // Sized to exactly fit inner window with border (no gap)
    g_ui_state.date_bezel = lv_obj_create(g_ui_state.screen_clock);
    lv_obj_set_size(g_ui_state.date_bezel, 105 + 6, 40 + 6);  // Inner + 2×3px border = 111×46
    lv_obj_set_pos(g_ui_state.date_bezel, 292, 217);  // 5px left (was 297) to keep centered
    lv_obj_set_style_bg_color(g_ui_state.date_bezel, lv_color_hex(0xC0C0C0), 0);  // Silver background (no gap)
    lv_obj_set_style_bg_opa(g_ui_state.date_bezel, LV_OPA_COVER, 0);
    lv_obj_set_style_border_width(g_ui_state.date_bezel, 0, 0);  // No border (bezel IS the frame)
    lv_obj_set_style_radius(g_ui_state.date_bezel, 10, 0);  // Slightly larger radius than inner
    lv_obj_set_style_pad_all(g_ui_state.date_bezel, 6, 0);  // 3px padding = bezel thickness
    lv_obj_clear_flag(g_ui_state.date_bezel, LV_OBJ_FLAG_CLICKABLE | LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_add_flag(g_ui_state.date_bezel, LV_OBJ_FLAG_HIDDEN);  // Initially hidden (show when WiFi+NTP active)

    // Inner date window (child of bezel, centered by padding)
    g_ui_state.date_window = lv_obj_create(g_ui_state.date_bezel);  // Now child of bezel
    lv_obj_set_size(g_ui_state.date_window, 105, 40);  // 5px wider (was 100)
    lv_obj_set_style_bg_color(g_ui_state.date_window, lv_color_hex(0x000000), 0);  // Black container
    lv_obj_set_style_bg_opa(g_ui_state.date_window, LV_OPA_COVER, 0);
    lv_obj_set_style_border_width(g_ui_state.date_window, 2, 0);  // 2px border
    lv_obj_set_style_border_color(g_ui_state.date_window, lv_color_hex(0xFFFFFF), 0);  // White border
    lv_obj_set_style_radius(g_ui_state.date_window, 8, 0);  // Rounded corners (vintage watch style)
    lv_obj_set_style_pad_all(g_ui_state.date_window, 0, 0);  // No padding
    lv_obj_clear_flag(g_ui_state.date_window, LV_OBJ_FLAG_CLICKABLE | LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_center(g_ui_state.date_window);  // Center within bezel (auto-centered by padding)

    // Left half: Day of week (black text on white background) - LARGER font
    g_ui_state.date_weekday = lv_label_create(g_ui_state.date_window);
    lv_label_set_text(g_ui_state.date_weekday, "MON");
    lv_obj_set_size(g_ui_state.date_weekday, 65, 40);  // 5px wider (was 60)
    lv_obj_set_style_bg_color(g_ui_state.date_weekday, lv_color_hex(0xFFFFFF), 0);  // White bg
    lv_obj_set_style_bg_opa(g_ui_state.date_weekday, LV_OPA_COVER, 0);
    lv_obj_set_style_text_color(g_ui_state.date_weekday, lv_color_hex(0x000000), 0);  // Black text
    lv_obj_set_style_text_font(g_ui_state.date_weekday, &lv_font_montserrat_22, 0);  // Upscaled font (20->22)
    lv_obj_set_style_text_align(g_ui_state.date_weekday, LV_TEXT_ALIGN_CENTER, 0);  // Horizontal center
    lv_obj_set_style_pad_top(g_ui_state.date_weekday, 9, 0);  // Vertical center for 22pt font in 40px box
    lv_obj_set_style_pad_left(g_ui_state.date_weekday, 0, 0);
    lv_obj_set_style_pad_right(g_ui_state.date_weekday, 0, 0);
    lv_obj_set_style_pad_bottom(g_ui_state.date_weekday, 0, 0);
    lv_obj_set_style_border_width(g_ui_state.date_weekday, 0, 0);  // No border on label
    lv_obj_set_style_radius(g_ui_state.date_weekday, 6, 0);  // Slightly rounded to match container
    lv_obj_set_pos(g_ui_state.date_weekday, -5, 0);  // 5px left shift
    lv_obj_align(g_ui_state.date_weekday, LV_ALIGN_LEFT_MID, -5, 0);  // -5 offset for 5px left

    // Right half: Day of month (white text on black background) - SMALLER font
    g_ui_state.date_day = lv_label_create(g_ui_state.date_window);
    lv_label_set_text(g_ui_state.date_day, "1");
    lv_obj_set_size(g_ui_state.date_day, 40, 40);  // Right side (unchanged)
    lv_obj_set_pos(g_ui_state.date_day, 60, 0);  // 5px left from previous position (was 65)
    lv_obj_set_style_bg_color(g_ui_state.date_day, lv_color_hex(0x000000), 0);  // Black bg
    lv_obj_set_style_bg_opa(g_ui_state.date_day, LV_OPA_COVER, 0);
    lv_obj_set_style_text_color(g_ui_state.date_day, lv_color_hex(0xFFFFFF), 0);  // White text
    lv_obj_set_style_text_font(g_ui_state.date_day, &lv_font_montserrat_20, 0);  // Downscaled font (22->20)
    lv_obj_set_style_text_align(g_ui_state.date_day, LV_TEXT_ALIGN_CENTER, 0);  // Horizontal center
    lv_obj_set_style_pad_top(g_ui_state.date_day, 10, 0);  // Vertical center for 20pt font in 40px box
    lv_obj_set_style_pad_left(g_ui_state.date_day, 0, 0);
    lv_obj_set_style_pad_right(g_ui_state.date_day, 0, 0);
    lv_obj_set_style_pad_bottom(g_ui_state.date_day, 0, 0);
    lv_obj_set_style_border_width(g_ui_state.date_day, 0, 0);  // No border on label
    lv_obj_set_style_radius(g_ui_state.date_day, 6, 0);  // Slightly rounded to match container
    lv_obj_align(g_ui_state.date_day, LV_ALIGN_RIGHT_MID, 0, 0);

    Serial.println("[UI] Date display widget created (100x40px, rounded, fonts: 22/20)");

    // Layer 4: Minute hand (C ARRAY - 51x218, pivot at 20x207)
    Serial.println("[UI] Layer 4: Minute hand (C array)...");
    lv_obj_t* img_min = lv_img_create(g_ui_state.screen_clock);
    if (!img_min) {
        Serial.println("[UI] ERROR: Failed to create minute hand object");
        return;
    }

    // Position so pivot point (20, 207) is at screen center (240, 240)
    lv_obj_set_pos(img_min, 240 - 20, 240 - 207);  // Top-left at (220, 33)
    lv_obj_set_size(img_min, LV_SIZE_CONTENT, LV_SIZE_CONTENT);
    lv_img_set_src(img_min, &hand_min);  // Use C array

    // Set pivot point (20, 207) relative to image
    lv_img_set_pivot(img_min, 20, 207);

    // Save to state for rotation updates
    g_ui_state.clock_minute_hand = img_min;
    Serial.println("[UI] Minute hand created (51x218px, pivot at 20x207)");

    // Layer 5: Hour hand (C ARRAY - 44x167, pivot at 31x154)
    Serial.println("[UI] Layer 5: Hour hand (C array)...");
    lv_obj_t* img_hour = lv_img_create(g_ui_state.screen_clock);
    if (!img_hour) {
        Serial.println("[UI] ERROR: Failed to create hour hand object");
        return;
    }

    // Position so pivot point (31, 154) is at screen center (240, 240)
    lv_obj_set_pos(img_hour, 240 - 31, 240 - 154);  // Top-left at (209, 86)
    lv_obj_set_size(img_hour, LV_SIZE_CONTENT, LV_SIZE_CONTENT);
    lv_img_set_src(img_hour, &hand_hour);  // Use C array

    // Set pivot point (31, 154) relative to image
    lv_img_set_pivot(img_hour, 31, 154);

    // Save to state for rotation updates
    g_ui_state.clock_hour_hand = img_hour;
    Serial.println("[UI] Hour hand created (44x167px, pivot at 31x154)");

    // Layer 6: Seconds hand (red rectangle)
    Serial.println("[UI] Layer 6: Seconds hand (red rectangle)...");
    g_ui_state.clock_second_hand = lv_obj_create(g_ui_state.screen_clock);
    if (!g_ui_state.clock_second_hand) {
        Serial.println("[UI] ERROR: Failed to create seconds hand object");
        return;
    }

    // Style it as a thin red rectangle (like a seconds hand)
    lv_obj_set_size(g_ui_state.clock_second_hand, 4, 200);  // 4px wide, 200px long
    lv_obj_set_style_bg_color(g_ui_state.clock_second_hand, lv_color_hex(0xFF0000), 0);
    lv_obj_set_style_bg_opa(g_ui_state.clock_second_hand, LV_OPA_COVER, 0);
    lv_obj_set_style_border_width(g_ui_state.clock_second_hand, 0, 0);
    lv_obj_set_style_radius(g_ui_state.clock_second_hand, 0, 0);
    lv_obj_set_style_pad_all(g_ui_state.clock_second_hand, 0, 0);

    // Position so the BOTTOM of the rectangle is at screen center (240, 240)
    lv_obj_set_pos(g_ui_state.clock_second_hand, 240 - 2, 240 - 200);  // Bottom at center, extends upward

    // Set pivot at BOTTOM of rectangle (where it touches screen center)
    lv_obj_set_style_transform_pivot_x(g_ui_state.clock_second_hand, 2, 0);    // Half width (center horizontally)
    lv_obj_set_style_transform_pivot_y(g_ui_state.clock_second_hand, 200, 0);  // 200px from top = bottom of rectangle

    Serial.println("[UI] Seconds hand created (red rectangle, 4x200px)");

    Serial.println("[UI] Clock screen created with 6 layers");
    Serial.println("[UI] Layer order: bg > body > settings_btn(blue) > minute > hour > second(red)");
}

void stopAllTimers() {
    UIState& ui = getUIState();

    if (ui.clock_timer) {
        lv_timer_del(ui.clock_timer);
        ui.clock_timer = nullptr;
    }

    Serial.println("[UI] All timers stopped");
}

} // namespace ui_manager

// Settings button event handler (outside namespace)
static void onSettingsButtonClicked(lv_event_t* e) {
    Serial.println("[UI] Settings button clicked!");
    settings_screen::open();
}