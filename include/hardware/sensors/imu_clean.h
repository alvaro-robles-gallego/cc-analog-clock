#pragma once
#include <Arduino.h>

/**
 * @file imu_clean.h
 * @brief Clean C++ wrapper for QMI8658 IMU with no global state
 *
 * This class provides a thread-safe, object-oriented interface to the IMU
 * without relying on global variables or vendor code globals.
 */

class IMUClean {
public:
    // Configuration for IMU behavior
    struct Config {
        float lsb_per_g = 16384.0f;   // Scale factor for acceleration readings
        int   rot_deg   = 90;         // Rotation: 0/90/180/270 degrees
        int   flip_x    = -1;         // X-axis flip: +1 or -1
        int   flip_y    = -1;         // Y-axis flip: +1 or -1
        float lpf_alpha = 0.12f;      // Low-pass filter coefficient (0.0-1.0)
    };

    // IMU sensor data
    struct Data {
        float ax, ay, az;             // Acceleration in g-units
        float gx, gy, gz;             // Angular velocity in dps
        uint32_t timestamp_ms;        // Reading timestamp
        bool valid;                   // Data validity flag
    };

    // Screen mapping result
    struct ScreenPos {
        int x, y;                     // Screen coordinates
        bool valid;                   // Position validity
    };

    // Initialize IMU (returns true if device detected)
    bool begin(const Config& config);
    bool begin(); // Default configuration

    // Read current acceleration data (thread-safe)
    bool readAccel(Data& data);

    // Read current gyroscope data (thread-safe)
    bool readGyro(Data& data);

    // Read both accel and gyro data
    bool readAll(Data& accel_data, Data& gyro_data);

    // Map acceleration to screen coordinates for bubble level effect
    ScreenPos mapToScreen(int center_x, int center_y, int radius);

    // Get filtered acceleration values (smoothed)
    bool getFilteredAccel(float& ax, float& ay, float& az);

    // Check if IMU is initialized and responding
    bool isConnected();

    // Get current configuration
    const Config& getConfig() const { return config_; }

    // Update configuration (does not reinitialize hardware)
    void setConfig(const Config& config) { config_ = config; }

private:
    Config config_;
    uint8_t device_address_;
    bool initialized_;

    // Filtered values for smoothing
    float filtered_ax_, filtered_ay_, filtered_az_;

    // Apply orientation transformation
    void applyOrientation(float& x, float& y) const;

    // Low-pass filter implementation
    void updateFilter(float ax, float ay, float az);

    // Hardware communication helpers
    bool detectDevice();
    bool readRawAccel(int16_t& x, int16_t& y, int16_t& z);
    bool readRawGyro(int16_t& x, int16_t& y, int16_t& z);
    void convertRawToG(int16_t raw_x, int16_t raw_y, int16_t raw_z,
                       float& ax, float& ay, float& az);
};

// Global instance for backward compatibility (optional)
extern IMUClean imu_clean;