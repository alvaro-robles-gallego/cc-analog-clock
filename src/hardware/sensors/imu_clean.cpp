#include "imu_clean.h"
#include "i2c_manager.h"
#include "gyro_qmi8658.h"  // For register definitions only

// Global instance for easy access
IMUClean imu_clean;

bool IMUClean::begin() {
    Config default_config;
    return begin(default_config);
}

bool IMUClean::begin(const Config& config) {
    config_ = config;
    initialized_ = false;
    device_address_ = 0;

    // Initialize filtered values
    filtered_ax_ = 0.0f;
    filtered_ay_ = 0.0f;
    filtered_az_ = 1.0f;  // Default to 1g down

    // Detect device on either address
    if (detectDevice()) {
        initialized_ = true;
        Serial.printf("[IMU_CLEAN] Initialized on address 0x%02X\n", device_address_);
        return true;
    }

    Serial.println("[IMU_CLEAN] Device not found on either address");
    return false;
}

bool IMUClean::detectDevice() {
    // Try both possible I2C addresses
    uint8_t revision_id = 0;

    // Try address 0x6B first (seems to be working address for this hardware)
    if (i2c_manager::readByte(i2c_manager::IMU_DEVICE_LOW, QMI8658_REVISION_ID, revision_id)) {
        device_address_ = 0x6B;
        return true;
    }

    // Try address 0x6A
    if (i2c_manager::readByte(i2c_manager::IMU_DEVICE_HIGH, QMI8658_REVISION_ID, revision_id)) {
        device_address_ = 0x6A;
        return true;
    }

    return false;
}

bool IMUClean::readAccel(Data& data) {
    if (!initialized_) {
        data.valid = false;
        return false;
    }

    int16_t raw_x, raw_y, raw_z;
    if (!readRawAccel(raw_x, raw_y, raw_z)) {
        data.valid = false;
        return false;
    }

    convertRawToG(raw_x, raw_y, raw_z, data.ax, data.ay, data.az);
    updateFilter(data.ax, data.ay, data.az);

    data.timestamp_ms = millis();
    data.valid = true;
    return true;
}

bool IMUClean::readGyro(Data& data) {
    if (!initialized_) {
        data.valid = false;
        return false;
    }

    int16_t raw_x, raw_y, raw_z;
    if (!readRawGyro(raw_x, raw_y, raw_z)) {
        data.valid = false;
        return false;
    }

    // Convert to degrees per second (using typical scale factors)
    // This assumes the device is configured for a specific range
    // For 64 DPS range: 64.0 / 32768.0 = scale factor
    const float gyro_scale = 64.0f / 32768.0f;
    data.gx = raw_x * gyro_scale;
    data.gy = raw_y * gyro_scale;
    data.gz = raw_z * gyro_scale;

    data.timestamp_ms = millis();
    data.valid = true;
    return true;
}

bool IMUClean::readAll(Data& accel_data, Data& gyro_data) {
    bool accel_ok = readAccel(accel_data);
    bool gyro_ok = readGyro(gyro_data);
    return accel_ok && gyro_ok;
}

IMUClean::ScreenPos IMUClean::mapToScreen(int center_x, int center_y, int radius) {
    ScreenPos result;
    result.valid = false;

    float ax, ay, az;
    if (!getFilteredAccel(ax, ay, az)) {
        return result;
    }

    // Apply orientation transformation
    float gx = ax, gy = ay;
    applyOrientation(gx, gy);

    // Convert to pitch/roll angles
    float pitch = atan2f(-gx, sqrtf(gy*gy + az*az));
    float roll  = atan2f(gy, az);

    // Map to screen coordinates using sine for better travel
    float sx = sinf(roll);
    float sy = sinf(pitch);

    result.x = center_x + (int)(sx * (radius - 4));
    result.y = center_y + (int)(sy * (radius - 4));
    result.valid = true;

    return result;
}

bool IMUClean::getFilteredAccel(float& ax, float& ay, float& az) {
    if (!initialized_) {
        return false;
    }

    ax = filtered_ax_;
    ay = filtered_ay_;
    az = filtered_az_;
    return true;
}

bool IMUClean::isConnected() {
    if (!initialized_) {
        return false;
    }

    // Simple connectivity check - try to read revision ID
    uint8_t revision_id = 0;
    i2c_manager::DeviceHandle device = (device_address_ == 0x6B) ?
        i2c_manager::IMU_DEVICE_LOW : i2c_manager::IMU_DEVICE_HIGH;

    return i2c_manager::readByte(device, QMI8658_REVISION_ID, revision_id);
}

void IMUClean::applyOrientation(float& x, float& y) const {
    float rx = x, ry = y;

    // Apply rotation
    switch(config_.rot_deg) {
        case 0:   rx = x;  ry = y;  break;
        case 90:  rx = y;  ry = -x; break;
        case 180: rx = -x; ry = -y; break;
        case 270: rx = -y; ry = x;  break;
    }

    // Apply flips
    x = config_.flip_x * rx;
    y = config_.flip_y * ry;
}

void IMUClean::updateFilter(float ax, float ay, float az) {
    // Simple low-pass filter
    const float alpha = config_.lpf_alpha;
    filtered_ax_ = filtered_ax_ * (1.0f - alpha) + ax * alpha;
    filtered_ay_ = filtered_ay_ * (1.0f - alpha) + ay * alpha;
    filtered_az_ = filtered_az_ * (1.0f - alpha) + az * alpha;
}

bool IMUClean::readRawAccel(int16_t& x, int16_t& y, int16_t& z) {
    uint8_t buf[6];

    i2c_manager::DeviceHandle device = (device_address_ == 0x6B) ?
        i2c_manager::IMU_DEVICE_LOW : i2c_manager::IMU_DEVICE_HIGH;

    if (!i2c_manager::read(device, QMI8658_AX_L, buf, 6)) {
        return false;
    }

    x = (int16_t)((buf[1] << 8) | buf[0]);
    y = (int16_t)((buf[3] << 8) | buf[2]);
    z = (int16_t)((buf[5] << 8) | buf[4]);

    return true;
}

bool IMUClean::readRawGyro(int16_t& x, int16_t& y, int16_t& z) {
    uint8_t buf[6];

    i2c_manager::DeviceHandle device = (device_address_ == 0x6B) ?
        i2c_manager::IMU_DEVICE_LOW : i2c_manager::IMU_DEVICE_HIGH;

    if (!i2c_manager::read(device, QMI8658_GX_L, buf, 6)) {
        return false;
    }

    x = (int16_t)((buf[1] << 8) | buf[0]);
    y = (int16_t)((buf[3] << 8) | buf[2]);
    z = (int16_t)((buf[5] << 8) | buf[4]);

    return true;
}

void IMUClean::convertRawToG(int16_t raw_x, int16_t raw_y, int16_t raw_z,
                             float& ax, float& ay, float& az) {
    ax = (float)raw_x / config_.lsb_per_g;
    ay = (float)raw_y / config_.lsb_per_g;
    az = (float)raw_z / config_.lsb_per_g;
}