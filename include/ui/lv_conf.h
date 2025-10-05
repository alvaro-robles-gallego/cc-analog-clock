#ifndef LV_CONF_H
#define LV_CONF_H

#define LV_USE_DEV_VERSION 1

// Memory
#define LV_MEM_SIZE (48 * 1024U)

// Color settings
#define LV_COLOR_DEPTH 16

// Image cache for rotation/transformation
// Increased from 8 to 16 for better rotation caching (stores more transformed versions)
#define LV_IMG_CACHE_DEF_SIZE 16
#define LV_CACHE_DEF_SIZE 16

// Display
#define LV_DISP_DEF_REFR_PERIOD 30
#define LV_DPI_DEF 130

// Input devices
#define LV_USE_PERF_MONITOR 1
#define LV_USE_MEM_MONITOR 0

// Fonts
#define LV_FONT_MONTSERRAT_14 1
#define LV_FONT_MONTSERRAT_18 1
#define LV_FONT_MONTSERRAT_20 1
#define LV_FONT_MONTSERRAT_22 1

// File system
#define LV_USE_FS_POSIX 1
#define LV_FS_POSIX_LETTER 'F'
#define LV_FS_POSIX_PATH "/fatfs"
#define LV_FS_POSIX_CACHE_SIZE 0

// Widgets
#define LV_USE_BTN 1
#define LV_USE_LABEL 1
#define LV_USE_SLIDER 1
#define LV_USE_SWITCH 1
#define LV_USE_TEXTAREA 1
#define LV_USE_KEYBOARD 1
#define LV_USE_TABVIEW 1

// Others
#define LV_USE_LOG 1
#define LV_USE_USER_DATA 1

#endif // LV_CONF_H