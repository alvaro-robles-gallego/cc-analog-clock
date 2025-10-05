# Boot Button Module - Technical Documentation

## Overview

The Boot Button module provides professional-grade input handling for the ESP32-S3's GPIO0 hardware boot button. After the ESP32-S3 completes its boot sequence, GPIO0 becomes available as a general-purpose input, making it perfect for user interaction.

This module transforms the boot button into a multi-function input device with debouncing, event detection, and callback support.

---

## Hardware Details

### **GPIO0 - Boot/Download Mode Pin**

**Hardware Function:**
- **Strapping Pin**: Used during ESP32-S3 boot/reset
  - LOW during reset = Download/Flash mode
  - HIGH during reset = Normal run mode
- **After Boot**: Available as general-purpose GPIO

**Physical Characteristics:**
- **Pull-up Resistor**: 10kΩ to 3.3V (on-board)
- **Button Action**: Active LOW (pulls GPIO0 to GND when pressed)
- **Location**: Physical button labeled "BOOT" on Waveshare ESP32-S3-Touch-LCD-2.1

**Important Notes:**
- ⚠️ GPIO0 is **NOT** connected to an LED on this board (common misconception)
- ✅ Fully available for user input after boot sequence completes
- ✅ Does not interfere with normal operation when configured as INPUT

---

## Features

### **Event Detection**
- ✅ **Short Press**: Quick press and release (< 2 seconds)
- ✅ **Long Press**: Hold button for ≥ 2 seconds
- ✅ **Double Press**: Two quick presses within 500ms
- ✅ **Press Start/End**: Immediate feedback on press/release

### **Reliability Features**
- ✅ **Hardware Debouncing**: 50ms configurable debounce time
- ✅ **State Machine**: Robust event detection logic
- ✅ **Statistics Tracking**: Monitor button usage and health
- ✅ **Event Callback System**: Clean separation of concerns

---

## API Reference

### Initialization

```cpp
#include "hardware/input/boot_button.h"

// Basic initialization with defaults
boot_button::init();

// Custom configuration
boot_button::Config config;
config.pin = 0;                          // GPIO0 (default)
config.active_low = true;                // Button pulls to GND (default)
config.debounce_ms = 50;                 // 50ms debounce (default)
config.long_press_ms = 2000;             // 2 second long press threshold
config.double_press_window_ms = 500;     // 500ms double press window

boot_button::init(config);
```

### Event Handling

```cpp
// Register event callback
void onButtonEvent(boot_button::Event event) {
    switch (event) {
        case boot_button::Event::SHORT_PRESS:
            Serial.println("Short press detected");
            // Handle short press
            break;

        case boot_button::Event::LONG_PRESS:
            Serial.println("Long press detected");
            // Handle long press (e.g., open settings)
            break;

        case boot_button::Event::DOUBLE_PRESS:
            Serial.println("Double press detected");
            // Handle double press (e.g., screenshot)
            break;

        case boot_button::Event::PRESS_START:
            // Immediate feedback when pressed
            break;

        case boot_button::Event::PRESS_END:
            // Button released
            break;

        default:
            break;
    }
}

// Register the callback
boot_button::setEventCallback(onButtonEvent);
```

### Main Loop Integration

```cpp
void loop() {
    // IMPORTANT: Must be called regularly (every 5-20ms recommended)
    boot_button::update();

    // Rest of your loop code
    delay(10);
}
```

### State Queries

```cpp
// Check if button is currently pressed
bool pressed = boot_button::isPressed();

// Get how long button has been held (in milliseconds)
uint32_t duration = boot_button::getPressedDuration();

// Get last detected event
boot_button::Event last = boot_button::getLastEvent();

// Clear last event (for one-shot event handling)
boot_button::clearLastEvent();
```

### Statistics

```cpp
// Get button usage statistics
boot_button::Stats stats = boot_button::getStats();

Serial.printf("Short presses: %u\n", stats.short_press_count);
Serial.printf("Long presses: %u\n", stats.long_press_count);
Serial.printf("Double presses: %u\n", stats.double_press_count);
Serial.printf("Total presses: %u\n", stats.total_presses);

// Reset statistics counters
boot_button::resetStats();
```

---

## Configuration Options

### `boot_button::Config` Structure

| Parameter | Type | Default | Description |
|-----------|------|---------|-------------|
| `pin` | `int` | `0` | GPIO pin number (GPIO0 for boot button) |
| `active_low` | `bool` | `true` | Button pulls to GND when pressed |
| `debounce_ms` | `uint32_t` | `50` | Debounce time in milliseconds |
| `long_press_ms` | `uint32_t` | `2000` | Long press threshold (ms) |
| `double_press_window_ms` | `uint32_t` | `500` | Time window for double press detection |

### Tuning Guidelines

**Debounce Time (`debounce_ms`)**
- **Lower (20-30ms)**: More responsive, may trigger false positives
- **Default (50ms)**: Good balance for most applications
- **Higher (100ms+)**: Very stable, may feel slightly laggy

**Long Press Threshold (`long_press_ms`)**
- **Short (1000ms)**: Quick access, easier to accidentally trigger
- **Default (2000ms)**: Good balance, deliberate action required
- **Long (3000ms+)**: Very deliberate, may feel slow

**Double Press Window (`double_press_window_ms`)**
- **Narrow (300ms)**: Requires fast clicking, more precise
- **Default (500ms)**: Comfortable for most users
- **Wide (800ms)**: Easier but may capture unintended double clicks

---

## Integration Examples

### Example 1: Settings Menu Access

```cpp
#include "hardware/input/boot_button.h"
#include "settings_screen.h"

void onBootButtonEvent(boot_button::Event event) {
    if (event == boot_button::Event::LONG_PRESS) {
        Serial.println("Opening settings...");
        settings_screen::open();
    }
}

void setup() {
    // Initialize boot button
    boot_button::init();
    boot_button::setEventCallback(onBootButtonEvent);
}

void loop() {
    boot_button::update();
    // Your main loop code
}
```

### Example 2: Screen Sleep/Wake

```cpp
static bool screen_sleeping = false;

void onBootButtonEvent(boot_button::Event event) {
    if (event == boot_button::Event::SHORT_PRESS) {
        screen_sleeping = !screen_sleeping;

        if (screen_sleeping) {
            Serial.println("Entering sleep mode");
            backlight::set(0);  // Turn off backlight
            // Could also use esp_light_sleep_start()
        } else {
            Serial.println("Waking up");
            backlight::set(200);  // Restore backlight
        }
    }
}
```

### Example 3: Multi-Function Button

```cpp
void onBootButtonEvent(boot_button::Event event) {
    switch (event) {
        case boot_button::Event::SHORT_PRESS:
            // Toggle backlight brightness
            toggleBacklight();
            break;

        case boot_button::Event::LONG_PRESS:
            // Open settings
            settings_screen::open();
            break;

        case boot_button::Event::DOUBLE_PRESS:
            // Take screenshot
            takeScreenshot();
            break;

        default:
            break;
    }
}
```

### Example 4: Visual Feedback

```cpp
#include "lvgl.h"

static lv_obj_t* press_indicator = nullptr;

void onBootButtonEvent(boot_button::Event event) {
    if (event == boot_button::Event::PRESS_START) {
        // Show visual feedback immediately when pressed
        if (press_indicator) {
            lv_obj_set_style_bg_opa(press_indicator, LV_OPA_COVER, 0);
        }
    } else if (event == boot_button::Event::PRESS_END) {
        // Hide visual feedback when released
        if (press_indicator) {
            lv_obj_set_style_bg_opa(press_indicator, LV_OPA_TRANSP, 0);
        }
    }
}
```

---

## Advanced Usage

### Custom Event Detection

You can use the low-level state query functions to implement custom gestures:

```cpp
void loop() {
    boot_button::update();

    // Custom: Detect very long press (5 seconds)
    static bool very_long_triggered = false;

    if (boot_button::isPressed()) {
        uint32_t duration = boot_button::getPressedDuration();

        if (duration >= 5000 && !very_long_triggered) {
            Serial.println("Factory reset triggered!");
            very_long_triggered = true;
            factoryReset();
        }
    } else {
        very_long_triggered = false;  // Reset on button release
    }
}
```

### Conditional Event Handling

```cpp
void onBootButtonEvent(boot_button::Event event) {
    // Only handle button in certain contexts
    if (current_screen == SCREEN_CLOCK) {
        if (event == boot_button::Event::LONG_PRESS) {
            settings_screen::open();
        }
    } else if (current_screen == SCREEN_SETTINGS) {
        if (event == boot_button::Event::SHORT_PRESS) {
            // Navigate within settings
            settingsNextOption();
        }
    }
}
```

---

## Troubleshooting

### Button Not Responding

**Symptoms**: No events detected when pressing boot button

**Possible Causes:**
1. `boot_button::update()` not being called regularly
2. GPIO0 configured as OUTPUT elsewhere
3. Hardware issue with button

**Solutions:**
```cpp
// 1. Ensure update() is called in main loop
void loop() {
    boot_button::update();  // Must be called!
    delay(10);
}

// 2. Check system_config.h - GPIO0 should NOT be LED
namespace pins {
    constexpr int BOOT_BUTTON = 0;  // ✅ Correct
    constexpr int LED = -1;         // ✅ Correct (no LED on this board)
    // NOT: constexpr int LED = 0;  // ❌ Wrong!
}

// 3. Test button manually
void setup() {
    pinMode(0, INPUT_PULLUP);
    Serial.begin(115200);
}

void loop() {
    bool state = digitalRead(0);
    Serial.printf("GPIO0 state: %d (should be 1 when not pressed)\n", state);
    delay(100);
}
```

### Events Triggering Multiple Times

**Symptoms**: Single press generates multiple events

**Cause**: `update()` being called too infrequently or debounce time too low

**Solution:**
```cpp
// Ensure consistent update rate
void loop() {
    boot_button::update();  // Call every 5-20ms
    delay(10);  // Don't use long delays!
}

// Or increase debounce time
boot_button::Config config;
config.debounce_ms = 100;  // Increase from 50ms
boot_button::init(config);
```

### Long Press Not Detecting

**Symptoms**: Long press never fires, only short press

**Possible Causes:**
1. Long press threshold too high
2. Not holding button long enough
3. Event consumed by short press handler

**Solutions:**
```cpp
// Reduce threshold
config.long_press_ms = 1000;  // 1 second instead of 2

// Check event flow in serial output
void onBootButtonEvent(boot_button::Event event) {
    Serial.printf("Event: %d\n", (int)event);  // Debug output

    // Long press events fire DURING hold, not on release
    if (event == boot_button::Event::LONG_PRESS) {
        // This triggers while button is still held
    }
}
```

### Boot Mode Interference

**Symptoms**: Device enters download mode unexpectedly

**Cause**: Button pressed during power-on/reset

**This is normal behavior**: GPIO0 is a strapping pin
- Pressing button during reset/power-on enters download mode
- This does NOT affect normal operation after boot
- No software fix needed - this is hardware design

---

## Performance Considerations

### Update Rate

**Recommended**: Call `update()` every 5-20ms
```cpp
void loop() {
    boot_button::update();  // ~10ms update rate
    delay(10);
}
```

**Impact of Update Rate:**
| Rate | Responsiveness | CPU Usage | Debounce Accuracy |
|------|---------------|-----------|-------------------|
| 5ms  | Excellent | Higher | Very Good |
| 10ms | Very Good | Moderate | Good |
| 20ms | Good | Low | Acceptable |
| 50ms+ | Poor | Very Low | May miss events |

### Memory Usage

**Static Memory:**
- Configuration: ~24 bytes
- State tracking: ~32 bytes
- **Total**: ~56 bytes

**No Dynamic Allocation**: All memory allocated at compile time

### CPU Usage

Negligible - typical update() execution: **10-50 microseconds**

---

## Thread Safety

**Current Implementation**: Not thread-safe

If using FreeRTOS tasks:
```cpp
// Option 1: Call update() from single task only
void uiTask(void* param) {
    while(1) {
        boot_button::update();
        vTaskDelay(pdMS_TO_TICKS(10));
    }
}

// Option 2: Add mutex protection (if calling from multiple tasks)
static SemaphoreHandle_t button_mutex = xSemaphoreCreateMutex();

void safeUpdate() {
    if (xSemaphoreTake(button_mutex, pdMS_TO_TICKS(10))) {
        boot_button::update();
        xSemaphoreGive(button_mutex);
    }
}
```

---

## File Structure

```
project/
├── include/
│   └── hardware/
│       └── input/
│           └── boot_button.h       # Public API header
└── src/
    └── hardware/
        └── input/
            └── boot_button.cpp     # Implementation
```

---

## Dependencies

**Required:**
- Arduino.h (for pinMode, digitalRead, millis)
- `<functional>` (for std::function callbacks)

**No External Libraries Required**

---

## Version History

**v1.0.0** (Current)
- Initial implementation
- Short/long/double press detection
- Event callback system
- Statistics tracking
- Comprehensive debouncing

---

## Quick Start Guide

### **5-Minute Setup**

**1. Copy Files**
```bash
mkdir -p include/hardware/input src/hardware/input
cp boot_button.h include/hardware/input/
cp boot_button.cpp src/hardware/input/
```

**2. Fix GPIO0 Configuration (Edit `include/core/system_config.h`):**
```cpp
// BEFORE (WRONG):
constexpr int LED = 0;  // ❌ GPIO0 is NOT an LED!

// AFTER (CORRECT):
constexpr int BOOT_BUTTON = 0;  // ✅ GPIO0 is boot button
constexpr int LED = -1;         // ✅ No LED on this board
```

**3. Initialize (Edit `src/core/device_manager.cpp`):**
```cpp
#include "hardware/input/boot_button.h"

bool initBootButton() {
    boot_button::Config config;
    config.pin = 0;
    config.long_press_ms = 2000;
    return boot_button::init(config);
}

// In initializeAll():
g_device_state.boot_button_ok = initBootButton();
```

**4. Add Event Handler (Edit `src/ui/navigation.cpp`):**
```cpp
#include "hardware/input/boot_button.h"

void onBootButtonEvent(boot_button::Event event) {
    switch (event) {
        case boot_button::Event::LONG_PRESS:
            settings_screen::open();
            break;
        case boot_button::Event::SHORT_PRESS:
            toggleBacklight();
            break;
        default:
            break;
    }
}

// In init() or connectEventHandlers():
boot_button::setEventCallback(onBootButtonEvent);
```

**5. Update Main Loop (Edit `src/core/main.cpp`):**
```cpp
#include "hardware/input/boot_button.h"

void loop() {
    boot_button::update();  // Call every 10-20ms
    // ... rest of loop
    delay(10);
}
```

---

## Template Integration Guide

### **Files Created (2 new files)**
```
include/hardware/input/boot_button.h       # API header
src/hardware/input/boot_button.cpp         # Implementation
```

### **Files Modified (5 existing files)**
```
include/core/system_config.h               # Add BOOT_BUTTON pin, fix LED
include/core/device_manager.h              # Add boot_button_ok state
src/core/device_manager.cpp                # Add initialization + logging
src/ui/navigation.cpp                      # Add event handler
src/core/main.cpp                          # Add update() in loop
```

### **Integration Steps**

**Step 1: Update System Configuration**
Edit `include/core/system_config.h`:
```cpp
namespace pins {
    // Boot button (GPIO0 - hardware boot/download mode button)
    constexpr int BOOT_BUTTON = 0;

    // Status LED (this board has no user-controllable LED)
    constexpr int LED = -1;  // Disabled
}
```

**Step 2: Update Device Manager**

Add to `include/core/device_manager.h`:
```cpp
struct DeviceState {
    // ... existing fields ...
    bool boot_button_ok = false;
};

// Add function declaration
bool initBootButton();
```

Add to `src/core/device_manager.cpp`:
```cpp
#include "hardware/input/boot_button.h"

bool initBootButton() {
    boot_button::Config btn_config;
    btn_config.pin = system_config::pins::BOOT_BUTTON;
    btn_config.active_low = true;
    btn_config.debounce_ms = 50;
    btn_config.long_press_ms = 2000;
    btn_config.double_press_window_ms = 500;

    bool success = boot_button::init(btn_config);
    if (success) {
        Serial.println("[BOOT_BTN] Initialized successfully");
    }
    return success;
}

// In initializeAll():
g_device_state.boot_button_ok = initBootButton();

// Update status logging:
void logDeviceStatus() {
    // ... existing status lines ...
    Serial.printf("BootBtn:   %s (GPIO0)\n",
                  g_device_state.boot_button_ok ? "OK" : "FAIL");
}

// Fix LED initialization (handle LED pin = -1):
g_device_state.led_ok = (g_config.led_pin >= 0) ? initLED(g_config.led_pin) : true;
if (g_config.led_pin >= 0) {
    digitalWrite(g_config.led_pin, LOW);
}
```

**Step 3: Add Event Handling**

Edit `src/ui/navigation.cpp`:
```cpp
#include "hardware/input/boot_button.h"
#include "settings_screen.h"

static void onBootButtonEvent(boot_button::Event event) {
    switch (event) {
        case boot_button::Event::SHORT_PRESS:
            Serial.println("[BOOT_BTN] Short press");
            // TODO: Implement screen sleep/wake
            break;

        case boot_button::Event::LONG_PRESS:
            Serial.println("[BOOT_BTN] Long press - Opening settings");
            settings_screen::open();
            break;

        case boot_button::Event::DOUBLE_PRESS:
            Serial.println("[BOOT_BTN] Double press");
            // TODO: Screenshot or special function
            break;

        default:
            break;
    }
}

// In connectEventHandlers():
boot_button::setEventCallback(onBootButtonEvent);
```

**Step 4: Update Main Loop**

Edit `src/core/main.cpp`:
```cpp
#include "hardware/input/boot_button.h"

void loop() {
    boot_button::update();
    // ... rest of loop
    delay(10);
}
```

### **Verification**

**Build and test:**
```bash
pio run -t upload && pio device monitor
```

**Expected output:**
```
[BOOT_BTN] Initialized on GPIO0 (active LOW)
BootBtn:   OK (GPIO0)
```

**Test actions:**
- Short press → Event logged
- Hold 2 seconds → Long press, settings open
- Double tap → Double press event

---

## Implementation Summary

### **Critical Bug Fix - GPIO0 Misconception**

**Problem:** Template incorrectly configured GPIO0 as LED output, blocking boot button functionality. The Waveshare ESP32-S3-Touch-LCD-2.1 board has **NO user-controllable LED**.

**Solution:**
```cpp
// BEFORE (WRONG):
namespace pins {
    constexpr int LED = 0;  // ❌ Incorrect
}

// AFTER (CORRECT):
namespace pins {
    constexpr int BOOT_BUTTON = 0;  // ✅ Correct
    constexpr int LED = -1;         // ✅ No LED on hardware
}
```

### **Module Features**

**Event Detection:**
- ✅ Short press (< 2 seconds)
- ✅ Long press (≥ 2 seconds)
- ✅ Double press (500ms window)
- ✅ Press start/end immediate feedback

**Reliability:**
- ✅ Hardware debouncing (50ms configurable)
- ✅ State machine event detection
- ✅ Statistics tracking
- ✅ Event callback system
- ✅ Zero heap allocation (~56 bytes static)

### **Common Use Cases**

**Settings Access:**
```cpp
case boot_button::Event::LONG_PRESS:
    settings_screen::open();
    break;
```

**Screen Sleep/Wake:**
```cpp
static bool sleeping = false;
case boot_button::Event::SHORT_PRESS:
    sleeping = !sleeping;
    backlight::set(sleeping ? 0 : 200);
    break;
```

**Context-Aware Navigation:**
```cpp
case boot_button::Event::LONG_PRESS:
    if (current_screen == SCREEN_CLOCK) {
        settings_screen::open();
    } else if (current_screen == SCREEN_SETTINGS) {
        clock_screen::open();
    }
    break;
```

### **Performance Metrics**

- **Flash**: ~2KB code
- **SRAM**: 56 bytes static
- **Heap**: 0 bytes (no allocation)
- **CPU**: 10-50µs per update()
- **Update rate**: 10-20ms recommended

---

## License

Part of ESP32-S3 Touch LCD Template
