#include "i2c_manager.h"
#include <Arduino.h>

namespace i2c_manager {

// Global state
static TwoWire* g_bus = nullptr;
static Stats g_stats;

// Device handle definitions
DeviceHandle IMU_DEVICE_LOW = {0x6A, "IMU_LOW"};
DeviceHandle IMU_DEVICE_HIGH = {0x6B, "IMU_HIGH"};
DeviceHandle RTC_DEVICE = {0x51, "RTC"};
DeviceHandle TOUCH_DEVICE = {0x15, "TOUCH"};
DeviceHandle EXIO_DEVICE = {0x20, "EXIO"};

bool init(const Config& config) {
    g_bus = &Wire;
    g_bus->begin(config.sda_pin, config.scl_pin, config.frequency);

    // Reset statistics
    g_stats = Stats{};

    Serial.printf("[I2C] Initialized: SDA=%d, SCL=%d, freq=%luHz\n",
                  config.sda_pin, config.scl_pin, config.frequency);

    // Test I2C bus with a simple ping to EXIO device
    if (!ping(EXIO_DEVICE)) {
        Serial.println("[I2C] WARNING: EXIO device not responding after init");
    }

    return true;
}

bool read(DeviceHandle dev, uint8_t reg, uint8_t* data, size_t len, int retries) {
    if (!g_bus) return false;

    g_stats.total_ops++;

    for (int attempt = 0; attempt <= retries; attempt++) {
        if (attempt > 0) {
            g_stats.retry_count++;
            delay(1); // Brief delay between retries
        }

        // Start transaction with register selection
        g_bus->beginTransmission(dev.addr);
        g_bus->write(reg);
        uint8_t result = g_bus->endTransmission(false); // Keep bus alive

        if (result != 0) {
            if (attempt == retries) {
                Serial.printf("[I2C] %s reg=0x%02X read failed: tx_error=%d\n",
                             dev.name, reg, result);
            }
            continue;
        }

        // Request data
        size_t received = g_bus->requestFrom((int)dev.addr, (int)len);
        if (received != len) {
            if (attempt == retries) {
                Serial.printf("[I2C] %s reg=0x%02X read failed: expected=%zu got=%zu\n",
                             dev.name, reg, len, received);
            }
            continue;
        }

        // Read the data
        for (size_t i = 0; i < len; i++) {
            data[i] = g_bus->read();
        }

        return true; // Success
    }

    g_stats.failed_ops++;
    return false;
}

bool write(DeviceHandle dev, uint8_t reg, const uint8_t* data, size_t len, int retries) {
    if (!g_bus) return false;

    g_stats.total_ops++;

    for (int attempt = 0; attempt <= retries; attempt++) {
        if (attempt > 0) {
            g_stats.retry_count++;
            delay(1); // Brief delay between retries
        }

        g_bus->beginTransmission(dev.addr);
        g_bus->write(reg);
        g_bus->write(data, len);
        uint8_t result = g_bus->endTransmission();

        if (result == 0) {
            return true; // Success
        }

        if (attempt == retries) {
            Serial.printf("[I2C] %s reg=0x%02X write failed: error=%d\n",
                         dev.name, reg, result);
        }
    }

    g_stats.failed_ops++;
    return false;
}

bool readByte(DeviceHandle dev, uint8_t reg, uint8_t& value, int retries) {
    return read(dev, reg, &value, 1, retries);
}

bool writeByte(DeviceHandle dev, uint8_t reg, uint8_t value, int retries) {
    return write(dev, reg, &value, 1, retries);
}

bool ping(DeviceHandle dev) {
    if (!g_bus) return false;

    g_bus->beginTransmission(dev.addr);
    uint8_t result = g_bus->endTransmission();
    return result == 0;
}

const Stats& getStats() {
    return g_stats;
}

// TCA9554 IO Expander implementation
namespace exio {

bool begin(State& state) {
    Serial.println("[EXIO] Starting initialization...");

    // Set all pins as outputs
    if (!writeByte(EXIO_DEVICE, REG_CONFIG, 0x00)) {
        Serial.println("[EXIO] Failed to configure as outputs");
        return false;
    }

    // Read current output state
    uint8_t current = 0xFF;
    if (readByte(EXIO_DEVICE, REG_OUTPUT, current)) {
        state.out = current;
        Serial.printf("[EXIO] Read current state: 0x%02X\n", current);
    } else {
        Serial.println("[EXIO] Failed to read output state, setting default");
        state.out = 0xFF; // Default safe state
    }

    Serial.printf("[EXIO] Initialized successfully, state: 0x%02X\n", state.out);
    return true;
}

bool set(Pin pin, bool high, State& state) {
    if (pin > 7) return false;

    // Update state
    if (high) {
        state.out |= (1u << pin);
    } else {
        state.out &= ~(1u << pin);
    }

    // Write to device
    bool success = writeOutput(state);

    // Special warning for LCD_CS
    if (success && pin == LCD_CS && !high) {
        Serial.println("[LCD_CS] WARNING: Attempt to drive LCD_CS LOW after init");
    }

    return success;
}

bool writeOutput(const State& state) {
    return writeByte(EXIO_DEVICE, REG_OUTPUT, state.out);
}

bool readInput(uint8_t& value) {
    return readByte(EXIO_DEVICE, REG_INPUT, value);
}

bool readOutput(uint8_t& value) {
    return readByte(EXIO_DEVICE, REG_OUTPUT, value);
}

bool rawWrite(uint8_t reg, uint8_t value) {
    return writeByte(EXIO_DEVICE, reg, value);
}

bool rawRead(uint8_t reg, uint8_t& value) {
    return readByte(EXIO_DEVICE, reg, value);
}

} // namespace exio

} // namespace i2c_manager