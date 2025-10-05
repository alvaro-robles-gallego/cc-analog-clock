#include "settings_manager.h"
#include <Preferences.h>
#include <nvs_flash.h>

namespace settings_manager {

// NVS namespace names
static const char* NAMESPACE_SETTINGS = "settings";
static const char* NAMESPACE_WIFI = "wifi";

// NVS keys
static const char* KEY_TIMEZONE = "tz_offset";
static const char* KEY_WIFI_SSID = "ssid";
static const char* KEY_WIFI_PASSWORD = "password";
static const char* KEY_BRIGHTNESS = "brightness";
static const char* KEY_AUTO_BRIGHTNESS = "auto_bright";
static const char* KEY_NIGHT_BRIGHTNESS = "night_bright";

// Preferences object (singleton pattern)
static Preferences prefs;

// Initialization flag
static bool is_initialized = false;

// ============================================================================
// Initialization
// ============================================================================

bool init() {
    if (is_initialized) {
        Serial.println("[SETTINGS] Already initialized");
        return true;
    }

    Serial.println("[SETTINGS] Initializing settings manager...");

    // Initialize NVS flash partition (required on first use)
    esp_err_t err = nvs_flash_init();
    if (err == ESP_ERR_NVS_NO_FREE_PAGES || err == ESP_ERR_NVS_NEW_VERSION_FOUND) {
        // NVS partition was truncated or has incompatible version
        // Erase and re-initialize
        Serial.println("[SETTINGS] NVS partition needs formatting, erasing...");
        err = nvs_flash_erase();
        if (err != ESP_OK) {
            Serial.printf("[SETTINGS] ERROR: Failed to erase NVS: %s\n", esp_err_to_name(err));
            return false;
        }
        err = nvs_flash_init();
        if (err != ESP_OK) {
            Serial.printf("[SETTINGS] ERROR: Failed to re-initialize NVS: %s\n", esp_err_to_name(err));
            return false;
        }
        Serial.println("[SETTINGS] NVS partition formatted successfully");
    } else if (err != ESP_OK) {
        Serial.printf("[SETTINGS] ERROR: NVS init failed: %s\n", esp_err_to_name(err));
        return false;
    } else {
        Serial.println("[SETTINGS] NVS already initialized");
    }

    // Create/open NVS namespace (use write mode to create if doesn't exist)
    if (!prefs.begin(NAMESPACE_SETTINGS, false)) {  // false = read-write (creates if missing)
        Serial.println("[SETTINGS] ERROR: Failed to open NVS namespace");
        return false;
    }
    Serial.println("[SETTINGS] NVS namespace opened/created successfully");
    prefs.end();

    is_initialized = true;
    Serial.println("[SETTINGS] Initialization complete");

    // Print current settings for debugging
    printSettings();

    return true;
}

// ============================================================================
// Timezone Settings
// ============================================================================

bool saveTimezone(int16_t offset_minutes) {
    if (!is_initialized) {
        Serial.println("[SETTINGS] ERROR: Not initialized, call init() first");
        return false;
    }

    // Validate range: -12 hours to +12 hours
    if (offset_minutes < -720 || offset_minutes > 720) {
        Serial.printf("[SETTINGS] ERROR: Invalid timezone offset: %d (must be -720 to +720)\n", offset_minutes);
        return false;
    }

    // Open namespace in write mode
    if (!prefs.begin(NAMESPACE_SETTINGS, false)) {  // false = read-write
        Serial.println("[SETTINGS] ERROR: Failed to open NVS for writing");
        return false;
    }

    // Save timezone offset
    size_t bytes = prefs.putShort(KEY_TIMEZONE, offset_minutes);
    prefs.end();  // IMPORTANT: Always close to commit changes

    if (bytes == 0) {
        Serial.println("[SETTINGS] ERROR: Failed to save timezone");
        return false;
    }

    // Convert minutes to hours for logging
    int hours = offset_minutes / 60;
    int minutes = abs(offset_minutes % 60);
    if (minutes == 0) {
        Serial.printf("[SETTINGS] Timezone saved: UTC%+d:00 (%d minutes)\n", hours, offset_minutes);
    } else {
        Serial.printf("[SETTINGS] Timezone saved: UTC%+d:%02d (%d minutes)\n", hours, minutes, offset_minutes);
    }

    return true;
}

int16_t getTimezone(int16_t default_val) {
    if (!is_initialized) {
        Serial.println("[SETTINGS] WARNING: Not initialized, returning default");
        return default_val;
    }

    // Open namespace in read-only mode
    if (!prefs.begin(NAMESPACE_SETTINGS, true)) {  // true = read-only
        Serial.println("[SETTINGS] ERROR: Failed to open NVS for reading");
        return default_val;
    }

    // Get timezone offset (returns default_val if key doesn't exist)
    int16_t offset = prefs.getShort(KEY_TIMEZONE, default_val);
    prefs.end();

    return offset;
}

// ============================================================================
// Diagnostic Functions
// ============================================================================

bool clearAll() {
    Serial.println("[SETTINGS] WARNING: Clearing all settings (factory reset)...");

    // Clear settings namespace
    if (prefs.begin(NAMESPACE_SETTINGS, false)) {
        prefs.clear();
        prefs.end();
        Serial.println("[SETTINGS] Settings namespace cleared");
    }

    // Clear WiFi namespace (even if not used yet)
    if (prefs.begin(NAMESPACE_WIFI, false)) {
        prefs.clear();
        prefs.end();
        Serial.println("[SETTINGS] WiFi namespace cleared");
    }

    Serial.println("[SETTINGS] Factory reset complete");
    return true;
}

// ============================================================================
// WiFi Settings
// ============================================================================

bool saveWiFi(const String& ssid, const String& password) {
    if (!is_initialized) {
        Serial.println("[SETTINGS] ERROR: Not initialized, call init() first");
        return false;
    }

    // Validate input
    if (ssid.isEmpty() || ssid.length() > 32) {
        Serial.printf("[SETTINGS] ERROR: Invalid SSID length: %d (must be 1-32)\n", ssid.length());
        return false;
    }

    if (password.length() > 64) {
        Serial.printf("[SETTINGS] ERROR: Invalid password length: %d (max 64)\n", password.length());
        return false;
    }

    // Open WiFi namespace in write mode
    if (!prefs.begin(NAMESPACE_WIFI, false)) {
        Serial.println("[SETTINGS] ERROR: Failed to open WiFi namespace for writing");
        return false;
    }

    // Save credentials
    size_t ssid_bytes = prefs.putString(KEY_WIFI_SSID, ssid);
    size_t pass_bytes = prefs.putString(KEY_WIFI_PASSWORD, password);
    prefs.end();

    if (ssid_bytes == 0 || pass_bytes == 0) {
        Serial.println("[SETTINGS] ERROR: Failed to save WiFi credentials");
        return false;
    }

    Serial.printf("[SETTINGS] WiFi credentials saved: SSID=\"%s\" (password: %d chars)\n",
                  ssid.c_str(), password.length());
    return true;
}

bool getWiFi(String& ssid, String& password) {
    if (!is_initialized) {
        Serial.println("[SETTINGS] WARNING: Not initialized, returning empty credentials");
        ssid = "";
        password = "";
        return false;
    }

    // Open WiFi namespace in read-only mode
    if (!prefs.begin(NAMESPACE_WIFI, true)) {
        Serial.println("[SETTINGS] WiFi credentials not found (namespace doesn't exist)");
        ssid = "";
        password = "";
        return false;
    }

    // Retrieve credentials
    ssid = prefs.getString(KEY_WIFI_SSID, "");
    password = prefs.getString(KEY_WIFI_PASSWORD, "");
    prefs.end();

    bool found = !ssid.isEmpty();
    if (found) {
        Serial.printf("[SETTINGS] WiFi credentials retrieved: SSID=\"%s\" (password: %d chars)\n",
                      ssid.c_str(), password.length());
    } else {
        Serial.println("[SETTINGS] No WiFi credentials saved");
    }

    return found;
}

bool hasWiFi() {
    if (!is_initialized) {
        return false;
    }

    // Quick check: try to open namespace and read SSID
    if (!prefs.begin(NAMESPACE_WIFI, true)) {
        return false;  // Namespace doesn't exist
    }

    String ssid = prefs.getString(KEY_WIFI_SSID, "");
    prefs.end();

    return !ssid.isEmpty();
}

bool clearWiFi() {
    if (!is_initialized) {
        Serial.println("[SETTINGS] ERROR: Not initialized");
        return false;
    }

    Serial.println("[SETTINGS] Clearing WiFi credentials (Forget Network)...");

    if (!prefs.begin(NAMESPACE_WIFI, false)) {
        Serial.println("[SETTINGS] ERROR: Failed to open WiFi namespace");
        return false;
    }

    // Clear all keys in WiFi namespace
    prefs.clear();
    prefs.end();

    Serial.println("[SETTINGS] WiFi credentials cleared");
    return true;
}

// ============================================================================
// NTP Settings
// ============================================================================

bool saveNTPAutoSync(bool enabled) {
    if (!is_initialized) {
        Serial.println("[SETTINGS] ERROR: Not initialized, call init() first");
        return false;
    }

    Serial.printf("[SETTINGS] Saving NTP auto-sync: %s\n", enabled ? "enabled" : "disabled");

    if (!prefs.begin(NAMESPACE_SETTINGS, false)) {
        Serial.println("[SETTINGS] ERROR: Failed to open settings namespace");
        return false;
    }

    bool success = prefs.putBool("ntp_auto", enabled);
    prefs.end();

    if (success) {
        Serial.println("[SETTINGS] NTP auto-sync setting saved");
    } else {
        Serial.println("[SETTINGS] ERROR: Failed to save NTP auto-sync setting");
    }

    return success;
}

bool getNTPAutoSync(bool default_val) {
    if (!is_initialized) {
        Serial.println("[SETTINGS] WARNING: Not initialized, returning default");
        return default_val;
    }

    if (!prefs.begin(NAMESPACE_SETTINGS, true)) {
        Serial.println("[SETTINGS] WARNING: Failed to open settings namespace, returning default");
        return default_val;
    }

    bool enabled = prefs.getBool("ntp_auto", default_val);
    prefs.end();

    Serial.printf("[SETTINGS] NTP auto-sync retrieved: %s\n", enabled ? "enabled" : "disabled");
    return enabled;
}

// ============================================================================
// Display Settings
// ============================================================================

bool saveBrightness(uint8_t level) {
    if (!is_initialized) {
        Serial.println("[SETTINGS] ERROR: Not initialized, call init() first");
        return false;
    }

    Serial.printf("[SETTINGS] Saving brightness: %d\n", level);

    if (!prefs.begin(NAMESPACE_SETTINGS, false)) {
        Serial.println("[SETTINGS] ERROR: Failed to open settings namespace");
        return false;
    }

    bool success = prefs.putUChar(KEY_BRIGHTNESS, level);
    prefs.end();

    if (success) {
        Serial.println("[SETTINGS] Brightness setting saved");
    } else {
        Serial.println("[SETTINGS] ERROR: Failed to save brightness setting");
    }

    return success;
}

uint8_t getBrightness(uint8_t default_val) {
    if (!is_initialized) {
        Serial.println("[SETTINGS] WARNING: Not initialized, returning default");
        return default_val;
    }

    if (!prefs.begin(NAMESPACE_SETTINGS, true)) {
        Serial.println("[SETTINGS] WARNING: Failed to open settings namespace, returning default");
        return default_val;
    }

    uint8_t level = prefs.getUChar(KEY_BRIGHTNESS, default_val);
    prefs.end();

    Serial.printf("[SETTINGS] Brightness retrieved: %d\n", level);
    return level;
}

bool saveAutoBrightnessEnabled(bool enabled) {
    if (!is_initialized) {
        Serial.println("[SETTINGS] ERROR: Not initialized, call init() first");
        return false;
    }

    Serial.printf("[SETTINGS] Saving auto-brightness: %s\n", enabled ? "enabled" : "disabled");

    if (!prefs.begin(NAMESPACE_SETTINGS, false)) {
        Serial.println("[SETTINGS] ERROR: Failed to open settings namespace");
        return false;
    }

    bool success = prefs.putBool(KEY_AUTO_BRIGHTNESS, enabled);
    prefs.end();

    if (success) {
        Serial.println("[SETTINGS] Auto-brightness setting saved");
    } else {
        Serial.println("[SETTINGS] ERROR: Failed to save auto-brightness setting");
    }

    return success;
}

bool getAutoBrightnessEnabled(bool default_val) {
    if (!is_initialized) {
        Serial.println("[SETTINGS] WARNING: Not initialized, returning default");
        return default_val;
    }

    if (!prefs.begin(NAMESPACE_SETTINGS, true)) {
        Serial.println("[SETTINGS] WARNING: Failed to open settings namespace, returning default");
        return default_val;
    }

    bool enabled = prefs.getBool(KEY_AUTO_BRIGHTNESS, default_val);
    prefs.end();

    Serial.printf("[SETTINGS] Auto-brightness retrieved: %s\n", enabled ? "enabled" : "disabled");
    return enabled;
}

bool saveNightBrightness(uint8_t level) {
    if (!is_initialized) {
        Serial.println("[SETTINGS] ERROR: Not initialized, call init() first");
        return false;
    }

    // Validate range (1-50%)
    if (level < 1) level = 1;
    if (level > 50) level = 50;

    Serial.printf("[SETTINGS] Saving night brightness: %d%%\n", level);

    if (!prefs.begin(NAMESPACE_SETTINGS, false)) {
        Serial.println("[SETTINGS] ERROR: Failed to open settings namespace");
        return false;
    }

    bool success = prefs.putUChar(KEY_NIGHT_BRIGHTNESS, level);
    prefs.end();

    if (success) {
        Serial.println("[SETTINGS] Night brightness setting saved");
    } else {
        Serial.println("[SETTINGS] ERROR: Failed to save night brightness setting");
    }

    return success;
}

uint8_t getNightBrightness(uint8_t default_val) {
    if (!is_initialized) {
        Serial.println("[SETTINGS] WARNING: Not initialized, returning default");
        return default_val;
    }

    if (!prefs.begin(NAMESPACE_SETTINGS, true)) {
        Serial.println("[SETTINGS] WARNING: Failed to open settings namespace, returning default");
        return default_val;
    }

    uint8_t level = prefs.getUChar(KEY_NIGHT_BRIGHTNESS, default_val);
    prefs.end();

    Serial.printf("[SETTINGS] Night brightness retrieved: %d%%\n", level);
    return level;
}

// ============================================================================
// Diagnostic Functions
// ============================================================================

void printSettings() {
    Serial.println("[SETTINGS] ===== Current Settings =====");

    // Timezone
    int16_t tz_offset = getTimezone(0);
    int hours = tz_offset / 60;
    int minutes = abs(tz_offset % 60);

    if (minutes == 0) {
        Serial.printf("[SETTINGS] Timezone: UTC%+d:00 (%d minutes)\n", hours, tz_offset);
    } else {
        Serial.printf("[SETTINGS] Timezone: UTC%+d:%02d (%d minutes)\n", hours, minutes, tz_offset);
    }

    // WiFi credentials (check if saved, don't print password)
    if (hasWiFi()) {
        String ssid, password;
        if (getWiFi(ssid, password)) {
            Serial.printf("[SETTINGS] WiFi: SSID=\"%s\" (password: %d chars)\n",
                          ssid.c_str(), password.length());
        }
    } else {
        Serial.println("[SETTINGS] WiFi: Not configured");
    }

    // NVS statistics
    if (prefs.begin(NAMESPACE_SETTINGS, true)) {
        size_t free_entries = prefs.freeEntries();
        Serial.printf("[SETTINGS] NVS Free Entries: %u\n", free_entries);
        prefs.end();
    }

    Serial.println("[SETTINGS] ===========================");
}

} // namespace settings_manager
