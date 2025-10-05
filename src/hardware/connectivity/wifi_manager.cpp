#include "wifi_manager.h"
#include "settings_manager.h"
#include <WiFi.h>

namespace wifi_manager {

// ============================================================================
// Internal State
// ============================================================================

static ConnectionStatus current_status = ConnectionStatus::DISCONNECTED;
static bool auto_reconnect_enabled = true;
static bool is_initialized = false;

// Connection timing
static uint32_t connection_start_time = 0;
static uint32_t connection_timeout_ms = 15000;  // 15 seconds default
static uint32_t last_update_time = 0;

// Saved credentials (for reconnect)
static String saved_ssid = "";
static String saved_password = "";

// ============================================================================
// Helper Functions
// ============================================================================

static void updateStatus(ConnectionStatus new_status) {
    if (new_status != current_status) {
        current_status = new_status;
        Serial.printf("[WIFI_MGR] Status changed: %s\n", getStatusString().c_str());
    }
}

static bool hasTimedOut() {
    if (connection_start_time == 0) return false;
    return (millis() - connection_start_time) > connection_timeout_ms;
}

// ============================================================================
// Public API
// ============================================================================

bool init() {
    if (is_initialized) {
        Serial.println("[WIFI_MGR] Already initialized");
        return true;
    }

    Serial.println("[WIFI_MGR] Initializing WiFi manager...");

    // NOTE: WiFi.mode(WIFI_STA) already called by scanner::init()
    // Don't call it again to avoid conflicts

    // Enable auto-reconnect by default
    WiFi.setAutoReconnect(true);

    // Set hostname
    WiFi.setHostname("analog-clock");

    is_initialized = true;
    updateStatus(ConnectionStatus::DISCONNECTED);
    last_update_time = millis();

    Serial.println("[WIFI_MGR] WiFi manager initialized");
    return true;
}

bool connect(const String& ssid, const String& password, uint32_t timeout_ms) {
    if (!is_initialized) {
        Serial.println("[WIFI_MGR] ERROR: Not initialized, call init() first");
        return false;
    }

    if (ssid.isEmpty()) {
        Serial.println("[WIFI_MGR] ERROR: SSID cannot be empty");
        return false;
    }

    Serial.printf("[WIFI_MGR] Connecting to: %s\n", ssid.c_str());

    // Save credentials to NVS
    if (!settings_manager::saveWiFi(ssid, password)) {
        Serial.println("[WIFI_MGR] WARNING: Failed to save credentials to NVS");
        // Continue anyway - connection might still work
    }

    // Store credentials in RAM for reconnect
    saved_ssid = ssid;
    saved_password = password;

    // Only disconnect if we're currently connected to a DIFFERENT network
    if (WiFi.status() == WL_CONNECTED && WiFi.SSID() != ssid) {
        Serial.println("[WIFI_MGR] Disconnecting from current network");
        WiFi.disconnect(false);  // false = don't clear WiFi config
        delay(100);  // Small delay to ensure disconnect completes
    }

    // Start connection attempt
    connection_timeout_ms = timeout_ms;
    connection_start_time = millis();
    updateStatus(ConnectionStatus::CONNECTING);

    // Begin connection (non-blocking)
    if (password.isEmpty()) {
        Serial.println("[WIFI_MGR] Connecting to open network");
        WiFi.begin(ssid.c_str());
    } else {
        Serial.printf("[WIFI_MGR] Connecting with password (%d chars)\n", password.length());
        WiFi.begin(ssid.c_str(), password.c_str());
    }

    return true;
}

bool autoConnect(uint32_t timeout_ms) {
    if (!is_initialized) {
        Serial.println("[WIFI_MGR] ERROR: Not initialized, call init() first");
        return false;
    }

    Serial.println("[WIFI_MGR] Auto-connect: Loading credentials from NVS...");

    // Load credentials from NVS
    String ssid, password;
    if (!settings_manager::getWiFi(ssid, password)) {
        Serial.println("[WIFI_MGR] No saved credentials found");
        return false;
    }

    Serial.printf("[WIFI_MGR] Found saved credentials: SSID=\"%s\"\n", ssid.c_str());

    // Connect using saved credentials
    return connect(ssid, password, timeout_ms);
}

bool disconnect(bool forget) {
    if (!is_initialized) {
        Serial.println("[WIFI_MGR] ERROR: Not initialized");
        return false;
    }

    Serial.printf("[WIFI_MGR] Disconnecting (forget=%s)\n", forget ? "true" : "false");

    // Disconnect from WiFi
    WiFi.disconnect(true);  // true = clear WiFi config

    // Clear saved credentials if requested
    if (forget) {
        settings_manager::clearWiFi();
        saved_ssid = "";
        saved_password = "";
        Serial.println("[WIFI_MGR] WiFi credentials cleared (Forget Network)");
    }

    // Reset connection state
    connection_start_time = 0;
    updateStatus(ConnectionStatus::DISCONNECTED);

    return true;
}

bool isConnected() {
    return WiFi.status() == WL_CONNECTED && WiFi.localIP() != IPAddress(0, 0, 0, 0);
}

ConnectionStatus getConnectionStatus() {
    return current_status;
}

String getStatusString() {
    switch (current_status) {
        case ConnectionStatus::DISCONNECTED:
            return "Disconnected";
        case ConnectionStatus::CONNECTING:
            return "Connecting...";
        case ConnectionStatus::CONNECTED:
            return "Connected";
        case ConnectionStatus::FAILED:
            return "Connection Failed";
        case ConnectionStatus::RECONNECTING:
            return "Reconnecting...";
        default:
            return "Unknown";
    }
}

String getSSID() {
    if (isConnected()) {
        return WiFi.SSID();
    }
    return "";
}

String getIPAddress() {
    if (isConnected()) {
        return WiFi.localIP().toString();
    }
    return "0.0.0.0";
}

int32_t getRSSI() {
    if (isConnected()) {
        return WiFi.RSSI();
    }
    return 0;
}

uint8_t getSignalPercent() {
    if (!isConnected()) return 0;

    int32_t rssi = WiFi.RSSI();

    // Convert RSSI to percentage (rough approximation)
    // -30 dBm = 100% (excellent)
    // -90 dBm = 0% (unusable)
    if (rssi >= -30) return 100;
    if (rssi <= -90) return 0;

    // Linear interpolation between -90 and -30
    return (uint8_t)(((rssi + 90) * 100) / 60);
}

void update() {
    if (!is_initialized) return;

    last_update_time = millis();
    wl_status_t wifi_status = WiFi.status();

    // State machine based on current status
    switch (current_status) {
        case ConnectionStatus::CONNECTING:
            if (wifi_status == WL_CONNECTED) {
                // Connection successful!
                connection_start_time = 0;
                updateStatus(ConnectionStatus::CONNECTED);
                Serial.printf("[WIFI_MGR] Connected! IP: %s, RSSI: %d dBm\n",
                              getIPAddress().c_str(), getRSSI());
            } else if (hasTimedOut()) {
                // Connection timeout
                connection_start_time = 0;
                updateStatus(ConnectionStatus::FAILED);
                Serial.println("[WIFI_MGR] Connection timeout");
                WiFi.disconnect(false);
            } else if (wifi_status == WL_CONNECT_FAILED || wifi_status == WL_NO_SSID_AVAIL) {
                // Connection failed immediately
                connection_start_time = 0;
                updateStatus(ConnectionStatus::FAILED);
                Serial.printf("[WIFI_MGR] Connection failed: status=%d\n", wifi_status);
                WiFi.disconnect(false);
            }
            break;

        case ConnectionStatus::CONNECTED:
            if (wifi_status != WL_CONNECTED) {
                // Lost connection
                Serial.println("[WIFI_MGR] Connection lost");
                if (auto_reconnect_enabled && !saved_ssid.isEmpty()) {
                    // Attempt auto-reconnect
                    Serial.println("[WIFI_MGR] Auto-reconnect enabled, attempting to reconnect...");
                    updateStatus(ConnectionStatus::RECONNECTING);
                    connection_start_time = millis();
                    WiFi.begin(saved_ssid.c_str(), saved_password.c_str());
                } else {
                    updateStatus(ConnectionStatus::DISCONNECTED);
                }
            }
            break;

        case ConnectionStatus::RECONNECTING:
            if (wifi_status == WL_CONNECTED) {
                // Reconnection successful
                connection_start_time = 0;
                updateStatus(ConnectionStatus::CONNECTED);
                Serial.printf("[WIFI_MGR] Reconnected! IP: %s\n", getIPAddress().c_str());
            } else if (hasTimedOut()) {
                // Reconnection timeout - give up for now
                connection_start_time = 0;
                updateStatus(ConnectionStatus::DISCONNECTED);
                Serial.println("[WIFI_MGR] Reconnection timeout, will retry later");
                WiFi.disconnect(false);
            }
            break;

        case ConnectionStatus::FAILED:
        case ConnectionStatus::DISCONNECTED:
            // Do nothing - waiting for user action or auto-reconnect trigger
            break;
    }
}

void setAutoReconnect(bool enable) {
    auto_reconnect_enabled = enable;
    WiFi.setAutoReconnect(enable);
    Serial.printf("[WIFI_MGR] Auto-reconnect: %s\n", enable ? "enabled" : "disabled");
}

bool getAutoReconnect() {
    return auto_reconnect_enabled;
}

uint32_t getTimeSinceLastUpdate() {
    return millis() - last_update_time;
}

void printStatus() {
    Serial.println("[WIFI_MGR] ===== WiFi Status =====");
    Serial.printf("[WIFI_MGR] Status: %s\n", getStatusString().c_str());
    Serial.printf("[WIFI_MGR] WiFi.status(): %d\n", WiFi.status());

    if (isConnected()) {
        Serial.printf("[WIFI_MGR] SSID: %s\n", getSSID().c_str());
        Serial.printf("[WIFI_MGR] IP: %s\n", getIPAddress().c_str());
        Serial.printf("[WIFI_MGR] RSSI: %d dBm (%d%%)\n", getRSSI(), getSignalPercent());
        Serial.printf("[WIFI_MGR] Gateway: %s\n", WiFi.gatewayIP().toString().c_str());
        Serial.printf("[WIFI_MGR] DNS: %s\n", WiFi.dnsIP().toString().c_str());
    } else if (!saved_ssid.isEmpty()) {
        Serial.printf("[WIFI_MGR] Last SSID: %s\n", saved_ssid.c_str());
    }

    Serial.printf("[WIFI_MGR] Auto-reconnect: %s\n", auto_reconnect_enabled ? "enabled" : "disabled");
    Serial.printf("[WIFI_MGR] Time since update: %lu ms\n", getTimeSinceLastUpdate());
    Serial.println("[WIFI_MGR] ========================");
}

} // namespace wifi_manager
