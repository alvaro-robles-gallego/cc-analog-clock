# NVS and Preferences Implementation Guide

**Target Audience**: For adapting this analog clock project back to the ESP32-S3 template
**Last Updated**: 2025-10-03

---

## Overview

This document describes the **NVS (Non-Volatile Storage) and ESP32 Preferences** implementation used in the analog clock project. Since the original template did NOT include NVS persistence, this guide provides everything needed to port the functionality back.

### What is NVS?

NVS is ESP32's flash-based key-value storage system that persists data across power cycles. It's similar to EEPROM but more flexible and robust.

### What are Preferences?

`Preferences` is an Arduino library wrapper around NVS that simplifies usage with a clean API.

---

## Current Implementation in Analog Clock

### Files Created

**Header**: `include/utils/settings_manager.h`
**Implementation**: `src/utils/settings_manager.cpp`

### Features Implemented

- ✅ Timezone offset persistence (int16_t, minutes from UTC)
- ✅ Automatic NVS initialization on boot
- ✅ Namespace-based storage organization
- ✅ Simple get/set API for settings

### NVS Schema

```cpp
Namespace: "settings"
  Key: "tz_offset" (int16_t) - Timezone offset in minutes from UTC
                               Range: -720 to +720 (-12h to +12h)
                               Examples: -480 = PST, 0 = UTC, +330 = IST
```

**Future expansion** (WiFi credentials):
```cpp
Namespace: "wifi"
  Key: "ssid"     (String) - Network SSID (max 32 bytes)
  Key: "password" (String) - Network password (max 64 bytes, encrypted recommended)
  Key: "auto_con" (bool)   - Auto-connect on boot
```

---

## Implementation Details

### 1. Include Files

```cpp
#include <Preferences.h>  // ESP32 Arduino library (built-in)
```

### 2. Settings Manager Module

**`include/utils/settings_manager.h`**:

```cpp
#pragma once
#include <Arduino.h>

namespace settings_manager {
    // Initialize NVS (call once in main.cpp setup())
    void begin();

    // Timezone settings
    int16_t getTimezoneOffset();  // Returns offset in minutes from UTC
    void setTimezoneOffset(int16_t offset_minutes);

    // Future: WiFi credentials
    // String getWiFiSSID();
    // String getWiFiPassword();
    // void setWiFiCredentials(const String& ssid, const String& password);
}
```

**`src/utils/settings_manager.cpp`**:

```cpp
#include "settings_manager.h"
#include <Preferences.h>

namespace settings_manager {

static Preferences prefs;

void begin() {
    // Preferences library automatically initializes NVS on first use
    Serial.println("[Settings] NVS preferences ready");
}

int16_t getTimezoneOffset() {
    prefs.begin("settings", true);  // true = read-only mode
    int16_t offset = prefs.getShort("tz_offset", 0);  // Default: UTC (0)
    prefs.end();
    return offset;
}

void setTimezoneOffset(int16_t offset_minutes) {
    prefs.begin("settings", false);  // false = read-write mode
    prefs.putShort("tz_offset", offset_minutes);
    prefs.end();
    Serial.printf("[Settings] Timezone offset saved: %d minutes\n", offset_minutes);
}

} // namespace settings_manager
```

### 3. Initialization in main.cpp

```cpp
#include "settings_manager.h"

void setup() {
    Serial.begin(115200);

    // ... other hardware initialization ...

    // Initialize settings manager (NVS)
    settings_manager::begin();

    // Load saved timezone offset
    int16_t tz_offset = settings_manager::getTimezoneOffset();
    Serial.printf("[Main] Loaded timezone offset: %d minutes\n", tz_offset);

    // ... continue with LVGL, display, etc ...
}
```

### 4. Usage Example: Timezone Dropdown in Settings

**In settings screen** (`src/ui/settings_screen.cpp`):

```cpp
// When timezone dropdown changes
static void onTimezoneChanged(lv_event_t* e) {
    lv_obj_t* dropdown = lv_event_get_target(e);
    uint16_t selected = lv_dropdown_get_selected(dropdown);

    // Map dropdown index to offset (example for 26 timezones)
    int16_t offset = (selected - 12) * 60;  // Simplified: UTC-12 to UTC+12

    // Save to NVS
    settings_manager::setTimezoneOffset(offset);

    Serial.printf("[Settings] Timezone changed to UTC%+d:00\n", offset / 60);
}

// On settings screen open - restore saved value
void open() {
    int16_t saved_offset = settings_manager::getTimezoneOffset();
    uint16_t dropdown_index = (saved_offset / 60) + 12;  // Convert back to index
    lv_dropdown_set_selected(tz_dropdown, dropdown_index);
}
```

---

## WiFi Credential Storage (FUTURE - M3.3)

### Security Considerations

**⚠️ Important**: Do NOT store WiFi passwords in plain text, especially for public GitHub repositories.

### Recommended Approach

**Option A: ESP32 Preferences with XOR Obfuscation**

```cpp
#include <Preferences.h>

// Simple XOR obfuscation with device-specific key
String obfuscate(const String& data) {
    uint64_t chip_id = ESP.getEfuseMac();
    String result = data;
    for (size_t i = 0; i < result.length(); i++) {
        result[i] ^= (chip_id >> (i % 8)) & 0xFF;
    }
    return result;
}

void saveWiFiPassword(const String& password) {
    Preferences prefs;
    prefs.begin("wifi", false);
    prefs.putString("pass", obfuscate(password));  // Store obfuscated
    prefs.end();
}

String loadWiFiPassword() {
    Preferences prefs;
    prefs.begin("wifi", true);
    String encrypted = prefs.getString("pass", "");
    prefs.end();
    return obfuscate(encrypted);  // XOR is reversible
}
```

**Benefits**:
- ✅ No plain text in NVS flash
- ✅ Device-specific encryption (can't copy flash to another device)
- ✅ No additional libraries needed
- ✅ Simple implementation (~20 lines)

**Limitations**:
- ⚠️ Not cryptographically strong (prevents casual exposure, not targeted attacks)
- ⚠️ Flash dumps can still be reverse-engineered with device MAC address

**Option B: ESP32 Flash Encryption (Hardware-Level)**

Enable flash encryption at build time (one-way operation, permanent):

```ini
# platformio.ini
build_flags =
    -DCONFIG_FLASH_ENCRYPTION_MODE_RELEASE=y
```

**Benefits**:
- ✅ Entire flash encrypted (firmware + NVS)
- ✅ Hardware-enforced security
- ✅ Best security option

**Limitations**:
- ⚠️ Permanent (cannot be disabled without erasing flash)
- ⚠️ Complicates OTA updates (must use encrypted partitions)
- ⚠️ Development/debugging more complex

### Recommended for Template Adaptation

Use **Option A (Preferences + XOR obfuscation)** for the template:
- Good security-to-complexity ratio
- Easy to understand and maintain
- Prevents GitHub password exposure
- Suitable for most maker/hobby projects

For production commercial products, consider **Option B (Flash Encryption)**.

---

## NVS Data Types Supported

The `Preferences` library supports these data types:

| Type | Method | Max Size | Notes |
|------|--------|----------|-------|
| `bool` | `putBool()` / `getBool()` | 1 byte | Boolean flags |
| `int8_t` | `putChar()` / `getChar()` | 1 byte | Signed char |
| `uint8_t` | `putUChar()` / `getUChar()` | 1 byte | Unsigned char |
| `int16_t` | `putShort()` / `getShort()` | 2 bytes | Our timezone offset |
| `uint16_t` | `putUShort()` / `getUShort()` | 2 bytes | - |
| `int32_t` | `putInt()` / `getInt()` | 4 bytes | Timestamps |
| `uint32_t` | `putUInt()` / `getUInt()` | 4 bytes | - |
| `String` | `putString()` / `getString()` | ~4KB | SSID, passwords |
| `Bytes` | `putBytes()` / `getBytes()` | ~508KB | Binary data, structs |

**Key Limits**:
- **Key name**: Max 15 characters
- **Namespace**: Max 15 characters
- **String values**: Recommended <1KB, max ~4KB
- **Binary blobs**: Max 508KB per entry
- **Total NVS**: Typically 12-20KB (depends on partition scheme)

---

## Best Practices

### 1. Always Use Namespaces

Organize related settings into namespaces:

```cpp
prefs.begin("settings", false);  // Timezone, display config, etc.
prefs.begin("wifi", false);      // Network credentials
prefs.begin("alarms", false);    // Alarm configurations
```

### 2. Use Read-Only Mode When Possible

```cpp
prefs.begin("settings", true);  // true = read-only (faster, safer)
int value = prefs.getInt("key", default_value);
prefs.end();
```

### 3. Always Call `end()`

```cpp
prefs.begin("settings", false);
prefs.putInt("key", value);
prefs.end();  // ✅ IMPORTANT: Flushes to flash and frees resources
```

### 4. Provide Default Values

```cpp
int value = prefs.getInt("key", 42);  // Returns 42 if key doesn't exist
```

### 5. Check for Errors (Optional)

```cpp
if (!prefs.begin("settings", false)) {
    Serial.println("[Error] Failed to initialize NVS namespace");
    return;
}
```

### 6. Clear NVS for Factory Reset

```cpp
void factoryReset() {
    Preferences prefs;
    prefs.begin("settings", false);
    prefs.clear();  // Clears all keys in this namespace
    prefs.end();

    prefs.begin("wifi", false);
    prefs.clear();
    prefs.end();

    Serial.println("[Settings] Factory reset complete");
}
```

---

## Debugging NVS

### View NVS Contents via Serial Commands

Add diagnostic commands to `src/core/diagnostics.cpp`:

```cpp
void cmd_nvs_dump() {
    Serial.println("[NVS Dump]");

    Preferences prefs;

    // Dump settings namespace
    prefs.begin("settings", true);
    Serial.printf("  settings/tz_offset: %d\n", prefs.getShort("tz_offset", 0));
    prefs.end();

    // Dump wifi namespace
    prefs.begin("wifi", true);
    Serial.printf("  wifi/ssid: %s\n", prefs.getString("ssid", "").c_str());
    Serial.printf("  wifi/password: *** (hidden)\n");
    prefs.end();
}
```

### Erase NVS Partition

If NVS becomes corrupted:

```bash
# Via platformio
pio run -t erase

# Or use esptool.py
esptool.py --port /dev/ttyUSB0 erase_region 0x9000 0x5000
```

**⚠️ Warning**: This erases ALL settings, WiFi credentials, and calibration data.

---

## Common Issues & Solutions

### Issue: Settings not persisting after reboot

**Cause**: Forgot to call `prefs.end()` after writing
**Solution**: Always call `end()` to flush to flash

### Issue: `Preferences.h` not found

**Cause**: Using non-ESP32 platform or old Arduino core
**Solution**: Update to latest `espressif32` platform in `platformio.ini`

```ini
platform = espressif32 @ ^6.0.0
```

### Issue: NVS full / write failures

**Cause**: NVS partition too small or fragmented
**Solution**: Increase NVS size in partition table

```csv
# partitions/partitions.csv
nvs,      data, nvs,     0x9000,  0x6000,   # Increase from 0x5000 to 0x6000
```

### Issue: Settings reset randomly

**Cause**: Power loss during write (flash corruption)
**Solution**: Implement transactional writes or add backup namespace

---

## Adapting Back to Template

### Step 1: Copy Files

```
Template Project:
  include/utils/settings_manager.h
  src/utils/settings_manager.cpp
```

### Step 2: Update main.cpp

```cpp
#include "settings_manager.h"

void setup() {
    // ... existing initialization ...

    settings_manager::begin();  // Add this line

    // ... continue ...
}
```

### Step 3: Update platformio.ini (if needed)

Ensure ESP32 Arduino core is up-to-date:

```ini
platform = espressif32 @ ^6.0.0
framework = arduino
```

### Step 4: Document NVS Schema

Add to template's `CLAUDE.md`:

```markdown
## NVS Storage Schema

Namespace: "settings"
  - "tz_offset" (int16_t) - Timezone offset in minutes

Namespace: "wifi" (future)
  - "ssid" (String) - Network SSID
  - "password" (String) - Encrypted password
```

### Step 5: Create Serial Diagnostic Commands

Add to `diagnostics.cpp`:

```cpp
else if (cmd.startsWith("nvs dump")) {
    // Dump NVS contents (from debugging section above)
}
else if (cmd.startsWith("nvs erase")) {
    // Factory reset (from best practices section)
}
```

---

## Memory Considerations

### Flash Wear Leveling

NVS automatically distributes writes across flash sectors to prevent wear. Typical ESP32 flash:
- **Endurance**: ~100,000 write cycles per sector
- **NVS sector rotation**: Automatic
- **Safe usage**: Writing settings occasionally (< 1000 times/day) is perfectly safe

### Heap Usage

`Preferences` library uses minimal heap:
- **Namespace handle**: ~100 bytes
- **String values**: Temporary allocation during read/write
- **Best practice**: Open/close namespaces as needed (don't keep open)

---

## Advanced Topics (Future)

### Multi-Value Structures

Store complex settings as binary blobs:

```cpp
struct AlarmConfig {
    uint8_t hour;
    uint8_t minute;
    uint8_t repeat_days;  // Bitmask
    bool enabled;
    char label[16];
};

// Write
AlarmConfig alarm = {7, 30, 0b01111110, true, "Wake up"};
prefs.putBytes("alarm_0", &alarm, sizeof(AlarmConfig));

// Read
AlarmConfig alarm;
prefs.getBytes("alarm_0", &alarm, sizeof(AlarmConfig));
```

### Versioning and Migration

Track schema version for future upgrades:

```cpp
void migrateSettings() {
    prefs.begin("settings", false);
    uint8_t version = prefs.getUChar("schema_ver", 0);

    if (version == 0) {
        // Migrate from v0 to v1
        // ... conversion code ...
        prefs.putUChar("schema_ver", 1);
    }

    prefs.end();
}
```

### Backup and Restore

```cpp
// Backup to SD card
void backupSettings() {
    File file = SD.open("/backup_settings.bin", FILE_WRITE);
    // Serialize NVS data to file
    // ...
}

// Restore from SD card
void restoreSettings() {
    File file = SD.open("/backup_settings.bin", FILE_READ);
    // Deserialize file to NVS
    // ...
}
```

---

## Summary

### What This Gives You

✅ **Persistent settings** across power cycles
✅ **Simple API** for storing/loading values
✅ **Namespace organization** for clean data management
✅ **Built-in wear leveling** for flash longevity
✅ **Template-ready** for easy adaptation

### When to Use NVS

- User preferences (timezone, brightness, date format)
- WiFi credentials
- Calibration data
- Feature toggles
- Alarm configurations
- Any data that must survive reboot

### When NOT to Use NVS

- Logging data (use SD card or SPIFFS)
- High-frequency writes (use RTC RAM or SRAM)
- Large data (>100KB) - use filesystem instead
- Temporary state (use SRAM variables)

---

**Next Steps**:
- Review implementation in `src/utils/settings_manager.cpp`
- Test timezone persistence on device
- Plan WiFi credential encryption (M3.3)
- Adapt to template when ready

**Questions?** Refer to:
- [ESP32 Preferences Library](https://github.com/espressif/arduino-esp32/tree/master/libraries/Preferences)
- [NVS Documentation](https://docs.espressif.com/projects/esp-idf/en/latest/esp32/api-reference/storage/nvs_flash.html)
