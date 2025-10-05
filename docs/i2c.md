# I2C Bus Management Guide

## Overview

The project uses a shared I2C bus (SDA=15, SCL=7) @ 400kHz that hosts multiple devices. Proper error handling and bus management are critical for stability.

## Device Map

| Device | Address | Purpose | Status |
|--------|---------|---------|--------|
| TCA9554 | 0x20 | IO Expander | Required for LCD_CS |
| PCF85063 | 0x51 | RTC | Optional |
| CST820 | 0x15 | Touch Controller | Required |
| QMI8658 | 0x6A/0x6B | IMU | Optional (auto-detect) |

## Current Architecture Issues

### **⚠️ Problem: Multiple I2C Implementations**

The project currently has **3 different I2C implementations**:

1. **`I2C_Driver.cpp`** - Generic wrapper (mostly empty)
```cpp
bool I2C_Read(uint8_t dev, uint8_t reg, uint8_t* data, size_t len);
bool I2C_Write(uint8_t dev, uint8_t reg, const uint8_t* data, size_t len);
```

2. **`TCA9554PWR.cpp`** - Direct Wire calls with poor error handling
```cpp
uint8_t I2C_Read_EXIO(uint8_t REG);  // Only printf on errors
uint8_t I2C_Write_EXIO(uint8_t REG, uint8_t Data);
```

3. **`exio.cpp`** - Clean modern wrapper
```cpp
namespace exio {
    static bool tx(uint8_t reg, uint8_t val);
    static bool txReg(uint8_t reg);
}
```

### **🎯 Recommended Solution: I2C Manager**

Consolidate into a single I2C management class:

```cpp
// Proposed: src/i2c_manager.cpp
class I2CManager {
public:
    enum class Device {
        EXIO = 0x20,
        TOUCH = 0x15,
        RTC = 0x51,
        IMU_H = 0x6A,
        IMU_L = 0x6B
    };

    bool begin(int sda, int scl, uint32_t freq = 400000);
    bool read(Device dev, uint8_t reg, uint8_t* data, size_t len);
    bool write(Device dev, uint8_t reg, const uint8_t* data, size_t len);
    bool isDeviceResponding(Device dev);
    void handleError(Device dev, const char* operation);

private:
    TwoWire* bus;
    uint32_t error_counts[5] = {0}; // Per-device error tracking
};
```

## Error Handling Best Practices

### **✅ Current Working Pattern**
```cpp
// Throttled I2C operations (reduces bus errors)
static uint32_t last_read = 0;
if (millis() - last_read >= 5000) {  // 5 second intervals
    if (rtc::read(time_data) && time_data.valid) {
        // Process successful read
    } else {
        lv_label_set_text(label, "RTC: error");
    }
    last_read = millis();
}
```

### **✅ Recommended Enhanced Pattern**
```cpp
class I2CDevice {
protected:
    I2CManager* i2c;
    I2CManager::Device device_id;
    uint32_t last_operation = 0;
    uint32_t min_interval = 1000;  // Device-specific throttling

public:
    bool throttledRead(uint8_t reg, uint8_t* data, size_t len) {
        if (millis() - last_operation < min_interval) return false;
        bool success = i2c->read(device_id, reg, data, len);
        last_operation = millis();
        return success;
    }
};
```

## Bus Recovery

### **Error Recovery Strategies**
```cpp
void I2CManager::recoverBus() {
    // Attempt bus reset
    bus->end();
    delay(100);
    bus->begin(sda_pin, scl_pin, frequency);
    delay(100);
}

bool I2CManager::healthCheck() {
    // Ping critical devices
    bool exio_ok = isDeviceResponding(Device::EXIO);
    bool touch_ok = isDeviceResponding(Device::TOUCH);

    if (!exio_ok || !touch_ok) {
        recoverBus();
        return false;
    }
    return true;
}
```

## Performance Considerations

### **Bus Speed Options**
```cpp
// Default: 400kHz (recommended)
Wire.begin(I2C_SDA, I2C_SCL, 400000);

// Fallback: 100kHz (if seeing frequent errors)
Wire.begin(I2C_SDA, I2C_SCL, 100000);
```

### **Operation Throttling**
Different devices have different optimal polling rates:

| Device | Recommended Interval | Reason |
|--------|---------------------|--------|
| Touch | 20ms | Responsive UI |
| RTC | 5000ms | Slow-changing data |
| IMU | 100ms | Motion sensing |
| IO Expander | As needed | Control operations |

## Debugging I2C Issues

### **Common Error Messages**
```
[Wire.cpp:499] requestFrom(): i2cWriteReadNonStop returned Error -1
```
- **Cause**: Device not responding or bus conflict
- **Solution**: Implement retry logic and device health monitoring

### **Bus Analyzer Output**
Enable I2C debugging in serial console:
```cpp
void I2CManager::debugTransaction(Device dev, const char* op, bool success) {
    Serial.printf("[I2C] %s 0x%02X %s: %s\n",
                 op, static_cast<uint8_t>(dev),
                 getDeviceName(dev),
                 success ? "OK" : "FAIL");
}
```

## Migration Path

1. **Phase 1**: Create `I2CManager` class
2. **Phase 2**: Migrate `exio.cpp` to use I2CManager
3. **Phase 3**: Refactor `TCA9554PWR.cpp` functions
4. **Phase 4**: Update all I2C device drivers
5. **Phase 5**: Remove deprecated I2C implementations

---

*This consolidation will significantly improve I2C reliability and reduce bus errors.*