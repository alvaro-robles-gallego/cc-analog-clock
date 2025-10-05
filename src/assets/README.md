# Image Asset Conversion Instructions

This directory contains C array versions of images for LVGL rotation support.

## Why C Arrays?

LVGL 8.3 rotation (`lv_img_set_angle()`) **only works with C array images**, not file-based images. Converting images to C arrays allows smooth rotation without file system overhead.

## How to Generate C Arrays

### Option 1: LVGL Online Image Converter (Easiest)

1. Go to: https://lvgl.io/tools/imageconverter
2. Select **LVGL v8** tab
3. Upload your image file (e.g., `hand_hour.png`)
4. Settings:
   - **Color format**: `CF_TRUE_COLOR_ALPHA` ⚠️ **IMPORTANT: ALPHA is required for transparency!**
   - **Output format**: `C array`
5. Click **Convert**
6. Download the generated `.c` file
7. The tool generates only the `.c` file - create the `.h` file manually (see below)

**Why CF_TRUE_COLOR_ALPHA?**
- Without alpha channel, transparent areas become opaque black, blocking layers underneath
- TRUE_COLOR_ALPHA preserves transparency for proper layer stacking
- This is essential for the clock hands to show the body/background layers properly

### Option 2: Command Line Converter

```bash
# Install lv_img_conv
npm install -g lv_img_conv

# Convert image to C array with alpha channel
lv_img_conv hand_hour.png -f true_color_alpha -o hand_hour.c -t c_array
```

**Note**: Use `-f true_color_alpha` (not `true_color`) to preserve transparency!

## File Placement

- Place `.c` files in: `src/assets/`
- Place `.h` files in: `include/assets/`

Example:
```
src/assets/hand_hour.c
include/assets/hand_hour.h
src/assets/hand_min.c
include/assets/hand_min.h
```

## Integration

In your code, include the header:
```cpp
#include "assets/hand_hour.h"

// Use the C array directly
lv_img_set_src(img_hour, &hand_hour);
```

The C array variable name will match the filename (e.g., `hand_hour.png` → `hand_hour` variable).

## Image Cropping Strategy

**⚠️ CRITICAL OPTIMIZATION:** Always crop hand images to the minimum bounding box!

Full 480×480 images waste massive amounts of flash memory. Cropped images provide:
- **42% flash reduction** (from 95.3% to 52.9%)
- Identical visual quality
- Same rotation smoothness

**Cropping Process:**
1. Open hand image in image editor
2. Crop to minimum bounding box around the visible pixels
3. Note the pixel coordinates of the pivot point (rotation center)
4. Convert cropped image to C array with CF_TRUE_COLOR_ALPHA
5. Update code with new image dimensions and pivot coordinates

## Current Implementation

✅ **Successfully Implemented with Optimized Cropping!**

The clock uses a hybrid approach for maximum efficiency:
- **Background & Body**: Loaded from FFat filesystem (no rotation needed)
- **Hour & Minute Hands**: Embedded as cropped C arrays in firmware (supports rotation)
- **Seconds Hand**: Red rectangle rendered as LVGL object

**Clock Hand Specifications:**

| Hand | Size | Pivot Point | Flash Size | File |
|------|------|-------------|------------|------|
| Hour | 44×152px | (31, 139) | 473 KB | `hand_hour.c` |
| Minute | 51×190px | (19, 177) | 592 KB | `hand_min.c` |
| Seconds | 4×200px | (2, 200) | N/A | Red rectangle object |

**Pivot Point Positioning:**
```cpp
// Position image so pivot point aligns with screen center (240, 240)
lv_obj_set_pos(img_hour, 240 - 31, 240 - 139);  // = (209, 101)
lv_img_set_pivot(img_hour, 31, 139);            // Pivot within image

lv_obj_set_pos(img_min, 240 - 19, 240 - 177);   // = (221, 63)
lv_img_set_pivot(img_min, 19, 177);             // Pivot within image
```

**Key Configuration:**
- Color format: **CF_TRUE_COLOR_ALPHA** (critical for transparency)
- Rotation API: `lv_img_set_angle()` with `lv_img_set_pivot()`
- Build config: `build_src_filter = +<*> +<assets/*.c>` in `platformio.ini`

**Performance Comparison:**

| Version | Flash Usage | Flash Used | Savings |
|---------|-------------|------------|---------|
| Full-size hands (480×480) | 95.3% | 2,997,869 bytes | Baseline |
| Cropped hour only | 74.0% | 2,326,749 bytes | 671 KB saved |
| **Cropped both hands** | **52.9%** | **1,664,577 bytes** | **1.33 MB saved (42%)** |

- RAM usage: 36% (117,888 bytes / 327,680 bytes)
- Smooth rotation at all angles with proper transparency
- Layer order: bg → body → minute → hour → seconds (red rectangle)
