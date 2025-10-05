#ifndef NAVIGATION_H
#define NAVIGATION_H

#include <lvgl.h>
#include "ui_manager.h"
#include "device_manager.h"

namespace navigation {

// Navigation state
struct NavState {
    // Touch tracking
    volatile int16_t touch_x = 240;
    volatile int16_t touch_y = 240;
    volatile bool touch_pressed = false;

    // FPS tracking
    volatile uint32_t flush_count = 0;

    // First frame tracking
    volatile bool first_frame_done = false;
};

// Initialize navigation system
bool init();

// Get navigation state
NavState& getNavState();

// Timer callbacks
void clockTimerCallback(lv_timer_t* timer);

// Connect UI events (placeholder for future features)
void connectEventHandlers();

} // namespace navigation

#endif // NAVIGATION_H