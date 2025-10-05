#include "scanner.h"
#include "system_config.h"
#include <WiFi.h>
#include <BLEDevice.h>
#include <BLEScan.h>
#include <BLEAdvertisedDevice.h>

namespace scanner {

static int wifi_count = -1;
static int ble_count = -1;
static bool wifi_enabled = true;
static bool ble_enabled = true;
static uint32_t last_wifi_scan = 0;
static uint32_t last_ble_scan = 0;

// WiFiNetwork helper functions
bool WiFiNetwork::isOpen() const {
    return encryptionType == WIFI_AUTH_OPEN;
}

int WiFiNetwork::getSignalStrength() const {
    // Convert RSSI to 0-4 signal bars
    if (rssi >= -50) return 4;  // Excellent
    if (rssi >= -60) return 3;  // Good
    if (rssi >= -70) return 2;  // Fair
    if (rssi >= -80) return 1;  // Weak
    return 0;  // Very weak
}

void init() {
    // Initialize WiFi
    WiFi.mode(WIFI_STA);
    WiFi.disconnect(true);
    delay(50);
    WiFi.scanDelete();
    Serial.println("[SCAN] WiFi initialized");

    // Initialize standard ESP32 BLE
    BLEDevice::init("");
    Serial.println("[SCAN] BLE initialized");

    // Start initial scans
    WiFi.scanNetworks(true); // async
    last_wifi_scan = millis();
    last_ble_scan = millis();
}

void update() {
    uint32_t now = millis();

    // WiFi scanning (configurable interval)
    if (wifi_enabled && (now - last_wifi_scan >= system_config::timing::WIFI_SCAN_INTERVAL_MS)) {
        int status = WiFi.scanComplete();
        if (status >= 0) {
            wifi_count = status;
            WiFi.scanDelete();
        } else if (status == WIFI_SCAN_FAILED) {
            WiFi.scanDelete();
        }

        // Start next scan
        if (status != WIFI_SCAN_RUNNING) {
            WiFi.scanNetworks(true);
            last_wifi_scan = now;
        }
    }

    // BLE scanning (configurable interval)
    if (ble_enabled && (now - last_ble_scan >= system_config::timing::BLE_SCAN_INTERVAL_MS)) {
        BLEScan* pScan = BLEDevice::getScan();
        pScan->setActiveScan(false); // passive scan to reduce load
        pScan->setInterval(160);     // scan interval
        pScan->setWindow(80);        // scan window

        // Configurable scan duration
        BLEScanResults scanResults = pScan->start(system_config::timing::BLE_SCAN_DURATION_MS / 1000, false);
        ble_count = scanResults.getCount();

        pScan->clearResults();
        last_ble_scan = now;
    }
}

int getWiFiCount() { return wifi_count; }
int getBLECount() { return ble_count; }

bool getWiFiNetwork(int index, WiFiNetwork& network) {
    int scanResult = WiFi.scanComplete();

    // Check if scan is complete and index is valid
    if (scanResult <= 0 || index < 0 || index >= scanResult) {
        return false;
    }

    // Populate network info
    network.ssid = WiFi.SSID(index);
    network.rssi = WiFi.RSSI(index);
    network.encryptionType = WiFi.encryptionType(index);

    return true;
}

void triggerWiFiScan() {
    Serial.println("[SCAN] Manual WiFi scan triggered");
    WiFi.scanDelete();
    WiFi.scanNetworks(true);  // Async scan
    last_wifi_scan = millis();
}

void setWiFiEnabled(bool enabled) {
    wifi_enabled = enabled;
}

void setBLEEnabled(bool enabled) {
    ble_enabled = enabled;
}

bool isWiFiEnabled() { return wifi_enabled; }
bool isBLEEnabled() { return ble_enabled; }

} // namespace scanner