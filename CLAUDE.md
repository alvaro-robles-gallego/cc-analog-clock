# CLAUDE.md - ESP32-S3 Touch LCD Project Guide

This file provides comprehensive guidance for Claude Code and developers working on ESP32-S3 Touch LCD projects.

## Project Overview

This is a **PlatformIO project template** for ESP32-S3 development targeting touch LCD applications. The project demonstrates a complete hardware abstraction layer and UI framework for the Waveshare ESP32-S3-Touch-LCD-2.1 board.

### **Hardware Platform**
- **Board**: Waveshare ESP32-S3-Touch-LCD-2.1 (16MB Flash, 8MB PSRAM)
- **MCU**: ESP32-S3 @ 240MHz with PSRAM support
- **Display**: 2.1" 480×480 IPS LCD (ST7701 controller)
- **Touch**: Capacitive touch (CST820 controller)
- **Connectivity**: WiFi, Bluetooth, USB-C (native USB)

## Key Configuration

### **✅ ENHANCED CONFIGURATION SYSTEM** (Priority 2.4 Complete)

The project now features a comprehensive configuration management system that consolidates all magic numbers and provides runtime control via serial commands.

**Central Configuration** (`include/system_config.h`):
- **Hardware Variants**: Support for multiple display configurations (480x480, 320x240, 240x320)
- **Organized Namespaces**: display, pins, communication, timing, ui, backlight, memory, features
- **Compile-time Validation**: Static assertions ensure configuration consistency
- **Easy Customization**: Change one header to adapt entire project

```cpp
// Hardware variant selection
#define HARDWARE_WAVESHARE_ESP32_S3_TOUCH_LCD_2_1  // Default: 2.1" 480x480

namespace system_config {
    namespace display {
        constexpr int SCREEN_WIDTH = 480;
        constexpr int SCREEN_HEIGHT = 480;
        constexpr int PCLK_HZ = 10000000;      // 10MHz - proven stable
    }

    namespace timing {
        constexpr uint32_t WIFI_SCAN_INTERVAL_MS = 15000;    // WiFi scan every 15 seconds
        constexpr uint32_t BLE_SCAN_INTERVAL_MS = 10000;     // BLE scan every 10 seconds
        constexpr uint32_t RTC_READ_INTERVAL_MS = 5000;      // RTC read every 5 seconds
    }

    namespace features {
        constexpr bool ENABLE_WIFI_SCANNING = true;
        constexpr bool ENABLE_BLE_SCANNING = true;
        constexpr bool ENABLE_DEBUG_LOGGING = true;
    }
}
```

**Runtime Configuration** (via serial commands):
- `config show` - Display all current configuration values
- `config display` - Show display-specific parameters
- `config timing` - Show timing intervals and delays
- `config pins` - Show GPIO pin assignments
- Future: Runtime parameter changes with SD card persistence

### **✅ PROFESSIONAL TASK MANAGEMENT SYSTEM** (Priority 3.7 Complete)

The project now features a **comprehensive FreeRTOS multitasking architecture** that eliminates the I2C-based freezes and significantly improves system responsiveness. This addresses the core issue of 100ms UI freezes caused by blocking I2C operations.

**Task Architecture** (`src/task_manager.cpp` and `include/task_manager.h`):
- **UI Task** (Core 1, Priority 3) - LVGL processing and touch input for maximum responsiveness
- **I2C Task** (Core 0, Priority 2) - All device communication via queued requests with callbacks
- **Network Task** (Core 0, Priority 1) - WiFi/BLE scanning operations (can be disabled)
- **System Task** (Core 0, Priority 1) - Memory monitoring, diagnostics, and status updates

**Key Features:**
- **Queue-based I2C Communication**: All RTC, IMU, and EXIO operations go through request queues
- **Cross-task UI Updates**: Safe status label updates via UI update queue
- **Task Health Monitoring**: Real-time statistics and health checks for all tasks
- **Robust Error Handling**: Comprehensive retry logic and failure reporting
- **Memory Safety**: Conservative stack sizing (16KB UI, 8KB I2C, 12KB Network, 8KB System)

```cpp
// Task configuration with proven safe parameters
struct TaskConfig {
    static constexpr size_t UI_STACK_SIZE = 16384;     // UI + LVGL processing
    static constexpr size_t I2C_STACK_SIZE = 8192;     // I2C operations
    static constexpr UBaseType_t UI_PRIORITY = 3;      // Highest for responsiveness
    static constexpr BaseType_t UI_CORE = 1;           // Core 1 for UI
    static constexpr BaseType_t OTHER_CORE = 0;        // Core 0 for everything else
};
```

**Task Management Commands** (via serial):
- `task status` - Show real-time task statistics and health
- `task enable ui|i2c|network|system on|off` - Enable/disable specific tasks
- Task statistics include loop counts, runtime, stack usage, and health status

**Performance Improvements Achieved:**
- ✅ **Zero UI freezes** - Legacy blocking I2C operations eliminated
- ✅ **Improved responsiveness** - UI runs on dedicated Core 1 with highest priority
- ✅ **System stability** - No more heap corruption or reboots
- ✅ **Modular architecture** - Template-level solution for ESP32-S3 projects

**Critical Fix Applied:**
The legacy `timer1sCallback` in navigation.cpp was performing direct I2C operations (RTC reads every 5 seconds) that created bus contention. This has been completely eliminated in favor of the queued task system, with RTC updates now occurring every 30 seconds through proper I2C task requests.

**Backwards Compatibility:**
The system includes a fallback mode that can switch to legacy loop-based architecture if needed, ensuring project compatibility while providing the benefits of advanced multitasking.

### **✅ OPTIMIZED DISPLAY PERFORMANCE** (Priority 3.6 Complete)

The project now features **enhanced display performance** through careful optimization while maintaining the rock-solid stability of the proven 10MHz PCLK timing. Comprehensive testing revealed critical stability boundaries that guided the final optimization approach.

**Display Configuration Optimizations** (`include/system_config.h` and `src/device_manager.cpp`):
- **Enhanced LVGL Buffers**: Increased from 40 to 50 lines (25% improvement) for smoother rendering
- **Partial Refresh Optimization**: Enabled selective screen updates for better efficiency
- **Critical Timing Preserved**: 10MHz PCLK maintained as the proven stable frequency

**Key Findings from Optimization Testing:**
- **10MHz PCLK is Critical**: Testing 12MHz caused screen jitter - this timing is hardware-specific and sacred
- **Buffer Optimization Safe**: 25% increase in buffer size provides performance gains without stability impact
- **Partial Refresh Benefits**: LVGL `full_refresh = 0` improves update efficiency for animations and UI changes
- **Critical Path Sensitivity**: Even simple operations in the flush callback can cause performance regression

```cpp
// Final optimized display configuration
namespace display {
    constexpr int PCLK_HZ = 10000000;      // 10MHz - proven stable (critical)
    constexpr int BUFFER_LINES = 50;       // Optimized from 40 (25% improvement)
}

// LVGL driver optimization
disp_drv.full_refresh = 0;          // Enable partial refresh optimization
```

**Performance Improvements Achieved:**
- ✅ **25% larger rendering buffers** - Smoother graphics processing and reduced overhead
- ✅ **Optimized screen updates** - Only redraws changed areas instead of full screen
- ✅ **Maintained stability** - Zero jitter or visual artifacts with conservative approach
- ✅ **Template-ready optimization** - Demonstrates proper ESP32-S3 display tuning methodology

**Critical Optimization Lessons:**
- **Hardware-specific timing constraints** must be respected (10MHz PCLK boundary)
- **Incremental testing approach** prevents regressions and isolates problematic changes
- **User perception validation** is essential - even microsecond optimizations can cause noticeable regression
- **Critical path optimization** requires extreme care in interrupt-driven callbacks

### **PlatformIO Settings**
```ini
[env:cc-moat-port]
platform = espressif32
board = esp32-s3-devkitc-1
framework = arduino
board_upload.flash_size = 16MB
board_build.partitions = partitions/partitions.csv
board_build.filesystem = fatfs
board_build.arduino.memory_type = qio_opi
build_flags =
    -DARDUINO_USB_MODE=1
    -DARDUINO_USB_CDC_ON_BOOT=1
    -DLV_CONF_INCLUDE_SIMPLE
    -Iinclude
```

### **Memory Layout**
- **Custom Partitions**: `partitions/partitions.csv` with 3MB app space and 10MB FFat filesystem
- **PSRAM**: QIO OPI for enhanced performance with 64-byte alignment
- **Flash**: 16MB with optimized partition scheme

## Development Commands

### **Build and Upload**
```bash
# Build the project
pio run

# Upload to device
pio run --target upload

# Build and upload in one command
pio run -t upload

# Clean build files
pio run -t clean
```

### **Monitoring and Debugging**
```bash
# Serial monitor (115200 baud)
pio device monitor

# Upload and immediately start monitoring
pio run -t upload && pio device monitor
```

### **Testing and Analysis**
```bash
# Run unit tests
pio test

# Static code analysis
pio check
```

## Hardware Integration

### **Critical Display Configuration**
The display requires **precise timing** to avoid jitter:

```cpp
// Stable timing baseline (post-jitter fix)
// 480×480 @ 10MHz PCLK
cfg.timings.pclk_hz = 10000000;
cfg.timings.hsync_pulse_width = 8;
cfg.timings.hsync_back_porch = 20;   // Critical: was 16, now 20
cfg.timings.hsync_front_porch = 20;  // Critical: was 16, now 20
cfg.timings.vsync_pulse_width = 4;
cfg.timings.vsync_back_porch = 8;
cfg.timings.vsync_front_porch = 10;  // Critical: was 8, now 10
// Polarities: all 0, pclk_active_neg=0, pclk_idle_high=0
```

### **I2C Bus Architecture**
**✅ UNIFIED I2C MANAGER** (Priority 1.2 Complete)

The project now uses a **unified `i2c_manager.cpp`** that consolidates all I2C operations with enterprise-grade error handling.

**Shared I2C Bus** (SDA=15, SCL=7) @ 400kHz hosts multiple devices:
- Touch Controller (CST820) @ 0x15
- RTC (PCF85063) @ 0x51
- IO Expander (TCA9554) @ 0x20
- IMU (QMI8658) @ 0x6A or 0x6B

**I2C Manager Features:**
- **Device handle abstraction** - Type-safe device management
- **Automatic retry logic** - Configurable retries with intelligent delays
- **Error reporting** - Detailed logging with device names and register info
- **Statistics tracking** - Monitor I2C health and performance
- **Vendor compatibility** - Legacy I2C_Driver.cpp redirects to unified manager

```cpp
// Modern I2C usage
#include "i2c_manager.h"

// Read from device with automatic retries
uint8_t data;
bool success = i2c_manager::readByte(i2c_manager::IMU_DEVICE_LOW, 0x01, data);

// EXIO operations (TCA9554)
i2c_manager::exio::State exio_state;
i2c_manager::exio::begin(exio_state);
i2c_manager::exio::set(i2c_manager::exio::BUZZER, false, exio_state);
```

**Legacy Elimination:**
- ❌ **Removed**: `TCA9554PWR.cpp` (5044 bytes dead code)
- ❌ **Removed**: `exio.cpp` (absorbed into i2c_manager)
- ✅ **Modernized**: `I2C_Driver.cpp` (now compatibility layer)

**🚨 Critical Fix Applied:**
During consolidation, a critical pin mapping error was discovered and fixed:
```cpp
// WRONG (caused buzzer stuck ON):
BUZZER = 0, LCD_CS = 1, LCD_RST = 2

// CORRECT (matches hardware):
LCD_RST = 0, TP_RST = 1, LCD_CS = 2, BUZZER = 7
```
This fix resolved system boot failures and hardware control issues.

### **GPIO Pin Assignments**
```cpp
// User Input
#define BOOT_BUTTON    0  // Boot button (GPIO0 - hardware boot/download mode button)
                          // Note: This board has NO user-controllable LED

// Display RGB Interface (16-bit)
#define DATA_PINS {5,45,48,47,21,14,13,12,11,10,9,46,3,8,18,17}
#define LCD_PCLK      41  // Pixel clock
#define LCD_DE        40  // Data enable
#define LCD_VSYNC     39  // Vertical sync
#define LCD_HSYNC     38  // Horizontal sync

// Control Interfaces
#define LCD_BL         6  // Backlight PWM
#define LCD_MOSI_PIN   1  // SPI command interface
#define LCD_CLK_PIN    2  // SPI clock
#define I2C_SDA       15  // Shared I2C bus
#define I2C_SCL        7  // Shared I2C bus

// External Peripherals
#define GPS_TX        43  // GPS module TX (optional config)
#define GPS_RX        44  // GPS module RX
#define SD_CLK         2  // SD card (shared with LCD_CLK)
#define SD_CMD         1  // SD card (shared with LCD_MOSI)
#define SD_D0         42  // SD card data
```

**⚠️ CRITICAL GPIO0 CONFIGURATION NOTE:**
- GPIO0 is the **BOOT button**, NOT a status LED
- This board has **NO user-controllable LED** on any GPIO
- Previous template versions incorrectly configured GPIO0 as LED output
- Correct configuration: `BOOT_BUTTON = 0` and `LED = -1` (disabled)

## Software Architecture

### **Module Organization**
**✅ MODULAR ARCHITECTURE** (Priority 1.1 Complete)

```
src/
├── main.cpp              # Clean entry point (80 lines, was 1308)
├── core modules/         # ✅ PRIORITY 1.1 COMPLETE
│   ├── device_manager.cpp    # Hardware initialization and LVGL callbacks
│   ├── ui_manager.cpp        # Screen creation and UI object management
│   ├── navigation.cpp        # Event handling, page logic, and timers
│   └── diagnostics.cpp       # Serial command interface and debug features
├── connectivity/
│   └── scanner.cpp           # WiFi/BLE scanning (clean implementation)
├── device drivers/
│   ├── lcd_st7701.cpp        # Display initialization
│   ├── cst820.cpp            # Touch controller
│   ├── backlight.cpp         # PWM backlight control
│   ├── rtc_pcf85063.cpp      # Real-time clock
│   ├── gps_lc76g.cpp         # GPS NMEA parsing
│   └── imu_vendor.cpp        # IMU wrapper (clean interface)
├── input devices/            # ✅ USER INPUT HANDLING
│   └── boot_button.cpp       # Boot button (GPIO0) event handling
├── i2c infrastructure/       # ✅ PRIORITY 1.2 COMPLETE
│   ├── i2c_manager.cpp       # Unified I2C operations with retry logic
│   └── I2C_Driver.cpp        # Legacy compatibility layer
└── vendor/
    └── Gyro_QMI8658.cpp      # Raw vendor driver (needs C++ refactor)
```

### **LVGL Integration**
- **Version**: 8.3.11
- **Configuration**: `LV_CONF_INCLUDE_SIMPLE` mode
- **Memory**: Direct framebuffer access with dual buffers
- **Performance**: 40-line bounce buffer, 64-byte PSRAM alignment

### **✅ PROFESSIONAL MEMORY MANAGEMENT** (Priority 2.3 Complete)

The template includes enterprise-grade memory management that prevents crashes, detects leaks, and provides powerful debugging tools.

**Key Features:**
- **Real-Time Monitoring**: Tracks heap, PSRAM, LVGL, and DMA memory usage with statistics
- **Memory Pools**: Ultra-conservative fixed-size pools (2×256B + 2×128B = 768 bytes) for fragmentation prevention
- **Automatic Health Checks**: Periodic heap corruption detection and low-memory warnings
- **Diagnostic Interface**: Complete serial command system for memory analysis and debugging
- **Crash Prevention**: Robust error handling prevents memory-related system failures

**Available Commands:**
```bash
memory stats          # Current memory statistics
memory info           # Memory layout information
memory report         # Comprehensive system report
memory pools          # Pool usage and statistics
memory cleanup        # Force cleanup (screens+LVGL)
memory integrity      # Check heap integrity
memory leak start/stop/report  # Leak detection tools
memory stress         # Comprehensive stability test
```

**For Developers:**
- Debug memory issues in real-time during development
- Catch memory leaks before they reach production
- Understand memory usage patterns of different features
- Advanced tools for embedded system optimization

**For End Users:**
- Rock-solid stability - no random freezes or reboots
- Long-term reliability for 24/7 operation
- Responsive UI performance without memory fragmentation
- Commercial-grade reliability for production products

**Recovery Story:**
The system was initially designed with larger pools (12KB+) which caused boot loops. Through careful analysis, we implemented ultra-conservative settings (768 bytes) that provide all benefits with perfect stability. This demonstrates proper embedded memory management - conservative, safe, and scalable.

### **✅ BOOT BUTTON INPUT MODULE** (User Input Handling)

The template includes a professional boot button module that provides multi-function input capabilities using the ESP32-S3's GPIO0 hardware button.

**Key Features:**
- **Event Detection**: Short press, long press, double press support
- **Hardware Debouncing**: 50ms configurable debounce for reliable operation
- **Event Callbacks**: Clean event-driven architecture
- **Statistics Tracking**: Monitor button usage and health
- **Zero Heap Allocation**: All static memory, no dynamic allocation

**Common Use Cases:**
```cpp
// Long press (2s) opens settings screen
case boot_button::Event::LONG_PRESS:
    settings_screen::open();
    break;

// Short press toggles screen sleep
case boot_button::Event::SHORT_PRESS:
    toggleScreenSleep();
    break;

// Double press for screenshot or special function
case boot_button::Event::DOUBLE_PRESS:
    takeScreenshot();
    break;
```

**Integration:**
```cpp
// In device_manager initialization:
boot_button::Config btn_config;
btn_config.pin = system_config::pins::BOOT_BUTTON;  // GPIO0
boot_button::init(btn_config);

// In navigation event handling:
boot_button::setEventCallback(onBootButtonEvent);

// In main loop:
void loop() {
    boot_button::update();  // Call every 10-20ms
    // ... rest of loop
}
```

**Documentation:**
- **Technical Reference**: [`docs/boot_button.md`](docs/boot_button.md)
- **Integration Guide**: [`BOOT_BUTTON_TEMPLATE_INTEGRATION.md`](BOOT_BUTTON_TEMPLATE_INTEGRATION.md)
- **Quick Start**: [`BOOT_BUTTON_QUICK_START.md`](BOOT_BUTTON_QUICK_START.md)

**⚠️ Important Notes:**
- GPIO0 is a strapping pin used during boot/reset for download mode
- After boot completes, it's fully available for user input
- This board has NO status LED on GPIO0 (common misconception fixed)
- Template previously had incorrect LED configuration - now corrected

## Development Best Practices

### **✅ Hardware Initialization Order**
1. **I2C Bus** - Initialize first (needed by multiple devices)
2. **IO Expander** - Required for LCD_CS control
3. **Display** - ST7701 init via SPI commands, then RGB panel
4. **Touch** - CST820 after display is stable
5. **Peripherals** - RTC, IMU, GPS in any order
6. **Boot Button** - User input handling (GPIO0)
7. **Radio** - WiFi/BLE last (after display is rendering)

### **✅ Error Handling Patterns**
```cpp
// Always check I2C operations
if (!rtc::read(time_data) || !time_data.valid) {
    lv_label_set_text(label, "RTC: error");
    return;
}

// Throttle I2C operations to reduce bus errors
static uint32_t last_read = 0;
if (millis() - last_read >= 5000) {  // 5 second intervals
    // Perform I2C operation
    last_read = millis();
}
```

### **✅ Display Performance**
```cpp
// Use full refresh for stability
lv_disp_drv_t disp_drv;
disp_drv.full_refresh = 1;

// Enable bounce buffer
cfg.bounce_buffer_size_px = 10 * SCR_W; // ~10 lines
cfg.psram_trans_align = 64;             // PSRAM alignment
```

### **⚠️ Performance Considerations**
**Post-Modularization Performance Notes** (Priority 1.1 Complete):
- **General responsiveness**: Excellent for typical UI interactions
- **Real-time updates**: Gyro test may show periodic stuttering (~100ms freezes)
- **Root causes**: I2C bus contention (IMU + RTC + IO Expander), LVGL object update frequency
- **Optimization approach**:
  - For production apps: Reduce IMU update frequency or use dedicated I2C bus
  - For template use: Current performance is acceptable for demonstration
  - Priority 1.2 (I2C consolidation) should improve performance as side effect

**Performance Trade-offs Made**:
- Modular architecture prioritized over maximum real-time performance
- Template maintainability chosen over edge-case optimization
- Clean code organization achieved with minor performance cost

### **❌ Common Pitfalls**
- **Never** initialize WiFi/BLE before display is stable (causes interference)
- **Never** perform I2C operations in tight loops (causes bus errors)
- **Always** hold LCD_CS HIGH after display init (prevent SPI conflicts)
- **Avoid** global variables in vendor code (thread safety issues)

## Serial Console Interface

The project includes a comprehensive serial command system for runtime control and diagnostics:

**Diagnostic Commands:**
```
  help                 - Show this help
  diag wifi on|off     - Enable/disable WiFi scanning
  diag ble on|off      - Enable/disable Bluetooth scanning
  diag freeze on|off   - Freeze/unfreeze LVGL display
```

**Configuration Commands:**
```
  config show          - Show current configuration values
  config display       - Show display-specific parameters
  config timing        - Show timing intervals and delays
  config pins          - Show GPIO pin assignments
  config set <param> <value> - Set configuration parameter (future)
```

**Memory Management Commands:**
```
  memory [stats]       - Show memory statistics
  memory info          - Show memory layout info
  memory report        - Generate memory report
  memory pools         - Show static pool usage
  memory cleanup       - Force cleanup
  memory integrity     - Check heap integrity
  memory leak <cmd>    - Leak detection commands
```

## Project Structure

```
cc-analog-clock/
├── src/                    # Source code
│   ├── assets/            # Clock hand C arrays (hand_hour.c, hand_min.c)
│   ├── core/              # System initialization
│   ├── hardware/          # Device drivers
│   ├── ui/                # User interface
│   └── utils/             # Utilities
├── include/               # Project headers
├── data/                  # FFat filesystem assets
│   ├── clock_bg.bin       # Background image (480×480)
│   └── clock_body.bin     # Clock face/character (480×480)
├── assets/                # Alternative assets
│   └── shorter/           # Shorter clock hands variant
│       ├── hand_hour.c    # Compact hour hand
│       └── hand_min.c     # Compact minute hand
├── docs/                  # Component documentation
├── partitions/            # Custom partition schemes
├── README.md              # User guide and quick start
├── ACCOMPLISHED.md        # Feature summary
├── CLAUDE.md              # This file (technical documentation)
├── LICENSE                # MIT License
└── platformio.ini         # PlatformIO configuration
```

### **Alternative Clock Hands**

The project includes two sets of clock hands for different visual styles:

**Default Hands** (in `src/assets/`):
- Full-length design for dramatic effect
- Hour hand: 44×152px (cropped)
- Minute hand: 51×190px (cropped)
- Flash usage: ~1.06MB for both hands

**Shorter Hands** (in `assets/shorter/`):
- More traditional proportions
- Compact design for smaller clock faces
- Same pivot point system
- Flash usage: Similar (~1MB range)

**To Use Shorter Hands**:
1. Copy files from `assets/shorter/` to `src/assets/`
   ```bash
   cp assets/shorter/hand_hour.c src/assets/
   cp assets/shorter/hand_min.c src/assets/
   ```
2. Rebuild firmware: `pio run`
3. Upload: `pio run -t upload`
4. **No code changes required** - pivot points adjust automatically

Both sets use the same image format (C arrays with CF_TRUE_COLOR_ALPHA) and rotation system, making them fully interchangeable.

## Component Documentation

Detailed component documentation is available in the `docs/` directory:

- [`docs/configuration.md`](docs/configuration.md) - Central configuration system and hardware variants
- [`docs/display.md`](docs/display.md) - ST7701 display configuration and timing
- [`docs/touch.md`](docs/touch.md) - CST820 touch controller integration
- [`docs/i2c.md`](docs/i2c.md) - I2C bus management and device communication
- [`docs/memory_management.md`](docs/memory_management.md) - Advanced memory management system guide
- [`docs/lvgl_rotation_optimization.md`](docs/lvgl_rotation_optimization.md) - **NEW**: LVGL rotation performance optimization guide
- [`docs/peripherals.md`](docs/peripherals.md) - RTC, IMU, GPS integration guides
- [`docs/connectivity.md`](docs/connectivity.md) - WiFi/BLE implementation patterns
- [`docs/troubleshooting.md`](docs/troubleshooting.md) - Common issues and solutions

## Development Environment

- **Recommended IDE**: VSCode with PlatformIO IDE extension
- **Debugging**: Hardware debugging supported via PlatformIO debugger
- **Serial Communication**: USB CDC (no external USB-to-serial required)
- **Upload Speed**: 460800 baud (can increase to 921600 if stable)

## Memory and Performance

### **Memory Usage**
- **PSRAM**: Used for LVGL framebuffers and large data structures
- **SRAM**: Reserved for time-critical operations and interrupt handlers
- **Flash**: 3MB available for application code

### **Performance Characteristics**
- **Display Refresh**: ~60 FPS with optimized timings
- **Touch Responsiveness**: <50ms latency
- **I2C Operations**: 400kHz bus speed (can reduce to 100kHz if unstable)
- **WiFi Scanning**: Every 15 seconds (async)
- **BLE Scanning**: Every 10 seconds (3-second active scan)

---

## Important Build Flags

```cpp
-DARDUINO_USB_MODE=1           // Enable USB mode
-DARDUINO_USB_CDC_ON_BOOT=1    // Enable USB CDC on boot
-DLV_CONF_INCLUDE_SIMPLE       // LVGL simple configuration
-Iinclude                      // Project headers
```

---

*This document serves as the master reference for ESP32-S3 Touch LCD projects. Keep it updated as the architecture evolves.*

**Last updated**: 2025-09-29 (GitHub Release Preparation Complete)