#ifndef TASK_MANAGER_H
#define TASK_MANAGER_H

#include <freertos/FreeRTOS.h>
#include <freertos/task.h>
#include <freertos/queue.h>
#include <freertos/semphr.h>
#include <Arduino.h>

/**
 * @file task_manager.h
 * @brief FreeRTOS Task Management for ESP32-S3 Touch LCD Template
 *
 * Implements advanced multitasking architecture to eliminate freezes
 * and improve system responsiveness. Addresses Priority 3.7 requirements.
 */

namespace task_manager {

// =============================================================================
// TASK CONFIGURATION
// =============================================================================

struct TaskConfig {
    // Task stack sizes (in bytes) - increased for safety
    static constexpr size_t UI_STACK_SIZE = 16384;     // UI + LVGL processing (doubled)
    static constexpr size_t I2C_STACK_SIZE = 8192;     // I2C operations (doubled)
    static constexpr size_t NETWORK_STACK_SIZE = 12288; // WiFi/BLE scanning (doubled)
    static constexpr size_t SYSTEM_STACK_SIZE = 8192;  // Memory, diagnostics (doubled)

    // Task priorities (higher number = higher priority)
    static constexpr UBaseType_t UI_PRIORITY = 3;      // Highest for responsiveness
    static constexpr UBaseType_t I2C_PRIORITY = 2;     // Medium for device comm
    static constexpr UBaseType_t NETWORK_PRIORITY = 1; // Low for scanning
    static constexpr UBaseType_t SYSTEM_PRIORITY = 1;  // Low for background tasks

    // Core assignments
    static constexpr BaseType_t UI_CORE = 1;           // Core 1 for UI
    static constexpr BaseType_t OTHER_CORE = 0;        // Core 0 for everything else

    // Update intervals (in milliseconds)
    static constexpr uint32_t UI_UPDATE_MS = 10;       // 100 FPS max
    static constexpr uint32_t I2C_PROCESS_MS = 20;     // 50 Hz I2C processing
    static constexpr uint32_t NETWORK_UPDATE_MS = 1000; // 1 Hz network checks
    static constexpr uint32_t SYSTEM_UPDATE_MS = 5000;  // 0.2 Hz system checks

    // Queue sizes
    static constexpr size_t I2C_QUEUE_SIZE = 16;       // I2C request queue
    static constexpr size_t UI_QUEUE_SIZE = 8;         // UI update queue
};

// =============================================================================
// I2C REQUEST SYSTEM
// =============================================================================

enum class I2CDeviceType {
    RTC,
    IMU,
    EXIO,
    TOUCH
};

enum class I2COperation {
    READ,
    WRITE,
    PING
};

struct I2CRequest {
    I2CDeviceType device;
    I2COperation operation;
    uint8_t device_addr;
    uint8_t reg_addr;
    uint8_t* data;
    size_t data_len;
    bool success;
    uint32_t timestamp;
    TaskHandle_t requester_task;

    // Callback for completion notification
    void (*callback)(const I2CRequest& req);
};

// =============================================================================
// UI UPDATE SYSTEM
// =============================================================================

enum class UIUpdateType {
    STATUS_LABEL,
    SENSOR_DATA,
    NETWORK_INFO,
    MEMORY_STATS
};

struct UIUpdate {
    UIUpdateType type;
    char data[64];  // String data for UI updates
    uint32_t timestamp;
};

// =============================================================================
// TASK STATISTICS
// =============================================================================

struct TaskStats {
    uint32_t loop_count;
    uint32_t cpu_utilization;  // Percentage
    uint32_t stack_high_water; // Remaining stack space
    uint32_t last_runtime_ms;
    bool is_healthy;
    char status_message[32];
};

struct SystemStats {
    TaskStats ui_task;
    TaskStats i2c_task;
    TaskStats network_task;
    TaskStats system_task;

    uint32_t total_i2c_requests;
    uint32_t failed_i2c_requests;
    uint32_t ui_updates_queued;
    uint32_t memory_usage_bytes;

    bool tasks_running;
    uint32_t uptime_ms;
};

// =============================================================================
// PUBLIC API
// =============================================================================

/**
 * @brief Initialize task manager and create all tasks
 * @return true if successful, false on failure
 */
bool init();

/**
 * @brief Start all FreeRTOS tasks
 * @return true if successful, false on failure
 */
bool startTasks();

/**
 * @brief Stop all tasks and return to loop-based architecture
 */
void stopTasks();

/**
 * @brief Check if tasks are running
 * @return true if tasks are active, false if using loop mode
 */
bool isTaskModeActive();

/**
 * @brief Queue an I2C request for processing
 * @param req I2C request structure
 * @return true if queued successfully, false if queue full
 */
bool queueI2CRequest(const I2CRequest& req);

/**
 * @brief Queue a UI update for processing
 * @param update UI update structure
 * @return true if queued successfully, false if queue full
 */
bool queueUIUpdate(const UIUpdate& update);

/**
 * @brief Get current system statistics
 * @return System statistics structure
 */
SystemStats getSystemStats();

/**
 * @brief Enable/disable specific tasks for debugging
 * @param ui_enabled Enable UI task
 * @param i2c_enabled Enable I2C task
 * @param network_enabled Enable Network task
 * @param system_enabled Enable System task
 */
void setTasksEnabled(bool ui_enabled, bool i2c_enabled, bool network_enabled, bool system_enabled);

/**
 * @brief Print task status to serial for debugging
 */
void printTaskStatus();

// =============================================================================
// TASK HANDLES (for external monitoring)
// =============================================================================

extern TaskHandle_t ui_task_handle;
extern TaskHandle_t i2c_task_handle;
extern TaskHandle_t network_task_handle;
extern TaskHandle_t system_task_handle;

// =============================================================================
// SYNCHRONIZATION PRIMITIVES
// =============================================================================

extern QueueHandle_t i2c_request_queue;
extern QueueHandle_t ui_update_queue;
extern SemaphoreHandle_t display_mutex;
extern SemaphoreHandle_t i2c_mutex;

} // namespace task_manager

#endif // TASK_MANAGER_H