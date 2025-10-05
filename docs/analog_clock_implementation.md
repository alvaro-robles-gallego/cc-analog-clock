# Analog Clock Implementation Summary

**Project:** ESP32-S3 Analog Clock with Rotating Hands
**Date:** 2025-09-30
**Status:** ✅ Working - Ready for Optimization

---

## Overview

A fully functional analog clock implementation for ESP32-S3 with 480×480 IPS display, featuring:
- Three rotating hands (hour, minute, seconds)
- Layered clock face (background + body)
- Real-time clock (RTC) integration
- Optimized flash usage through image cropping

---

## Technical Architecture

### Display Layers (Bottom to Top)

1. **Background** - Static image from filesystem (`clock_bg.bin`)
2. **Body** - Static image from filesystem (`clock_body.bin`)
3. **Minute Hand** - Cropped C array image (51×190px)
4. **Hour Hand** - Cropped C array image (44×152px)
5. **Seconds Hand** - Red rectangle rendered as LVGL object (4×200px)

### Rotation Implementation

**CRITICAL DISCOVERY:** LVGL 8.3 rotation (`lv_img_set_angle()`) only works with C array images, NOT file-based images from filesystem.

**Solution:**
- Static layers (bg/body) loaded from FFat filesystem (no rotation needed)
- Moving hands compiled as C arrays in firmware (enables rotation)
- Seconds hand uses LVGL object with transform rotation

### Image Specifications

| Asset | Type | Size | Pivot Point | Flash Size | Location |
|-------|------|------|-------------|------------|----------|
| Background | File (.bin) | 480×480px | N/A | FFat | `F:/clock_bg.bin` |
| Body | File (.bin) | 480×480px | N/A | FFat | `F:/clock_body.bin` |
| Hour Hand | C array | 44×152px | (31, 139) | 473 KB | `src/assets/hand_hour.c` |
| Minute Hand | C array | 51×190px | (19, 177) | 592 KB | `src/assets/hand_min.c` |
| Seconds Hand | LVGL object | 4×200px | (2, 200) | N/A | Created at runtime |

---

## Pivot Point Mathematics

All hands rotate around screen center: **(240, 240)**

**Formula:**
```cpp
// Position object so its internal pivot aligns with screen center
lv_obj_set_pos(obj, 240 - pivot_x, 240 - pivot_y);
lv_img_set_pivot(obj, pivot_x, pivot_y);
```

**Hour Hand Example:**
```cpp
// Pivot at (31, 139) within 44×152 image
lv_obj_set_pos(img_hour, 240 - 31, 240 - 139);  // = (209, 101)
lv_img_set_pivot(img_hour, 31, 139);
```

**Minute Hand Example:**
```cpp
// Pivot at (19, 177) within 51×190 image
lv_obj_set_pos(img_min, 240 - 19, 240 - 177);   // = (221, 63)
lv_img_set_pivot(img_min, 19, 177);
```

**Seconds Hand (Red Rectangle):**
```cpp
// Pivot at bottom of 4×200 rectangle
lv_obj_set_pos(second_hand, 240 - 2, 240 - 200);  // = (238, 40)
lv_obj_set_style_transform_pivot_x(second_hand, 2, 0);
lv_obj_set_style_transform_pivot_y(second_hand, 200, 0);
```

---

## Rotation Angle Calculations

**Time to Angle Conversion:**
```cpp
// Hour hand: 30° per hour + 0.5° per minute (12-hour face)
float hour_angle = (time_data.hour % 12) * 30.0f + time_data.minute * 0.5f;

// Minute hand: 6° per minute
float minute_angle = time_data.minute * 6.0f;

// Seconds hand: 6° per second
float second_angle = time_data.second * 6.0f;

// Convert to LVGL units (tenths of degrees)
int16_t hour_angle_lvgl = (int16_t)(hour_angle * 10.0f);
int16_t minute_angle_lvgl = (int16_t)(minute_angle * 10.0f);
int16_t second_angle_lvgl = (int16_t)(second_angle * 10.0f);
```

**Rotation APIs:**
```cpp
// Image rotation (for C array images)
lv_img_set_angle(img_hour, hour_angle_lvgl);
lv_img_set_angle(img_min, minute_angle_lvgl);

// Transform rotation (for LVGL objects like seconds hand)
lv_obj_set_style_transform_angle(second_hand, second_angle_lvgl, 0);
```

---

## Image Asset Generation

### LVGL Online Image Converter (Recommended)

1. **URL:** https://lvgl.io/tools/imageconverter
2. **Tab:** LVGL v8
3. **Settings:**
   - Color format: **CF_TRUE_COLOR_ALPHA** (⚠️ REQUIRED for transparency!)
   - Output format: **C array**
4. **Download:** Generated `.c` file
5. **Create header manually:** See header template below

### Command Line Alternative

```bash
npm install -g lv_img_conv
lv_img_conv hand_hour.png -f true_color_alpha -o hand_hour.c -t c_array
```

### Header Template

```cpp
#ifndef HAND_HOUR_H
#define HAND_HOUR_H

#ifdef __cplusplus
extern "C" {
#endif

#include "lvgl.h"

// Image size: 44×152 pixels
// Pivot point: (31, 139)
extern const lv_img_dsc_t hand_hour;

#ifdef __cplusplus
}
#endif

#endif
```

### Critical: Symbol Name Matching

The C array symbol name MUST match the header declaration:
```c
// In hand_hour.c - correct symbol name
const lv_img_dsc_t hand_hour = { ... };

// NOT: hand_hour2, img_hand_hour, etc.
```

---

## Performance Metrics

### Flash Usage Comparison

| Implementation | Flash Used | Flash % | Savings |
|----------------|------------|---------|---------|
| Full-size hands (480×480) | 2,997,869 bytes | 95.3% | Baseline |
| Cropped hour only | 2,326,749 bytes | 74.0% | 671 KB (21.3%) |
| **Cropped both hands** | **1,664,577 bytes** | **52.9%** | **1.33 MB (42.4%)** |

### Memory Usage

- **RAM:** 36.0% (117,888 / 327,680 bytes)
- **Flash:** 52.9% (1,664,577 / 3,145,728 bytes)

### Key Optimization

**Cropping images to minimum bounding box saved 42% flash memory with zero visual quality loss.**

---

## Build Configuration

### platformio.ini

```ini
[env:cc-analog-clock]
platform = espressif32
board = esp32-s3-devkitc-1
framework = arduino
board_upload.flash_size = 16MB
board_build.partitions = partitions/partitions.csv
board_build.filesystem = fatfs
build_flags =
    -DARDUINO_USB_MODE=1
    -DARDUINO_USB_CDC_ON_BOOT=1
    -DLV_CONF_INCLUDE_SIMPLE
    -Iinclude
    -Iinclude/assets
build_src_filter = +<*> +<assets/*.c>  # Required to compile C arrays
```

**Critical:** `build_src_filter = +<*> +<assets/*.c>` ensures C array files are compiled into firmware.

---

## Key Implementation Files

### Core UI Files

- `src/ui/ui_manager.cpp` - Creates all clock layers and hands
- `src/ui/navigation.cpp` - Updates hand rotation every second
- `include/ui/ui_manager.h` - UI state and function declarations

### Asset Files

- `src/assets/hand_hour.c` - Hour hand C array (44×152px)
- `src/assets/hand_min.c` - Minute hand C array (51×190px)
- `include/assets/hand_hour.h` - Hour hand declaration
- `include/assets/hand_min.h` - Minute hand declaration

### Hardware Integration

- `src/hardware/sensors/rtc_pcf85063.cpp` - Real-time clock driver
- `src/core/device_manager.cpp` - LVGL display driver setup

---

## Known Issues

### Rotation Jitter

**Status:** Present but deferred
**Description:** Slight visual jitter during hand rotation
**Impact:** Cosmetic - does not affect functionality
**Next Steps:** To be addressed in optimization phase

**Potential Solutions:**
- Adjust LVGL buffer settings
- Optimize `full_refresh` mode
- Fine-tune display timing parameters
- Investigate hardware acceleration options

---

## Build & Deploy

### Commands

```bash
# Clean build
pio run -t clean

# Build firmware
pio run

# Upload to device
pio run -t upload

# Monitor serial output
pio device monitor --baud 115200
```

### Upload Success Indicators

```
Flash will be erased from 0x00010000 to 0x001a6fff...
Wrote 1664944 bytes (1057886 compressed)...
Hash of data verified.
Leaving...
Hard resetting via RTS pin...
[SUCCESS] Took XX.XX seconds
```

---

## Code Integration Example

### Creating Clock Screen (ui_manager.cpp)

```cpp
#include "assets/hand_hour.h"
#include "assets/hand_min.h"

void createClockScreen() {
    // Layer 1: Background
    lv_obj_t* img_bg = lv_img_create(screen);
    lv_obj_set_pos(img_bg, 0, 0);
    lv_img_set_src(img_bg, "F:/clock_bg.bin");

    // Layer 2: Body
    lv_obj_t* img_body = lv_img_create(screen);
    lv_obj_set_pos(img_body, 0, 0);
    lv_img_set_src(img_body, "F:/clock_body.bin");

    // Layer 3: Minute hand (cropped C array)
    lv_obj_t* img_min = lv_img_create(screen);
    lv_obj_set_pos(img_min, 240 - 19, 240 - 177);
    lv_img_set_src(img_min, &hand_min);
    lv_img_set_pivot(img_min, 19, 177);

    // Layer 4: Hour hand (cropped C array)
    lv_obj_t* img_hour = lv_img_create(screen);
    lv_obj_set_pos(img_hour, 240 - 31, 240 - 139);
    lv_img_set_src(img_hour, &hand_hour);
    lv_img_set_pivot(img_hour, 31, 139);

    // Layer 5: Seconds hand (red rectangle)
    lv_obj_t* second_hand = lv_obj_create(screen);
    lv_obj_set_size(second_hand, 4, 200);
    lv_obj_set_style_bg_color(second_hand, lv_color_hex(0xFF0000), 0);
    lv_obj_set_pos(second_hand, 240 - 2, 240 - 200);
    lv_obj_set_style_transform_pivot_x(second_hand, 2, 0);
    lv_obj_set_style_transform_pivot_y(second_hand, 200, 0);
}
```

### Updating Hand Rotation (navigation.cpp)

```cpp
void clockTimerCallback(lv_timer_t*) {
    // Read time from RTC
    rtc::Time time_data;
    rtc::read(time_data);

    // Calculate angles
    float hour_angle = (time_data.hour % 12) * 30.0f + time_data.minute * 0.5f;
    float minute_angle = time_data.minute * 6.0f;
    float second_angle = time_data.second * 6.0f;

    // Convert to LVGL units
    int16_t hour_angle_lvgl = (int16_t)(hour_angle * 10.0f);
    int16_t minute_angle_lvgl = (int16_t)(minute_angle * 10.0f);
    int16_t second_angle_lvgl = (int16_t)(second_angle * 10.0f);

    // Update hands
    lv_img_set_angle(ui.clock_hour_hand, hour_angle_lvgl);
    lv_img_set_angle(ui.clock_minute_hand, minute_angle_lvgl);
    lv_obj_set_style_transform_angle(ui.clock_second_hand, second_angle_lvgl, 0);

    // Force screen refresh
    lv_obj_invalidate(ui.screen_clock);
}
```

---

## Testing Checklist

- [x] All three hands visible and rotating
- [x] Hour hand moves at correct speed (30° per hour)
- [x] Minute hand moves at correct speed (6° per minute)
- [x] Seconds hand moves at correct speed (6° per second)
- [x] Hands pivot correctly from screen center (240, 240)
- [x] Transparency working (layers show through)
- [x] RTC time accurately reflected
- [x] No build errors or warnings
- [x] Flash usage optimized (52.9%)
- [ ] Rotation smoothness optimized (deferred)

---

## Next Steps (Optimization Phase)

1. **Address rotation jitter**
   - Test different LVGL buffer configurations
   - Experiment with partial refresh settings
   - Profile rendering performance

2. **Further optimizations**
   - Consider hardware acceleration
   - Optimize timer callback frequency
   - Reduce screen invalidation overhead

3. **Additional features**
   - Date display
   - Customizable hand colors
   - Different clock face themes

---

## Lessons Learned

1. **LVGL 8.3 rotation only works with C arrays** - File-based images cannot be rotated
2. **CF_TRUE_COLOR_ALPHA is critical** - Without alpha channel, transparency doesn't work
3. **Image cropping provides massive savings** - 42% flash reduction with zero quality loss
4. **Pivot points require careful calculation** - Must account for both image and screen coordinates
5. **Symbol names must match exactly** - C array symbol must match header declaration
6. **Build configuration matters** - `build_src_filter` is required to compile C arrays

---

**Version:** 1.0.0
**Last Updated:** 2025-09-30
**Author:** ESP32-S3 Analog Clock Project
**License:** MIT
