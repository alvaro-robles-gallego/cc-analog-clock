#ifndef I2C_MANAGER_H
#define I2C_MANAGER_H

#include <Wire.h>
#include <cstdint>

namespace i2c_manager {

// Device handle for type safety and future extensibility
struct DeviceHandle {
    uint8_t addr;
    const char* name;  // For debugging
};

// Configuration
struct Config {
    int sda_pin = 15;
    int scl_pin = 7;
    uint32_t frequency = 400000;
};

// Initialize I2C bus (call once during setup)
bool init(const Config& config = Config{});

// Core I2C operations with retry logic and error handling
bool read(DeviceHandle dev, uint8_t reg, uint8_t* data, size_t len, int retries = 3);
bool write(DeviceHandle dev, uint8_t reg, const uint8_t* data, size_t len, int retries = 3);

// Single-byte convenience functions
bool readByte(DeviceHandle dev, uint8_t reg, uint8_t& value, int retries = 3);
bool writeByte(DeviceHandle dev, uint8_t reg, uint8_t value, int retries = 3);

// Device availability check
bool ping(DeviceHandle dev);

// Get I2C bus statistics
struct Stats {
    uint32_t total_ops = 0;
    uint32_t failed_ops = 0;
    uint32_t retry_count = 0;
};
const Stats& getStats();

// Common device handles
extern DeviceHandle IMU_DEVICE_LOW;   // 0x6A
extern DeviceHandle IMU_DEVICE_HIGH;  // 0x6B
extern DeviceHandle RTC_DEVICE;       // 0x51
extern DeviceHandle TOUCH_DEVICE;     // 0x15
extern DeviceHandle EXIO_DEVICE;      // 0x20

// TCA9554 IO Expander functionality (modernized from exio.cpp)
namespace exio {
    // Pin definitions (corrected to match original exio.h)
    enum Pin : uint8_t {
        LCD_RST = 0,
        TP_RST  = 1,
        LCD_CS  = 2,
        EXIO3   = 3,
        EXIO4   = 4,  // SD D3 enable / board-specific control line
        EXIO5   = 5,
        EXIO6   = 6,
        BUZZER  = 7   // CRITICAL: Buzzer is pin 7, not 0!
    };

    // State management
    struct State {
        uint8_t out = 0xFF;  // Output register state
    };

    // Initialize TCA9554 (all pins as outputs)
    bool begin(State& state);

    // Pin control
    bool set(Pin pin, bool high, State& state);
    bool writeOutput(const State& state);

    // Pin reading
    bool readInput(uint8_t& value);
    bool readOutput(uint8_t& value);

    // Raw register access
    bool rawWrite(uint8_t reg, uint8_t value);
    bool rawRead(uint8_t reg, uint8_t& value);

    // Register definitions
    static constexpr uint8_t REG_INPUT = 0x00;
    static constexpr uint8_t REG_OUTPUT = 0x01;
    static constexpr uint8_t REG_POLARITY = 0x02;
    static constexpr uint8_t REG_CONFIG = 0x03;
}

} // namespace i2c_manager

#endif // I2C_MANAGER_H