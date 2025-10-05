#pragma once
#include <Arduino.h>

namespace scanner {
    // WiFi network info structure
    struct WiFiNetwork {
        String ssid;
        int32_t rssi;
        uint8_t encryptionType;  // WIFI_AUTH_OPEN, WIFI_AUTH_WPA2_PSK, etc.
        bool isOpen() const;
        int getSignalStrength() const;  // Returns 0-4 bars
    };

    void init();
    void update();

    int getWiFiCount();
    int getBLECount();

    // Get WiFi network details
    bool getWiFiNetwork(int index, WiFiNetwork& network);
    void triggerWiFiScan();  // Force immediate scan

    void setWiFiEnabled(bool enabled);
    void setBLEEnabled(bool enabled);

    bool isWiFiEnabled();
    bool isBLEEnabled();
}