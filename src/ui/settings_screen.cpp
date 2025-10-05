#include "settings_screen.h"
#include "ui_manager.h"
#include "system_config.h"
#include "rtc_pcf85063.h"
#include "settings_manager.h"
#include "scanner.h"
#include "wifi_manager.h"
#include "connectivity/ntp_client.h"
#include "hardware/display/backlight.h"
#include "auto_brightness.h"
#include <Arduino.h>
#include <WiFi.h>

// Forward declarations for callbacks
static void onBackButtonClicked(lv_event_t* e);
static void onWiFiScan(lv_event_t* e);
static void onNetworkSelected(lv_event_t* e);
static void onPasswordDialogConnect(lv_event_t* e);
static void onPasswordDialogCancel(lv_event_t* e);
static void onForgetNetwork(lv_event_t* e);
static void onNetworkListClose(lv_event_t* e);
static void onNTPToggled(lv_event_t* e);
static void onBrightnessChanged(lv_event_t* e);
static void onAutoBrightnessToggled(lv_event_t* e);
static void showNetworkListModal();
static void createCloseButton(lv_obj_t* parent, int x_pos, int y_pos);

// Global state for password dialog
static struct {
    lv_obj_t* dialog;
    lv_obj_t* textarea;
    lv_obj_t* keyboard;
    String ssid;
    wifi_auth_mode_t auth_type;
} g_wifi_password_state = {nullptr, nullptr, nullptr, "", WIFI_AUTH_OPEN};

// WiFi status label (for dynamic updates)
static lv_obj_t* g_wifi_status_label = nullptr;

// WiFi network list modal (for scan results)
static lv_obj_t* g_network_list_modal = nullptr;

// WiFi Forget Network button (for visibility updates)
static lv_obj_t* g_forget_network_btn = nullptr;

// NTP toggle switch (for enable/disable based on WiFi connection)
static lv_obj_t* g_ntp_switch = nullptr;

// NTP sync status label (for dynamic updates)
static lv_obj_t* g_ntp_status_label = nullptr;

// Auto-brightness UI elements (for dynamic updates)
static lv_obj_t* g_auto_brightness_switch = nullptr;
static lv_obj_t* g_manual_brightness_slider = nullptr;
static lv_obj_t* g_night_slider_container = nullptr;  // Reused for info label

namespace settings_screen {

void create() {
    ui_manager::UIState& ui = ui_manager::getUIState();

    // Don't recreate if already exists
    if (ui.screen_settings) {
        Serial.println("[SETTINGS] Settings screen already exists");
        return;
    }

    Serial.println("[SETTINGS] Creating settings screen...");

    // Create main screen with dark background
    ui.screen_settings = lv_obj_create(NULL);
    lv_obj_set_style_bg_color(ui.screen_settings, lv_color_hex(0x1A1A1A), 0);
    lv_obj_set_style_bg_opa(ui.screen_settings, LV_OPA_COVER, 0);

    // Create header bar (inset for circular display)
    lv_obj_t* header = lv_obj_create(ui.screen_settings);
    lv_obj_set_size(header, 360, 50);  // Match tabview width
    lv_obj_set_pos(header, 60, 0);     // Align with tabview
    lv_obj_set_style_bg_color(header, lv_color_hex(0x2A2A2A), 0);
    lv_obj_set_style_border_width(header, 0, 0);
    lv_obj_set_style_pad_all(header, 0, 0);
    lv_obj_clear_flag(header, LV_OBJ_FLAG_SCROLLABLE);

    // Title in header (centered)
    lv_obj_t* lbl_title = lv_label_create(header);
    lv_label_set_text(lbl_title, "Settings");
    lv_obj_set_style_text_color(lbl_title, lv_color_hex(0xFFFFFF), 0);
    lv_obj_set_style_text_font(lbl_title, &lv_font_montserrat_20, 0);
    lv_obj_align(lbl_title, LV_ALIGN_CENTER, 0, 0);

    // Create tabview (positioned below header, inset for circular display)
    // Tab buttons need to be within the visible circle area
    ui.settings_tabview = lv_tabview_create(ui.screen_settings, LV_DIR_TOP, 50);
    lv_obj_set_pos(ui.settings_tabview, 60, 50);  // Inset 60px from left for circular display
    lv_obj_set_size(ui.settings_tabview, 360, 430);  // Narrower to fit within circle (480 - 120px sides)
    lv_obj_set_style_bg_color(ui.settings_tabview, lv_color_hex(0x2A2A2A), 0);

    // Create tabs
    Serial.println("[SETTINGS] Creating tabs...");
    ui.settings_tab_time = lv_tabview_add_tab(ui.settings_tabview, "Time");
    ui.settings_tab_wifi = lv_tabview_add_tab(ui.settings_tabview, "WiFi");
    ui.settings_tab_display = lv_tabview_add_tab(ui.settings_tabview, "Display");
    ui.settings_tab_about = lv_tabview_add_tab(ui.settings_tabview, "About");

    // Style tabs
    lv_obj_set_style_bg_color(ui.settings_tab_time, lv_color_hex(0x1A1A1A), 0);
    lv_obj_set_style_bg_color(ui.settings_tab_wifi, lv_color_hex(0x1A1A1A), 0);
    lv_obj_set_style_bg_color(ui.settings_tab_display, lv_color_hex(0x1A1A1A), 0);
    lv_obj_set_style_bg_color(ui.settings_tab_about, lv_color_hex(0x1A1A1A), 0);

    // Populate tabs with content
    tabs::createTimeTab(ui.settings_tab_time);
    tabs::createWiFiTab(ui.settings_tab_wifi);
    tabs::createDisplayTab(ui.settings_tab_display);
    tabs::createAboutTab(ui.settings_tab_about);

    // Close (X) button - positioned to match WiFi tab's X position
    // WiFi tab X is at (300, -15) relative to tab content
    // Tab content starts at x=60 in screen, so absolute position is 60+300=360
    // Tab content area starts at y=100 (50 header + 50 tab buttons), WiFi has y=-15, so 100-15=85
    lv_obj_t* btn_close = lv_btn_create(ui.screen_settings);
    lv_obj_set_size(btn_close, 40, 40);
    lv_obj_set_pos(btn_close, 370, 110); 
    lv_obj_set_style_bg_color(btn_close, lv_color_hex(0xFF0000), 0);  // Red background
    lv_obj_set_style_border_width(btn_close, 0, 0);
    lv_obj_set_style_radius(btn_close, 10, 0);  // Rounded corners
    lv_obj_add_event_cb(btn_close, onBackButtonClicked, LV_EVENT_CLICKED, NULL);
    lv_obj_move_foreground(btn_close);  // Ensure it's on top

    lv_obj_t* lbl_close = lv_label_create(btn_close);
    lv_label_set_text(lbl_close, "X");
    lv_obj_set_style_text_color(lbl_close, lv_color_hex(0xFFFFFF), 0);
    lv_obj_set_style_text_font(lbl_close, &lv_font_montserrat_20, 0);
    lv_obj_center(lbl_close);

    Serial.println("[SETTINGS] Close button created in main screen");
    Serial.println("[SETTINGS] Settings screen created successfully");
}

void open() {
    Serial.println("[SETTINGS] Opening settings screen...");

    ui_manager::UIState& ui = ui_manager::getUIState();

    // Create settings screen if it doesn't exist
    if (!ui.screen_settings) {
        create();
    }

    // Animate transition from clock to settings
    lv_scr_load_anim(ui.screen_settings, LV_SCR_LOAD_ANIM_FADE_IN, 200, 0, false);

    Serial.println("[SETTINGS] Settings screen loaded");
}

void close() {
    Serial.println("[SETTINGS] Closing settings screen...");

    // Save any pending changes
    saveSettings();

    // Animate transition back to clock
    ui_manager::UIState& ui = ui_manager::getUIState();
    if (ui.screen_clock) {
        lv_scr_load_anim(ui.screen_clock, LV_SCR_LOAD_ANIM_FADE_OUT, 200, 0, false);
    }

    Serial.println("[SETTINGS] Returned to clock screen");
}

void saveSettings() {
    // TODO: Implement NVS storage in M3 later phase
    Serial.println("[SETTINGS] Saving settings... (NVS not yet implemented)");
}

void loadSettings() {
    // TODO: Implement NVS loading in M3 later phase
    Serial.println("[SETTINGS] Loading settings... (NVS not yet implemented)");
}

// ============================================================================
// TAB IMPLEMENTATIONS
// ============================================================================

namespace tabs {

// Forward declarations for Time tab event handlers
static void onTimezoneChanged(lv_event_t* e);
static void onSetTimeClicked(lv_event_t* e);

void createTimeTab(lv_obj_t* parent) {
    Serial.println("[SETTINGS] Creating Time tab...");

    int y_pos = 10;

    // Timezone Section
    lv_obj_t* lbl_tz = lv_label_create(parent);
    lv_label_set_text(lbl_tz, "Timezone:");
    lv_obj_set_style_text_color(lbl_tz, lv_color_hex(0xFFFFFF), 0);
    lv_obj_set_pos(lbl_tz, 10, y_pos);
    y_pos += 30;

    // Timezone dropdown with POSIX strings (auto-DST support)
    lv_obj_t* dd_timezone = lv_dropdown_create(parent);
    lv_dropdown_set_options(dd_timezone,
        "US Hawaii (HST)\n"
        "US Alaska (AKST/AKDT)\n"
        "US Pacific (PST/PDT)\n"
        "US Mountain (MST/MDT)\n"
        "US Central (CST/CDT)\n"
        "US Eastern (EST/EDT)\n"
        "UTC (No DST)\n"
        "UK London (GMT/BST)\n"
        "Europe Paris (CET/CEST)\n"
        "Europe Berlin (CET/CEST)\n"
        "Europe Moscow (MSK)\n"
        "Middle East Dubai (GST)\n"
        "Asia Tokyo (JST)\n"
        "Asia Shanghai (CST)\n"
        "Asia Mumbai (IST)\n"
        "Australia Sydney (AEDT/AEST)\n"
        "New Zealand (NZDT/NZST)\n"
        "South America Buenos Aires (ART)");

    // Load saved timezone index from NVS (default: US Pacific)
    uint16_t saved_index = 2;  // Default: US Pacific (PST/PDT)
    // TODO: Load from NVS when settings_manager supports it

    lv_dropdown_set_selected(dd_timezone, saved_index);
    Serial.printf("[SETTINGS] Restored timezone to index %d\n", saved_index);

    lv_obj_set_width(dd_timezone, 280);
    lv_obj_set_pos(dd_timezone, 10, y_pos);
    lv_obj_add_event_cb(dd_timezone, onTimezoneChanged, LV_EVENT_VALUE_CHANGED, NULL);
    y_pos += 50;

    // Manual Time Setting Section
    lv_obj_t* lbl_time = lv_label_create(parent);
    lv_label_set_text(lbl_time, "Set Time Manually:");
    lv_obj_set_style_text_color(lbl_time, lv_color_hex(0xFFFFFF), 0);
    lv_obj_set_pos(lbl_time, 10, y_pos);
    y_pos += 30;

    // Hour roller
    lv_obj_t* roller_hour = lv_roller_create(parent);
    lv_roller_set_options(roller_hour,
        "00\n01\n02\n03\n04\n05\n06\n07\n08\n09\n10\n11\n"
        "12\n13\n14\n15\n16\n17\n18\n19\n20\n21\n22\n23",
        LV_ROLLER_MODE_NORMAL);  // Changed to NORMAL to avoid confusion
    lv_obj_set_size(roller_hour, 70, 120);
    lv_obj_set_pos(roller_hour, 10, y_pos);
    lv_roller_set_visible_row_count(roller_hour, 3);

    // Colon separator
    lv_obj_t* lbl_colon = lv_label_create(parent);
    lv_label_set_text(lbl_colon, ":");
    lv_obj_set_style_text_font(lbl_colon, &lv_font_montserrat_22, 0);
    lv_obj_set_style_text_color(lbl_colon, lv_color_hex(0xFFFFFF), 0);
    lv_obj_set_pos(lbl_colon, 88, y_pos + 45);

    // Minute roller - use proper formatting to avoid ordering issues
    lv_obj_t* roller_min = lv_roller_create(parent);
    // Build options string programmatically to ensure correct order
    char min_options[360];  // 60 entries * 6 chars max ("59\n\0")
    min_options[0] = '\0';
    for (int i = 0; i < 60; i++) {
        char buf[4];
        snprintf(buf, sizeof(buf), "%02d", i);
        strcat(min_options, buf);
        if (i < 59) strcat(min_options, "\n");
    }
    lv_roller_set_options(roller_min, min_options, LV_ROLLER_MODE_NORMAL);  // Changed to NORMAL
    lv_obj_set_size(roller_min, 70, 120);
    lv_obj_set_pos(roller_min, 105, y_pos);
    lv_roller_set_visible_row_count(roller_min, 3);

    // Initialize rollers with current RTC time
    rtc::Time current_time;
    if (rtc::read(current_time) && current_time.valid) {
        lv_roller_set_selected(roller_hour, current_time.hour, LV_ANIM_OFF);
        lv_roller_set_selected(roller_min, current_time.minute, LV_ANIM_OFF);
        Serial.printf("[SETTINGS] Initialized time rollers to %02d:%02d\n",
                      current_time.hour, current_time.minute);
    } else {
        // Default to 12:00 if RTC read fails
        lv_roller_set_selected(roller_hour, 12, LV_ANIM_OFF);
        lv_roller_set_selected(roller_min, 0, LV_ANIM_OFF);
        Serial.println("[SETTINGS] WARNING: Could not read RTC, defaulting to 12:00");
    }

    // Set Time button
    lv_obj_t* btn_set_time = lv_btn_create(parent);
    lv_obj_set_size(btn_set_time, 120, 40);
    lv_obj_set_pos(btn_set_time, 190, y_pos + 40);
    lv_obj_set_style_bg_color(btn_set_time, lv_color_hex(0x0000FF), 0);
    lv_obj_add_event_cb(btn_set_time, onSetTimeClicked, LV_EVENT_CLICKED, NULL);

    lv_obj_t* lbl_set = lv_label_create(btn_set_time);
    lv_label_set_text(lbl_set, "Set Time");
    lv_obj_set_style_text_color(lbl_set, lv_color_hex(0xFFFFFF), 0);
    lv_obj_center(lbl_set);

    // Store rollers in user data for event handlers
    lv_obj_set_user_data(btn_set_time, roller_hour);  // We'll store both in handler

    y_pos += 100;  // Add spacing after Set Time section

    // === NTP Time Sync Section ===
    lv_obj_t* lbl_ntp = lv_label_create(parent);
    lv_label_set_text(lbl_ntp, "NTP Time Sync");
    lv_obj_set_style_text_color(lbl_ntp, lv_color_hex(0xFFFFFF), 0);
    lv_obj_set_style_text_font(lbl_ntp, &lv_font_montserrat_14, 0);
    lv_obj_set_pos(lbl_ntp, 10, y_pos);
    y_pos += 30;

    // NTP Enable/Disable Switch
    lv_obj_t* switch_ntp = lv_switch_create(parent);
    lv_obj_set_pos(switch_ntp, 10, y_pos);
    lv_obj_set_size(switch_ntp, 60, 30);

    // Restore saved state from NVS
    bool ntp_enabled = settings_manager::getNTPAutoSync(false);
    if (ntp_enabled) {
        lv_obj_add_state(switch_ntp, LV_STATE_CHECKED);
        ntp_client::setAutoSync(true);  // Apply to NTP client
        Serial.println("[SETTINGS] NTP auto-sync restored: enabled");
    } else {
        Serial.println("[SETTINGS] NTP auto-sync restored: disabled");
    }

    lv_obj_add_event_cb(switch_ntp, onNTPToggled, LV_EVENT_VALUE_CHANGED, NULL);

    // Store reference for WiFi-based state updates
    g_ntp_switch = switch_ntp;

    // Label next to switch (will turn green on successful sync)
    lv_obj_t* lbl_ntp_toggle = lv_label_create(parent);
    lv_label_set_text(lbl_ntp_toggle, "Auto Sync");
    lv_obj_set_style_text_color(lbl_ntp_toggle, lv_color_hex(0xCCCCCC), 0);
    lv_obj_set_pos(lbl_ntp_toggle, 80, y_pos + 5);

    // Store reference for color updates on successful sync
    g_ntp_status_label = lbl_ntp_toggle;

    // Add bottom padding spacer (quarter screen height = 120px)
    // This allows scrolling so last interactive element can be centered
    lv_obj_t* spacer = lv_obj_create(parent);
    lv_obj_set_size(spacer, LV_PCT(100), 120);
    lv_obj_set_pos(spacer, 0, y_pos + 50);
    lv_obj_set_style_bg_opa(spacer, LV_OPA_TRANSP, 0);  // Invisible
    lv_obj_set_style_border_width(spacer, 0, 0);        // No border
    lv_obj_clear_flag(spacer, LV_OBJ_FLAG_CLICKABLE);   // Non-interactive

    Serial.println("[SETTINGS] Time tab created with timezone, manual time, and NTP controls");
}

// Helper function to populate network list
void populateNetworkList(lv_obj_t* network_list) {
    // Clear existing items
    lv_obj_clean(network_list);

    // Get scan results directly from WiFi
    int count = WiFi.scanComplete();

    if (count == WIFI_SCAN_RUNNING) {
        // Scan in progress
        lv_obj_t* item = lv_list_add_text(network_list, "Scanning...");
        lv_obj_set_style_text_color(item, lv_color_hex(0x888888), 0);
        lv_obj_set_style_bg_color(item, lv_color_hex(0x1A1A1A), 0);
        lv_obj_set_style_bg_opa(item, LV_OPA_COVER, 0);
        return;
    }

    if (count == WIFI_SCAN_FAILED) {
        lv_obj_t* item = lv_list_add_text(network_list, "Scan failed");
        lv_obj_set_style_text_color(item, lv_color_hex(0xFF0000), 0);
        lv_obj_set_style_bg_color(item, lv_color_hex(0x1A1A1A), 0);
        lv_obj_set_style_bg_opa(item, LV_OPA_COVER, 0);
        return;
    }

    if (count == 0) {
        lv_obj_t* item = lv_list_add_text(network_list, "No networks found");
        lv_obj_set_style_text_color(item, lv_color_hex(0x888888), 0);
        lv_obj_set_style_bg_color(item, lv_color_hex(0x1A1A1A), 0);
        lv_obj_set_style_bg_opa(item, LV_OPA_COVER, 0);
        return;
    }

    Serial.printf("[WIFI] Populating list with %d networks\n", count);

    // Add each network
    for (int i = 0; i < count; i++) {
        // Get network info directly from WiFi
        String ssid = WiFi.SSID(i);
        int32_t rssi = WiFi.RSSI(i);
        wifi_auth_mode_t encryption = WiFi.encryptionType(i);

        // Skip empty SSIDs
        if (ssid.isEmpty()) {
            continue;
        }

        // Calculate signal strength (0-4 bars)
        int strength;
        if (rssi >= -50) strength = 4;       // Excellent
        else if (rssi >= -60) strength = 3;  // Good
        else if (rssi >= -70) strength = 2;  // Fair
        else if (rssi >= -80) strength = 1;  // Weak
        else strength = 0;                   // Very weak

        // Create list item button
        char label_text[80];
        const char* lock_icon = (encryption == WIFI_AUTH_OPEN) ? "" : LV_SYMBOL_SETTINGS " ";

        snprintf(label_text, sizeof(label_text), "%s%s  %s (%ddBm)",
                 lock_icon, ssid.c_str(), LV_SYMBOL_WIFI, rssi);

        lv_obj_t* btn = lv_list_add_btn(network_list, nullptr, label_text);

        // Set dark background for button
        lv_obj_set_style_bg_color(btn, lv_color_hex(0x1A1A1A), 0);
        lv_obj_set_style_bg_opa(btn, LV_OPA_COVER, 0);

        // Set signal color based on strength
        lv_color_t color;
        switch (strength) {
            case 4: case 3: color = lv_color_hex(0x00FF00); break;  // Green
            case 2: color = lv_color_hex(0xFFFF00); break;          // Yellow
            case 1: case 0: color = lv_color_hex(0xFF8800); break;  // Orange
            default: color = lv_color_hex(0x888888); break;
        }
        lv_obj_set_style_text_color(btn, color, 0);

        // Store network index in button user data
        lv_obj_set_user_data(btn, (void*)(intptr_t)i);

        // Add click event
        lv_obj_add_event_cb(btn, onNetworkSelected, LV_EVENT_CLICKED, nullptr);
    }

    Serial.printf("[WIFI] List populated with %d networks\n", count);
}

void createWiFiTab(lv_obj_t* parent) {
    Serial.println("[SETTINGS] Creating WiFi tab...");

    int y_pos = -10;  // Start 20px higher (was 10, now -10)

    // Title and status area
    lv_obj_t* lbl_title = lv_label_create(parent);
    lv_label_set_text(lbl_title, "WiFi Networks");
    lv_obj_set_style_text_font(lbl_title, &lv_font_montserrat_18, 0);
    lv_obj_set_style_text_color(lbl_title, lv_color_hex(0xFFFFFF), 0);
    lv_obj_set_pos(lbl_title, 0, y_pos);
    y_pos += 30;

    // Current connection status
    g_wifi_status_label = lv_label_create(parent);
    lv_label_set_text(g_wifi_status_label, "Not connected");
    lv_obj_set_style_text_color(g_wifi_status_label, lv_color_hex(0x888888), 0);
    lv_obj_set_pos(g_wifi_status_label, 0, y_pos);
    y_pos += 60;

    // Update status immediately
    settings_screen::updateWiFiStatus();

    // Scan button
    lv_obj_t* btn_scan = lv_btn_create(parent);
    lv_obj_set_size(btn_scan, 200, 50);
    lv_obj_set_pos(btn_scan, 60, y_pos);  // Centered in 320px width
    lv_obj_set_style_bg_color(btn_scan, lv_color_hex(0x0080FF), LV_PART_MAIN);
    lv_obj_t* lbl_scan = lv_label_create(btn_scan);
    lv_label_set_text(lbl_scan, LV_SYMBOL_REFRESH " Scan Networks");
    lv_obj_center(lbl_scan);
    lv_obj_add_event_cb(btn_scan, onWiFiScan, LV_EVENT_CLICKED, nullptr);
    y_pos += 70;

    // Forget Network button (only visible when connected)
    lv_obj_t* btn_forget = lv_btn_create(parent);
    lv_obj_set_size(btn_forget, 200, 50);
    lv_obj_set_pos(btn_forget, 60, y_pos);
    lv_obj_set_style_bg_color(btn_forget, lv_color_hex(0xFF4444), LV_PART_MAIN);
    lv_obj_t* lbl_forget = lv_label_create(btn_forget);
    lv_label_set_text(lbl_forget, "Forget Network");
    lv_obj_center(lbl_forget);
    lv_obj_add_event_cb(btn_forget, onForgetNetwork, LV_EVENT_CLICKED, nullptr);

    // Hide forget button if not connected
    if (!wifi_manager::isConnected()) {
        lv_obj_add_flag(btn_forget, LV_OBJ_FLAG_HIDDEN);
    }

    // Store reference for dynamic visibility updates
    g_forget_network_btn = btn_forget;

    y_pos += 70;

    // Help text (moved up for better visibility)
    lv_obj_t* lbl_help = lv_label_create(parent);
    lv_label_set_text(lbl_help, "Tap \"Scan Networks\" to find WiFi.\nSelect a network to connect.\n\n\"Forget Network\" will disconnect\nand clear saved credentials.");
    lv_obj_set_style_text_color(lbl_help, lv_color_hex(0x888888), 0);
    lv_obj_set_style_text_font(lbl_help, &lv_font_montserrat_14, 0);
    lv_obj_set_pos(lbl_help, 10, y_pos);
    lv_obj_set_width(lbl_help, 300);

    Serial.println("[SETTINGS] WiFi tab created (modal-based)");
}

void createDisplayTab(lv_obj_t* parent) {
    Serial.println("[SETTINGS] Creating Display tab...");

    // Enable scrolling for Display tab (content > 400px)
    lv_obj_set_scrollbar_mode(parent, LV_SCROLLBAR_MODE_AUTO);
    lv_obj_clear_flag(parent, LV_OBJ_FLAG_SCROLL_ELASTIC);  // Disable elastic scroll for cleaner feel

    int y_pos = 10;

    // Title
    lv_obj_t* lbl_title = lv_label_create(parent);
    lv_label_set_text(lbl_title, "Display Settings");
    lv_obj_set_style_text_font(lbl_title, &lv_font_montserrat_18, 0);
    lv_obj_set_style_text_color(lbl_title, lv_color_hex(0xFFFFFF), 0);
    lv_obj_set_pos(lbl_title, 10, y_pos);
    y_pos += 40;

    // ===  Brightness Control Section ===
    lv_obj_t* lbl_brightness = lv_label_create(parent);
    lv_label_set_text(lbl_brightness, "Brightness");
    lv_obj_set_style_text_color(lbl_brightness, lv_color_hex(0xFFFFFF), 0);
    lv_obj_set_style_text_font(lbl_brightness, &lv_font_montserrat_14, 0);
    lv_obj_set_pos(lbl_brightness, 10, y_pos);
    y_pos += 30;

    // Manual Brightness slider (5-100% range, prevents going too dark)
    g_manual_brightness_slider = lv_slider_create(parent);
    lv_obj_set_size(g_manual_brightness_slider, 280, 20);  // Slightly taller for bigger knob
    lv_obj_set_pos(g_manual_brightness_slider, 10, y_pos);
    lv_slider_set_range(g_manual_brightness_slider, 5, 100);  // 5-100% (minimum 5% to ensure visibility)

    // Load saved brightness from NVS (default 200/255 ≈ 78%)
    uint8_t saved_brightness_raw = settings_manager::getBrightness(200);
    int saved_brightness_percent = (saved_brightness_raw * 100) / 255;
    if (saved_brightness_percent < 5) saved_brightness_percent = 5;  // Enforce minimum
    lv_slider_set_value(g_manual_brightness_slider, saved_brightness_percent, LV_ANIM_OFF);
    Serial.printf("[SETTINGS] Restored brightness slider to %d%% (raw: %d)\n",
                  saved_brightness_percent, saved_brightness_raw);

    // Style the slider
    lv_obj_set_style_bg_color(g_manual_brightness_slider, lv_color_hex(0x404040), LV_PART_MAIN);
    lv_obj_set_style_bg_color(g_manual_brightness_slider, lv_color_hex(0x0080FF), LV_PART_INDICATOR);
    lv_obj_set_style_bg_color(g_manual_brightness_slider, lv_color_hex(0xFFFFFF), LV_PART_KNOB);

    // Make knob bigger (2x size with padding)
    lv_obj_set_style_pad_all(g_manual_brightness_slider, 8, LV_PART_KNOB);  // Larger knob padding
    lv_obj_set_style_radius(g_manual_brightness_slider, LV_RADIUS_CIRCLE, LV_PART_KNOB);  // Round knob

    // Add change event
    lv_obj_add_event_cb(g_manual_brightness_slider, onBrightnessChanged, LV_EVENT_VALUE_CHANGED, NULL);

    // Brightness value label (shows current percentage)
    lv_obj_t* lbl_brightness_val = lv_label_create(parent);
    char brightness_text[8];
    snprintf(brightness_text, sizeof(brightness_text), "%d%%", saved_brightness_percent);
    lv_label_set_text(lbl_brightness_val, brightness_text);
    lv_obj_set_style_text_color(lbl_brightness_val, lv_color_hex(0xCCCCCC), 0);
    lv_obj_set_pos(lbl_brightness_val, 300, y_pos - 3);

    // Store label in slider user data for updating in callback
    lv_obj_set_user_data(g_manual_brightness_slider, lbl_brightness_val);

    y_pos += 50;

    // === Auto-Brightness Section ===
    lv_obj_t* lbl_auto_brightness = lv_label_create(parent);
    lv_label_set_text(lbl_auto_brightness, "Auto-Brightness");
    lv_obj_set_style_text_color(lbl_auto_brightness, lv_color_hex(0xFFFFFF), 0);
    lv_obj_set_style_text_font(lbl_auto_brightness, &lv_font_montserrat_14, 0);
    lv_obj_set_pos(lbl_auto_brightness, 10, y_pos);
    y_pos += 30;

    // Auto-brightness switch
    g_auto_brightness_switch = lv_switch_create(parent);
    lv_obj_set_pos(g_auto_brightness_switch, 10, y_pos);
    lv_obj_set_size(g_auto_brightness_switch, 60, 30);

    // Restore saved state from NVS
    bool auto_brightness_enabled = settings_manager::getAutoBrightnessEnabled(false);
    if (auto_brightness_enabled) {
        lv_obj_add_state(g_auto_brightness_switch, LV_STATE_CHECKED);
    }

    lv_obj_add_event_cb(g_auto_brightness_switch, onAutoBrightnessToggled, LV_EVENT_VALUE_CHANGED, NULL);

    // Label next to switch
    lv_obj_t* lbl_auto_toggle = lv_label_create(parent);
    lv_label_set_text(lbl_auto_toggle, "Day/Night Auto-Adjust");
    lv_obj_set_style_text_color(lbl_auto_toggle, lv_color_hex(0xCCCCCC), 0);
    lv_obj_set_pos(lbl_auto_toggle, 80, y_pos + 5);

    y_pos += 40;

    // Info label explaining auto-brightness behavior
    lv_obj_t* lbl_auto_info = lv_label_create(parent);
    lv_label_set_text(lbl_auto_info,
        "Daytime (6am-8pm): Uses slider setting above\n"
        "Evening (8pm-12am): Gradual dimming\n"
        "Night (12am-6am): 1% (touch boosts to 40%)");
    lv_obj_set_style_text_color(lbl_auto_info, lv_color_hex(0x888888), 0);
    lv_obj_set_style_text_font(lbl_auto_info, &lv_font_montserrat_14, 0);
    lv_obj_set_pos(lbl_auto_info, 10, y_pos);
    lv_obj_set_width(lbl_auto_info, 440);

    // Show/hide info based on auto-brightness state
    if (!auto_brightness_enabled) {
        lv_obj_add_flag(lbl_auto_info, LV_OBJ_FLAG_HIDDEN);
    }

    // Store info label reference for show/hide when toggling
    g_night_slider_container = lbl_auto_info;  // Reuse this pointer for the info label

    // Manual slider is always enabled - it sets the "day brightness" for auto mode
    // No need to disable it when auto-brightness is on

    y_pos += 80;

    // Future features placeholder
    lv_obj_t* lbl_future = lv_label_create(parent);
    lv_label_set_text(lbl_future,
        "\nFuture Features:\n"
        " - Date format options\n"
        " - Show/hide date\n"
        " - Screen timeout");
    lv_obj_set_style_text_color(lbl_future, lv_color_hex(0x888888), 0);
    lv_obj_set_style_text_font(lbl_future, &lv_font_montserrat_14, 0);
    lv_obj_set_pos(lbl_future, 10, y_pos);

    y_pos += 100;  // Add extra space at bottom for scrolling

    // Set content height to enable proper scrolling
    lv_obj_set_height(parent, y_pos + 20);

    Serial.println("[SETTINGS] Display tab created with brightness slider and scrolling enabled");
}

void createAboutTab(lv_obj_t* parent) {
    Serial.println("[SETTINGS] Creating About tab...");

    // Title
    lv_obj_t* lbl_title = lv_label_create(parent);
    lv_label_set_text(lbl_title, "About");
    lv_obj_set_style_text_font(lbl_title, &lv_font_montserrat_18, 0);
    lv_obj_set_style_text_color(lbl_title, lv_color_hex(0xFFFFFF), 0);
    lv_obj_set_pos(lbl_title, 20, 10);

    // System info
    lv_obj_t* lbl_info = lv_label_create(parent);
    char info_text[256];
    snprintf(info_text, sizeof(info_text),
        "Analog Clock v1.0\n\n"
        "Hardware:\n"
        " - ESP32-S3 @ 240MHz\n"
        " - Display: %dx%d\n"
        " - PSRAM: 8MB\n\n"
        "Memory:\n"
        " - Free Heap: %d KB\n"
        " - Free PSRAM: %d KB\n\n"
        "Firmware: 2025-10-01",
        system_config::display::SCREEN_WIDTH,
        system_config::display::SCREEN_HEIGHT,
        ESP.getFreeHeap() / 1024,
        ESP.getFreePsram() / 1024);

    lv_label_set_text(lbl_info, info_text);
    lv_obj_set_style_text_color(lbl_info, lv_color_hex(0xCCCCCC), 0);
    lv_obj_set_pos(lbl_info, 20, 50);
    lv_obj_set_width(lbl_info, 440);

    Serial.println("[SETTINGS] About tab created");
}

// Timezone change event handler (inside tabs namespace)
// Helper function: Map timezone dropdown index to POSIX string
static const char* getTimezonePosixString(uint16_t index) {
    switch (index) {
        case 0:  return "HST10";                                      // US Hawaii
        case 1:  return "AKST9AKDT,M3.2.0,M11.1.0";                  // US Alaska
        case 2:  return "PST8PDT,M3.2.0,M11.1.0";                    // US Pacific
        case 3:  return "MST7MDT,M3.2.0,M11.1.0";                    // US Mountain
        case 4:  return "CST6CDT,M3.2.0,M11.1.0";                    // US Central
        case 5:  return "EST5EDT,M3.2.0,M11.1.0";                    // US Eastern
        case 6:  return "UTC0";                                       // UTC
        case 7:  return "GMT0BST,M3.5.0/1,M10.5.0";                  // UK London
        case 8:  return "CET-1CEST,M3.5.0,M10.5.0/3";                // Europe Paris
        case 9:  return "CET-1CEST,M3.5.0,M10.5.0/3";                // Europe Berlin
        case 10: return "MSK-3";                                      // Europe Moscow
        case 11: return "GST-4";                                      // Middle East Dubai
        case 12: return "JST-9";                                      // Asia Tokyo
        case 13: return "CST-8";                                      // Asia Shanghai
        case 14: return "IST-5:30";                                   // Asia Mumbai
        case 15: return "AEST-10AEDT,M10.1.0,M4.1.0/3";              // Australia Sydney
        case 16: return "NZST-12NZDT,M9.5.0,M4.1.0/3";               // New Zealand
        case 17: return "ART3";                                       // South America Buenos Aires
        default: return "PST8PDT,M3.2.0,M11.1.0";                    // Default: US Pacific
    }
}

static void onTimezoneChanged(lv_event_t* e) {
    lv_obj_t* dd = lv_event_get_target(e);
    uint16_t selected = lv_dropdown_get_selected(dd);

    // Get POSIX timezone string for selected index
    const char* posix_tz = getTimezonePosixString(selected);

    Serial.printf("[SETTINGS] Timezone changed to index %d: %s\n", selected, posix_tz);

    // Save timezone index to NVS (for now, use old saveTimezone with index as value)
    // TODO: Add saveTimezoneString() to settings_manager
    if (settings_manager::saveTimezone(selected)) {
        Serial.println("[SETTINGS] Timezone index saved to NVS successfully");

        // If NTP auto-sync is enabled and WiFi connected, re-sync to apply timezone change
        if (ntp_client::getAutoSync() && wifi_manager::isConnected()) {
            Serial.println("[SETTINGS] Re-syncing NTP with new timezone...");
            ntp_client::sync();
        }
    } else {
        Serial.println("[SETTINGS] ERROR: Failed to save timezone to NVS");
    }
}

// Set time button event handler (inside tabs namespace)
static void onSetTimeClicked(lv_event_t* e) {
    Serial.println("[SETTINGS] Set Time button clicked");

    // Get the button that was clicked
    lv_obj_t* btn = lv_event_get_target(e);

    // We need to find the parent tab to get the rollers
    // For now, we'll use a simpler approach - find rollers by searching parent's children
    lv_obj_t* parent = lv_obj_get_parent(btn);

    // Find hour and minute rollers
    lv_obj_t* roller_hour = nullptr;
    lv_obj_t* roller_min = nullptr;

    uint32_t child_count = lv_obj_get_child_cnt(parent);
    for (uint32_t i = 0; i < child_count; i++) {
        lv_obj_t* child = lv_obj_get_child(parent, i);
        if (lv_obj_check_type(child, &lv_roller_class)) {
            if (!roller_hour) {
                roller_hour = child;
            } else if (!roller_min) {
                roller_min = child;
                break;
            }
        }
    }

    if (roller_hour && roller_min) {
        uint16_t hour_sel = lv_roller_get_selected(roller_hour);
        uint16_t min_sel = lv_roller_get_selected(roller_min);

        Serial.printf("[SETTINGS] Setting time to %02d:%02d\n", hour_sel, min_sel);

        // Set the RTC with current date and new time
        rtc::Time current;
        if (rtc::read(current) && current.valid) {
            current.hour = hour_sel;
            current.minute = min_sel;
            current.second = 0;  // Reset seconds to 0

            if (rtc::set(current)) {
                Serial.println("[SETTINGS] RTC time updated successfully");

                // Visual feedback: Change button to green with checkmark
                lv_obj_set_style_bg_color(btn, lv_color_hex(0x00AA00), 0);  // Green
                lv_obj_t* label = lv_obj_get_child(btn, 0);  // Get button's label
                if (label) {
                    lv_label_set_text(label, "SET " LV_SYMBOL_OK);
                }

                // Reset button after 2 seconds
                lv_timer_t* reset_timer = lv_timer_create([](lv_timer_t* timer) {
                    lv_obj_t* btn = (lv_obj_t*)timer->user_data;
                    lv_obj_set_style_bg_color(btn, lv_color_hex(0x0000FF), 0);  // Back to blue
                    lv_obj_t* label = lv_obj_get_child(btn, 0);
                    if (label) {
                        lv_label_set_text(label, "Set Time");
                    }
                    lv_timer_del(timer);
                }, 2000, btn);
                lv_timer_set_repeat_count(reset_timer, 1);
            } else {
                Serial.println("[SETTINGS] ERROR: Failed to update RTC");
            }
        } else {
            Serial.println("[SETTINGS] ERROR: Could not read current RTC time");
        }
    }
}

} // namespace tabs

void updateWiFiStatus() {
    // Only update if status label exists
    if (!g_wifi_status_label) {
        return;
    }

    // Get current WiFi connection status
    wifi_manager::ConnectionStatus status = wifi_manager::getConnectionStatus();

    char status_text[128];
    lv_color_t status_color;

    switch (status) {
        case wifi_manager::ConnectionStatus::CONNECTED:
            // Show SSID, IP, and signal strength
            snprintf(status_text, sizeof(status_text),
                     "Connected: %s\nIP: %s (%d%%)",
                     wifi_manager::getSSID().c_str(),
                     wifi_manager::getIPAddress().c_str(),
                     wifi_manager::getSignalPercent());
            status_color = lv_color_hex(0x00FF00);  // Green
            break;

        case wifi_manager::ConnectionStatus::CONNECTING:
            snprintf(status_text, sizeof(status_text), "Connecting...");
            status_color = lv_color_hex(0xFFFF00);  // Yellow
            break;

        case wifi_manager::ConnectionStatus::RECONNECTING:
            snprintf(status_text, sizeof(status_text), "Reconnecting...");
            status_color = lv_color_hex(0xFFAA00);  // Orange
            break;

        case wifi_manager::ConnectionStatus::FAILED:
            snprintf(status_text, sizeof(status_text), "Connection failed");
            status_color = lv_color_hex(0xFF0000);  // Red
            break;

        case wifi_manager::ConnectionStatus::DISCONNECTED:
        default:
            snprintf(status_text, sizeof(status_text), "Not connected");
            status_color = lv_color_hex(0x888888);  // Gray
            break;
    }

    // Update label
    lv_label_set_text(g_wifi_status_label, status_text);
    lv_obj_set_style_text_color(g_wifi_status_label, status_color, 0);

    // Update Forget Network button visibility based on connection status
    bool is_connected = (status == wifi_manager::ConnectionStatus::CONNECTED);

    if (g_forget_network_btn) {
        if (is_connected) {
            lv_obj_clear_flag(g_forget_network_btn, LV_OBJ_FLAG_HIDDEN);
        } else {
            lv_obj_add_flag(g_forget_network_btn, LV_OBJ_FLAG_HIDDEN);
        }
    }

    // Update NTP switch enabled state based on WiFi connection
    if (g_ntp_switch) {
        if (is_connected) {
            lv_obj_clear_state(g_ntp_switch, LV_STATE_DISABLED);
        } else {
            lv_obj_add_state(g_ntp_switch, LV_STATE_DISABLED);
        }
    }
}

void updateNTPStatus() {
    // Only update if label exists (references "Auto Sync" label)
    if (!g_ntp_status_label) {
        return;
    }

    // Get NTP sync status
    ntp_client::SyncResult sync_result = ntp_client::getSyncResult();
    lv_color_t label_color;

    // Change "Auto Sync" label color based on sync status
    switch (sync_result) {
        case ntp_client::SyncResult::SUCCESS:
            label_color = lv_color_hex(0x00FF00);  // Green - successfully synced
            break;

        case ntp_client::SyncResult::IN_PROGRESS:
            label_color = lv_color_hex(0xFFFF00);  // Yellow - syncing
            break;

        case ntp_client::SyncResult::NO_WIFI:
        case ntp_client::SyncResult::TIMEOUT:
        case ntp_client::SyncResult::FAILED:
        default:
            label_color = lv_color_hex(0xCCCCCC);  // Gray - not synced/failed
            break;
    }

    // Update "Auto Sync" label color
    lv_obj_set_style_text_color(g_ntp_status_label, label_color, 0);
}

String getTimezonePosix() {
    // Load saved timezone index from NVS
    int16_t tz_index = settings_manager::getTimezone(2);  // Default: US Pacific (index 2)

    // Get POSIX string for this index (from tabs namespace)
    const char* posix_str = tabs::getTimezonePosixString(tz_index);

    return String(posix_str);
}

} // namespace settings_screen

// Helper function to create close button for each tab
static void createCloseButton(lv_obj_t* parent, int x_pos, int y_pos) {
    lv_obj_t* btn_close = lv_btn_create(parent);
    lv_obj_set_size(btn_close, 40, 40);
    lv_obj_set_pos(btn_close, x_pos, y_pos);
    lv_obj_set_style_bg_color(btn_close, lv_color_hex(0xFF0000), 0);  // Red background
    lv_obj_set_style_border_width(btn_close, 0, 0);
    lv_obj_set_style_radius(btn_close, 10, 0);  // Rounded corners
    lv_obj_add_event_cb(btn_close, onBackButtonClicked, LV_EVENT_CLICKED, NULL);

    lv_obj_t* lbl_close = lv_label_create(btn_close);
    lv_label_set_text(lbl_close, "X");
    lv_obj_set_style_text_color(lbl_close, lv_color_hex(0xFFFFFF), 0);
    lv_obj_set_style_text_font(lbl_close, &lv_font_montserrat_20, 0);
    lv_obj_center(lbl_close);
}

// Event handlers (outside namespace)

// WiFi scan completion timer callback
static void onScanCheckTimer(lv_timer_t* timer) {
    // Get network list from timer user data
    lv_obj_t* network_list = (lv_obj_t*)timer->user_data;

    int scan_status = WiFi.scanComplete();

    if (scan_status == WIFI_SCAN_RUNNING) {
        // Still scanning, keep waiting
        return;
    }

    if (scan_status == WIFI_SCAN_FAILED) {
        Serial.println("[WIFI] Scan failed");
        lv_obj_clean(network_list);
        lv_obj_t* item = lv_list_add_text(network_list, "Scan failed - try again");
        lv_obj_set_style_text_color(item, lv_color_hex(0xFF0000), 0);
        lv_timer_del(timer);
        return;
    }

    // Scan complete with results
    Serial.printf("[WIFI] Scan complete, found %d networks\n", scan_status);

    // Populate list
    settings_screen::tabs::populateNetworkList(network_list);

    // Delete this timer - we're done
    lv_timer_del(timer);
}

static void onWiFiScan(lv_event_t* e) {
    Serial.println("[WIFI] Scan button clicked");

    // Trigger WiFi scan
    scanner::triggerWiFiScan();

    // Show network list modal
    showNetworkListModal();
}

static void showPasswordDialog(const String& ssid, wifi_auth_mode_t auth_type) {
    Serial.printf("[WIFI] Showing password dialog for: %s\n", ssid.c_str());

    // Store network info
    g_wifi_password_state.ssid = ssid;
    g_wifi_password_state.auth_type = auth_type;

    // Create modal background
    g_wifi_password_state.dialog = lv_obj_create(lv_scr_act());
    lv_obj_set_size(g_wifi_password_state.dialog, 480, 480);
    lv_obj_set_style_bg_color(g_wifi_password_state.dialog, lv_color_hex(0x000000), 0);
    lv_obj_set_style_bg_opa(g_wifi_password_state.dialog, LV_OPA_80, 0);
    lv_obj_set_style_border_width(g_wifi_password_state.dialog, 0, 0);
    lv_obj_clear_flag(g_wifi_password_state.dialog, LV_OBJ_FLAG_SCROLLABLE);

    // Create dialog box - make it taller and position it higher
    lv_obj_t* dialog_box = lv_obj_create(g_wifi_password_state.dialog);
    lv_obj_set_size(dialog_box, 360, 360);
    lv_obj_align(dialog_box, LV_ALIGN_CENTER, 0, 0);
    lv_obj_set_style_bg_color(dialog_box, lv_color_hex(0x2A2A2A), 0);
    lv_obj_set_style_border_width(dialog_box, 2, 0);
    lv_obj_set_style_border_color(dialog_box, lv_color_hex(0x0080FF), 0);
    lv_obj_clear_flag(dialog_box, LV_OBJ_FLAG_SCROLLABLE);

    // SSID label (truncated if too long)
    lv_obj_t* lbl_ssid = lv_label_create(dialog_box);
    String truncated_ssid = ssid;
    if (truncated_ssid.length() > 25) {
        truncated_ssid = truncated_ssid.substring(0, 22) + "...";
    }
    lv_label_set_text_fmt(lbl_ssid, "Network: %s", truncated_ssid.c_str());
    lv_obj_set_style_text_color(lbl_ssid, lv_color_hex(0xCCCCCC), 0);
    lv_obj_set_pos(lbl_ssid, 0, 5);

    // Password text area
    g_wifi_password_state.textarea = lv_textarea_create(dialog_box);
    lv_obj_set_size(g_wifi_password_state.textarea, 325, 40);
    lv_obj_set_pos(g_wifi_password_state.textarea, 0, 25);
    lv_textarea_set_placeholder_text(g_wifi_password_state.textarea, "Enter Password");
    lv_textarea_set_password_mode(g_wifi_password_state.textarea, true);
    lv_textarea_set_one_line(g_wifi_password_state.textarea, true);
    lv_obj_set_style_bg_color(g_wifi_password_state.textarea, lv_color_hex(0x1A1A1A), 0);
    lv_obj_set_style_text_color(g_wifi_password_state.textarea, lv_color_hex(0xFFFFFF), 0);

    // Keyboard (positioned to be fully visible)
    g_wifi_password_state.keyboard = lv_keyboard_create(dialog_box);
    lv_obj_set_size(g_wifi_password_state.keyboard, 340, 200);  // Slightly taller
    lv_obj_set_pos(g_wifi_password_state.keyboard, 0, -40);
    lv_keyboard_set_textarea(g_wifi_password_state.keyboard, g_wifi_password_state.textarea);
    lv_obj_set_style_bg_color(g_wifi_password_state.keyboard, lv_color_hex(0x1A1A1A), 0);

    // Connect button (below keyboard)
    lv_obj_t* btn_connect = lv_btn_create(dialog_box);
    lv_obj_set_size(btn_connect, 160, 40);
    lv_obj_set_pos(btn_connect, 0, 295); // Below keyboard
    lv_obj_set_style_bg_color(btn_connect, lv_color_hex(0x00AA00), 0);
    lv_obj_add_event_cb(btn_connect, onPasswordDialogConnect, LV_EVENT_CLICKED, nullptr);

    lv_obj_t* lbl_connect = lv_label_create(btn_connect);
    lv_label_set_text(lbl_connect, "Connect");
    lv_obj_set_style_text_color(lbl_connect, lv_color_hex(0xFFFFFF), 0);
    lv_obj_center(lbl_connect);

    // Cancel button (below keyboard)
    lv_obj_t* btn_cancel = lv_btn_create(dialog_box);
    lv_obj_set_size(btn_cancel, 160, 40);
    lv_obj_set_pos(btn_cancel, 170, 295);  // Below keyboard
    lv_obj_set_style_bg_color(btn_cancel, lv_color_hex(0xAA0000), 0);
    lv_obj_add_event_cb(btn_cancel, onPasswordDialogCancel, LV_EVENT_CLICKED, nullptr);

    lv_obj_t* lbl_cancel = lv_label_create(btn_cancel);
    lv_label_set_text(lbl_cancel, "Cancel");
    lv_obj_set_style_text_color(lbl_cancel, lv_color_hex(0xFFFFFF), 0);
    lv_obj_center(lbl_cancel);

    Serial.println("[WIFI] Password dialog created");
}

static void onNetworkSelected(lv_event_t* e) {
    lv_obj_t* btn = lv_event_get_target(e);

    // Get network index from button user data
    int network_idx = (int)(intptr_t)lv_obj_get_user_data(btn);

    // Get network info directly from WiFi scan results
    String ssid = WiFi.SSID(network_idx);
    int32_t rssi = WiFi.RSSI(network_idx);
    wifi_auth_mode_t encryption = WiFi.encryptionType(network_idx);

    if (ssid.isEmpty()) {
        Serial.println("[WIFI] ERROR: Invalid network index");
        return;
    }

    Serial.printf("[WIFI] Network selected: %s (RSSI: %d dBm)\n", ssid.c_str(), rssi);

    // Close network list modal first
    if (g_network_list_modal) {
        lv_obj_del(g_network_list_modal);
        g_network_list_modal = nullptr;
    }

    if (encryption == WIFI_AUTH_OPEN) {
        Serial.println("[WIFI] Open network - connecting directly");
        // Connect to open network with empty password
        if (wifi_manager::connect(ssid, "")) {
            Serial.println("[WIFI] Connection to open network initiated");
        } else {
            Serial.println("[WIFI] ERROR: Failed to connect to open network");
        }
    } else {
        // Show password dialog for secured networks
        showPasswordDialog(ssid, encryption);
    }
}

static void onPasswordDialogConnect(lv_event_t* e) {
    Serial.println("[WIFI] Connect button clicked");

    // Get password from textarea
    const char* password = lv_textarea_get_text(g_wifi_password_state.textarea);

    Serial.printf("[WIFI] Attempting to connect to: %s\n", g_wifi_password_state.ssid.c_str());
    Serial.printf("[WIFI] Password length: %d characters\n", strlen(password));

    // Connect using WiFi manager (automatically saves credentials to NVS)
    if (wifi_manager::connect(g_wifi_password_state.ssid, password)) {
        Serial.println("[WIFI] Connection initiated - use 'wifi status' to monitor");
        // Connection happens asynchronously - wifi_manager::update() will handle it
    } else {
        Serial.println("[WIFI] ERROR: Failed to initiate connection");
    }

    // Close dialog
    if (g_wifi_password_state.dialog) {
        lv_obj_del(g_wifi_password_state.dialog);
        g_wifi_password_state.dialog = nullptr;
        g_wifi_password_state.textarea = nullptr;
        g_wifi_password_state.keyboard = nullptr;
    }
}

static void onPasswordDialogCancel(lv_event_t* e) {
    Serial.println("[WIFI] Cancel button clicked");

    // Close dialog
    if (g_wifi_password_state.dialog) {
        lv_obj_del(g_wifi_password_state.dialog);
        g_wifi_password_state.dialog = nullptr;
        g_wifi_password_state.textarea = nullptr;
        g_wifi_password_state.keyboard = nullptr;
    }
}

static void showNetworkListModal() {
    Serial.println("[WIFI] Showing network list modal");

    // Create modal background
    g_network_list_modal = lv_obj_create(lv_scr_act());
    lv_obj_set_size(g_network_list_modal, 480, 480);
    lv_obj_set_style_bg_color(g_network_list_modal, lv_color_hex(0x000000), 0);
    lv_obj_set_style_bg_opa(g_network_list_modal, LV_OPA_80, 0);
    lv_obj_set_style_border_width(g_network_list_modal, 0, 0);
    lv_obj_clear_flag(g_network_list_modal, LV_OBJ_FLAG_SCROLLABLE);

    // Create dialog box
    lv_obj_t* dialog_box = lv_obj_create(g_network_list_modal);
    lv_obj_set_size(dialog_box, 360, 420);
    lv_obj_align(dialog_box, LV_ALIGN_CENTER, 0, 0);
    lv_obj_set_style_bg_color(dialog_box, lv_color_hex(0x2A2A2A), 0);
    lv_obj_set_style_border_width(dialog_box, 2, 0);
    lv_obj_set_style_border_color(dialog_box, lv_color_hex(0x0080FF), 0);
    lv_obj_clear_flag(dialog_box, LV_OBJ_FLAG_SCROLLABLE);

    // Title
    lv_obj_t* lbl_title = lv_label_create(dialog_box);
    lv_label_set_text(lbl_title, "Select Network");
    lv_obj_set_style_text_font(lbl_title, &lv_font_montserrat_18, 0);
    lv_obj_set_style_text_color(lbl_title, lv_color_hex(0xFFFFFF), 0);
    lv_obj_set_pos(lbl_title, 10, 10);

    // Network list container (scrollable)
    lv_obj_t* list_container = lv_obj_create(dialog_box);
    lv_obj_set_size(list_container, 340, 320);
    lv_obj_set_pos(list_container, 10, 45);
    lv_obj_set_style_bg_color(list_container, lv_color_hex(0x1A1A1A), 0);
    lv_obj_set_style_border_width(list_container, 1, 0);
    lv_obj_set_style_border_color(list_container, lv_color_hex(0x404040), 0);
    lv_obj_set_scrollbar_mode(list_container, LV_SCROLLBAR_MODE_AUTO);

    // Network list (will be populated dynamically)
    lv_obj_t* network_list = lv_list_create(list_container);
    lv_obj_set_size(network_list, lv_pct(100), lv_pct(100));
    lv_obj_set_style_bg_color(network_list, lv_color_hex(0x1A1A1A), 0);
    lv_obj_set_style_border_width(network_list, 0, 0);

    // Style list items to match dark theme
    lv_obj_set_style_bg_color(network_list, lv_color_hex(0x1A1A1A), LV_PART_ITEMS);
    lv_obj_set_style_bg_opa(network_list, LV_OPA_COVER, LV_PART_ITEMS);

    // Show "Scanning..." message
    lv_obj_t* item = lv_list_add_text(network_list, "Scanning for networks...");
    lv_obj_set_style_text_color(item, lv_color_hex(0x00FF00), 0);
    lv_obj_set_style_bg_color(item, lv_color_hex(0x1A1A1A), 0);
    lv_obj_set_style_bg_opa(item, LV_OPA_COVER, 0);

    // Close button
    lv_obj_t* btn_close = lv_btn_create(dialog_box);
    lv_obj_set_size(btn_close, 340, 45);
    lv_obj_set_pos(btn_close, 10, 370);
    lv_obj_set_style_bg_color(btn_close, lv_color_hex(0x666666), 0);
    lv_obj_add_event_cb(btn_close, onNetworkListClose, LV_EVENT_CLICKED, nullptr);

    lv_obj_t* lbl_close = lv_label_create(btn_close);
    lv_label_set_text(lbl_close, "Close");
    lv_obj_set_style_text_color(lbl_close, lv_color_hex(0xFFFFFF), 0);
    lv_obj_center(lbl_close);

    // Create timer to check for scan completion every 500ms
    lv_timer_t* scan_timer = lv_timer_create(onScanCheckTimer, 500, network_list);
    Serial.println("[WIFI] Network list modal created, polling for scan results");
}

static void onNetworkListClose(lv_event_t* e) {
    Serial.println("[WIFI] Network list close button clicked");

    // Close modal
    if (g_network_list_modal) {
        lv_obj_del(g_network_list_modal);
        g_network_list_modal = nullptr;
    }
}

static void onForgetNetwork(lv_event_t* e) {
    Serial.println("[WIFI] Forget Network button clicked");

    // Disconnect and forget saved credentials
    if (wifi_manager::disconnect(true)) {
        Serial.println("[WIFI] Network forgotten successfully");
        // Update UI status
        settings_screen::updateWiFiStatus();
    } else {
        Serial.println("[WIFI] Failed to forget network");
    }
}

static void onNTPToggled(lv_event_t* e) {
    lv_obj_t* switch_obj = lv_event_get_target(e);
    bool enabled = lv_obj_has_state(switch_obj, LV_STATE_CHECKED);

    Serial.printf("[NTP] Auto-sync toggled: %s\n", enabled ? "ON" : "OFF");

    // Save to NVS for persistence
    settings_manager::saveNTPAutoSync(enabled);

    // Update NTP client setting
    ntp_client::setAutoSync(enabled);

    // If enabled and WiFi connected, trigger immediate sync
    if (enabled && wifi_manager::isConnected()) {
        Serial.println("[NTP] Triggering immediate sync on enable");
        ntp_client::sync();
    }

    // Update status display
    settings_screen::updateNTPStatus();
}

static void onBrightnessChanged(lv_event_t* e) {
    lv_obj_t* slider = lv_event_get_target(e);
    int32_t value_percent = lv_slider_get_value(slider);

    // Enforce minimum 5% to ensure screen visibility
    if (value_percent < 5) {
        value_percent = 5;
        lv_slider_set_value(slider, value_percent, LV_ANIM_OFF);
    }

    // Convert percentage (5-100) to backlight value (0-255)
    uint8_t backlight_value = (value_percent * 255) / 100;

    Serial.printf("[SETTINGS] Brightness changed to: %d%% (raw: %d)\n",
                  (int)value_percent, backlight_value);

    // Always update backlight immediately for instant feedback
    backlight::set(backlight_value);

    // Save raw value to NVS for persistence
    settings_manager::saveBrightness(backlight_value);

    // Update auto-brightness config with new day brightness preference
    if (auto_brightness::isEnabled()) {
        auto_brightness::Config cfg = auto_brightness::getConfig();
        cfg.day_brightness_percent = value_percent;
        auto_brightness::setConfig(cfg);
        Serial.printf("[SETTINGS] Updated auto-brightness day preference to %d%%\n", value_percent);
    }

    // Update value label to show percentage
    lv_obj_t* label = (lv_obj_t*)lv_obj_get_user_data(slider);
    if (label) {
        char text[8];
        snprintf(text, sizeof(text), "%d%%", (int)value_percent);
        lv_label_set_text(label, text);
    }
}

static void onAutoBrightnessToggled(lv_event_t* e) {
    lv_obj_t* switch_obj = lv_event_get_target(e);
    bool enabled = lv_obj_has_state(switch_obj, LV_STATE_CHECKED);

    Serial.printf("[SETTINGS] Auto-brightness toggled: %s\n", enabled ? "ON" : "OFF");

    // Enable/disable auto-brightness system
    auto_brightness::setEnabled(enabled);

    // Show/hide info label (reusing g_night_slider_container pointer)
    if (g_night_slider_container) {
        if (enabled) {
            lv_obj_clear_flag(g_night_slider_container, LV_OBJ_FLAG_HIDDEN);
        } else {
            lv_obj_add_flag(g_night_slider_container, LV_OBJ_FLAG_HIDDEN);
        }
    }

    // Manual brightness slider is always enabled
    // User can adjust their preferred brightness at any time
    // When auto-brightness is ON: slider sets the "daytime" brightness preference
    // When auto-brightness is OFF: slider directly controls current brightness
}

static void onBackButtonClicked(lv_event_t* e) {
    Serial.println("[SETTINGS] Back button clicked");
    settings_screen::close();
}
