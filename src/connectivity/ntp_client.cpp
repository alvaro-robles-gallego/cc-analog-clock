#include "connectivity/ntp_client.h"
#include "hardware/connectivity/wifi_manager.h"
#include "hardware/sensors/rtc_pcf85063.h"
#include "utils/settings_manager.h"
#include "ui/settings_screen.h"
#include <time.h>
#include <sys/time.h>

namespace ntp_client {

// ============================================================================
// Internal State
// ============================================================================

static bool is_initialized = false;
static bool auto_sync_enabled = false;
static bool sync_in_progress = false;
static uint32_t sync_start_time = 0;
static uint32_t last_sync_time = 0;
static SyncResult last_sync_result = SyncResult::FAILED;

static const uint32_t SYNC_TIMEOUT_MS = 10000;  // 10 seconds timeout

// ============================================================================
// Public API
// ============================================================================

bool init() {
    if (is_initialized) {
        Serial.println("[NTP] Already initialized");
        return true;
    }

    Serial.println("[NTP] Initializing NTP client...");

    // ESP32 NTP is ready to use once WiFi is connected
    // No explicit initialization needed for configTime()

    is_initialized = true;
    auto_sync_enabled = false;  // Default: manual sync only
    sync_in_progress = false;
    last_sync_time = 0;
    last_sync_result = SyncResult::FAILED;

    Serial.println("[NTP] NTP client initialized");
    return true;
}

bool sync(const char* server1, const char* server2, const char* server3) {
    if (!is_initialized) {
        Serial.println("[NTP] ERROR: Not initialized");
        return false;
    }

    if (sync_in_progress) {
        Serial.println("[NTP] Sync already in progress");
        return false;
    }

    if (!wifi_manager::isConnected()) {
        Serial.println("[NTP] ERROR: WiFi not connected");
        last_sync_result = SyncResult::NO_WIFI;
        return false;
    }

    Serial.println("[NTP] Starting NTP sync...");
    Serial.printf("[NTP] Servers: %s, %s, %s\n", server1, server2, server3);

    // Get POSIX timezone string from settings (includes auto-DST rules)
    String posix_tz = settings_screen::getTimezonePosix();
    Serial.printf("[NTP] Timezone: %s (auto-DST enabled)\n", posix_tz.c_str());

    // Configure ESP32 SNTP client with timezone string
    // This is non-blocking - we need to poll getLocalTime() to check completion
    // configTzTime() automatically handles DST transitions based on POSIX rules
    configTzTime(posix_tz.c_str(), server1, server2, server3);

    sync_in_progress = true;
    sync_start_time = millis();
    last_sync_result = SyncResult::IN_PROGRESS;

    Serial.println("[NTP] NTP sync initiated (check status with getSyncResult())");
    return true;
}

bool isSyncing() {
    return sync_in_progress;
}

SyncResult getSyncResult() {
    if (!sync_in_progress) {
        return last_sync_result;
    }

    // Check if sync timed out
    if (millis() - sync_start_time > SYNC_TIMEOUT_MS) {
        Serial.println("[NTP] Sync timeout");
        sync_in_progress = false;
        last_sync_result = SyncResult::TIMEOUT;
        return SyncResult::TIMEOUT;
    }

    // Try to get time from NTP
    struct tm timeinfo;
    if (getLocalTime(&timeinfo, 0)) {  // 0ms timeout = non-blocking check
        // Success! Time is synced
        Serial.println("[NTP] Sync successful!");
        Serial.printf("[NTP] Time: %04d-%02d-%02d %02d:%02d:%02d\n",
                      timeinfo.tm_year + 1900, timeinfo.tm_mon + 1, timeinfo.tm_mday,
                      timeinfo.tm_hour, timeinfo.tm_min, timeinfo.tm_sec);

        sync_in_progress = false;
        last_sync_time = millis();
        last_sync_result = SyncResult::SUCCESS;

        // Automatically update RTC with synced time
        if (updateRTC()) {
            Serial.println("[NTP] RTC updated with NTP time");
        } else {
            Serial.println("[NTP] WARNING: Failed to update RTC");
        }

        return SyncResult::SUCCESS;
    }

    // Still waiting for sync
    return SyncResult::IN_PROGRESS;
}

uint32_t getLastSyncTime() {
    return last_sync_time;
}

uint32_t getTimeSinceLastSync() {
    if (last_sync_time == 0) {
        return 0xFFFFFFFF;  // Never synced
    }
    return (millis() - last_sync_time) / 1000;  // Convert to seconds
}

bool updateRTC() {
    struct tm timeinfo;
    if (!getLocalTime(&timeinfo, 100)) {
        Serial.println("[NTP] ERROR: Could not get local time for RTC update");
        return false;
    }

    // Update RTC with NTP time
    rtc::Time rtc_time;
    rtc_time.hour = timeinfo.tm_hour;
    rtc_time.minute = timeinfo.tm_min;
    rtc_time.second = timeinfo.tm_sec;
    rtc_time.year = timeinfo.tm_year + 1900;
    rtc_time.month = timeinfo.tm_mon + 1;
    rtc_time.day = timeinfo.tm_mday;
    rtc_time.wday = timeinfo.tm_wday;
    rtc_time.valid = true;

    if (!rtc::set(rtc_time)) {
        Serial.println("[NTP] ERROR: Failed to update RTC");
        return false;
    }

    Serial.printf("[NTP] RTC updated: %04d-%02d-%02d %02d:%02d:%02d\n",
                  rtc_time.year, rtc_time.month, rtc_time.day,
                  rtc_time.hour, rtc_time.minute, rtc_time.second);
    return true;
}

void setAutoSync(bool enable) {
    auto_sync_enabled = enable;
    Serial.printf("[NTP] Auto-sync: %s\n", enable ? "enabled" : "disabled");

    // TODO: Save to NVS
    // settings_manager::setNTPAutoSync(enable);
}

bool getAutoSync() {
    return auto_sync_enabled;
}

String getLastSyncString() {
    if (last_sync_time == 0) {
        return "Never";
    }

    uint32_t seconds_ago = getTimeSinceLastSync();

    if (seconds_ago < 60) {
        return String(seconds_ago) + " sec ago";
    } else if (seconds_ago < 3600) {
        return String(seconds_ago / 60) + " min ago";
    } else if (seconds_ago < 86400) {
        return String(seconds_ago / 3600) + " hour ago";
    } else {
        return String(seconds_ago / 86400) + " days ago";
    }
}

String getSyncStatusString() {
    switch (last_sync_result) {
        case SyncResult::SUCCESS:
            return "Synced: " + getLastSyncString();
        case SyncResult::IN_PROGRESS:
            return "Syncing...";
        case SyncResult::NO_WIFI:
            return "No WiFi";
        case SyncResult::TIMEOUT:
            return "Sync timeout";
        case SyncResult::FAILED:
        default:
            return "Not synced";
    }
}

} // namespace ntp_client
