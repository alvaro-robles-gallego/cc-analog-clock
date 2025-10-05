#ifndef NTP_CLIENT_H
#define NTP_CLIENT_H

#include <Arduino.h>

namespace ntp_client {

// NTP sync result codes
enum class SyncResult {
    SUCCESS,           // Time synced successfully
    IN_PROGRESS,       // Sync is in progress
    NO_WIFI,           // WiFi not connected
    TIMEOUT,           // Sync timed out
    FAILED             // Sync failed (other error)
};

// Initialize NTP client
bool init();

// Trigger NTP sync (non-blocking)
// Returns true if sync started, false if already in progress or no WiFi
bool sync(const char* server1 = "pool.ntp.org",
          const char* server2 = "time.google.com",
          const char* server3 = "time.cloudflare.com");

// Check if sync is currently in progress
bool isSyncing();

// Get sync result (call periodically to check status)
SyncResult getSyncResult();

// Get last successful sync time (millis() timestamp)
uint32_t getLastSyncTime();

// Get time since last successful sync (in seconds)
uint32_t getTimeSinceLastSync();

// Update RTC with current system time (after successful NTP sync)
// Returns true if RTC was updated successfully
bool updateRTC();

// Enable/disable automatic NTP sync
void setAutoSync(bool enable);

// Check if auto-sync is enabled
bool getAutoSync();

// Format last sync time as human-readable string
// e.g., "2 min ago", "1 hour ago", "Never"
String getLastSyncString();

// Get sync status as string (for UI display)
String getSyncStatusString();

} // namespace ntp_client

#endif // NTP_CLIENT_H
