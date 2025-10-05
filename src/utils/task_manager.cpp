#include "task_manager.h"
#include "system_config.h"
#include "navigation.h"
#include "device_manager.h"
#include "i2c_manager.h"
#include "scanner.h"
#include "memory_manager.h"
#include "diagnostics.h"
#include "ui_manager.h"
#include "rtc_pcf85063.h"
#include "imu_clean.h"
#include "esp_heap_caps.h"
#include <lvgl.h>

namespace task_manager {

// =============================================================================
// GLOBAL STATE
// =============================================================================

// Task handles
TaskHandle_t ui_task_handle = nullptr;
TaskHandle_t i2c_task_handle = nullptr;
TaskHandle_t network_task_handle = nullptr;
TaskHandle_t system_task_handle = nullptr;

// Synchronization primitives
QueueHandle_t i2c_request_queue = nullptr;
QueueHandle_t ui_update_queue = nullptr;
SemaphoreHandle_t display_mutex = nullptr;
SemaphoreHandle_t i2c_mutex = nullptr;

// Task control
static bool tasks_running = false;
static bool task_enabled[4] = {true, true, false, true}; // UI, I2C, Network, System - Enable I2C for RTC reading

// Statistics
static SystemStats system_stats = {};

// Timing for legacy support
static uint32_t last_tick = 0;

// =============================================================================
// FORWARD DECLARATIONS
// =============================================================================

static void processI2CRequest(I2CRequest& request);
static void processUIUpdate(const UIUpdate& update);
static void queuePeriodicRTCRead();
static void queuePeriodicIMURead();
static void queueNetworkStatusUpdate();
static void updateMemoryStats();
static void updateStatusLabels();
static void checkTaskHealth();
static void rtcReadCallback(const I2CRequest& req);
static void imuReadCallback(const I2CRequest& req);

// =============================================================================
// TASK IMPLEMENTATIONS
// =============================================================================

/**
 * @brief UI Task - Handles LVGL processing and touch input
 * Runs on Core 1 with highest priority for responsiveness
 */
static void uiTask(void* parameter) {
    Serial.println("[TASK] UI Task started on Core 1");
    system_stats.ui_task.is_healthy = true;
    strcpy(system_stats.ui_task.status_message, "Running");

    TickType_t last_wake = xTaskGetTickCount();

    while (tasks_running && task_enabled[0]) {
        uint32_t loop_start = millis();
        system_stats.ui_task.loop_count++;

        // Update LVGL tick
        uint32_t now = millis();
        lv_tick_inc(now - last_tick);
        last_tick = now;

        // Process LVGL tasks (simplified - no mutex for debugging)
        if (device_manager::isLVGLUnlocked()) {
            lv_timer_handler();
        }

        // Process UI update queue
        UIUpdate update;
        while (xQueueReceive(ui_update_queue, &update, 0) == pdTRUE) {
            // Process UI updates from other tasks
            processUIUpdate(update);
            system_stats.ui_updates_queued++;
        }

        // Calculate task statistics
        uint32_t loop_end = millis();
        system_stats.ui_task.last_runtime_ms = loop_end - loop_start;
        system_stats.ui_task.stack_high_water = uxTaskGetStackHighWaterMark(nullptr);

        // Task delay for consistent timing
        vTaskDelayUntil(&last_wake, pdMS_TO_TICKS(TaskConfig::UI_UPDATE_MS));
    }

    Serial.println("[TASK] UI Task stopped");
    strcpy(system_stats.ui_task.status_message, "Stopped");
    vTaskDelete(nullptr);
}

/**
 * @brief I2C Task - Handles all I2C device communication
 * Runs on Core 0 with medium priority, processes queued requests
 */
static void i2cTask(void* parameter) {
    Serial.println("[TASK] I2C Task started on Core 0");
    system_stats.i2c_task.is_healthy = true;
    strcpy(system_stats.i2c_task.status_message, "Running");

    TickType_t last_wake = xTaskGetTickCount();

    while (tasks_running && task_enabled[1]) {
        uint32_t loop_start = millis();
        system_stats.i2c_task.loop_count++;

        // Process I2C request queue
        I2CRequest request;
        while (xQueueReceive(i2c_request_queue, &request, 0) == pdTRUE) {
            system_stats.total_i2c_requests++;

            // Take I2C mutex for exclusive access
            if (xSemaphoreTake(i2c_mutex, pdMS_TO_TICKS(50)) == pdTRUE) {
                processI2CRequest(request);
                xSemaphoreGive(i2c_mutex);
            } else {
                // Timeout - mark request as failed
                request.success = false;
                system_stats.failed_i2c_requests++;
            }

            // Notify requester if callback provided
            if (request.callback) {
                request.callback(request);
            }
        }

        // Automatic periodic I2C operations (disabled - now handled by system task)
        // static uint32_t last_rtc_read = 0;
        // static uint32_t last_imu_read = 0;

        // uint32_t now = millis();

        // // RTC read every 5 seconds
        // if (now - last_rtc_read >= system_config::timing::RTC_READ_INTERVAL_MS) {
        //     last_rtc_read = now;
        //     queuePeriodicRTCRead();
        // }

        // // IMU read every 100ms (for gyro screen)
        // if (now - last_imu_read >= 100) {
        //     last_imu_read = now;
        //     queuePeriodicIMURead();
        // }

        // Calculate task statistics
        uint32_t loop_end = millis();
        system_stats.i2c_task.last_runtime_ms = loop_end - loop_start;
        system_stats.i2c_task.stack_high_water = uxTaskGetStackHighWaterMark(nullptr);

        // Task delay
        vTaskDelayUntil(&last_wake, pdMS_TO_TICKS(TaskConfig::I2C_PROCESS_MS));
    }

    Serial.println("[TASK] I2C Task stopped");
    strcpy(system_stats.i2c_task.status_message, "Stopped");
    vTaskDelete(nullptr);
}

/**
 * @brief Network Task - Handles WiFi/BLE scanning
 * Runs on Core 0 with low priority, non-blocking operations
 */
static void networkTask(void* parameter) {
    Serial.println("[TASK] Network Task started on Core 0");
    system_stats.network_task.is_healthy = true;
    strcpy(system_stats.network_task.status_message, "Running");

    TickType_t last_wake = xTaskGetTickCount();

    while (tasks_running && task_enabled[2]) {
        uint32_t loop_start = millis();
        system_stats.network_task.loop_count++;

        // Update scanner (WiFi/BLE)
        scanner::update();

        // Queue UI updates for network status
        queueNetworkStatusUpdate();

        // Calculate task statistics
        uint32_t loop_end = millis();
        system_stats.network_task.last_runtime_ms = loop_end - loop_start;
        system_stats.network_task.stack_high_water = uxTaskGetStackHighWaterMark(nullptr);

        // Task delay (1 second intervals)
        vTaskDelayUntil(&last_wake, pdMS_TO_TICKS(TaskConfig::NETWORK_UPDATE_MS));
    }

    Serial.println("[TASK] Network Task stopped");
    strcpy(system_stats.network_task.status_message, "Stopped");
    vTaskDelete(nullptr);
}

/**
 * @brief System Task - Handles memory monitoring and diagnostics
 * Runs on Core 0 with low priority, background operations
 */
static void systemTask(void* parameter) {
    Serial.println("[TASK] System Task started on Core 0");
    system_stats.system_task.is_healthy = true;
    strcpy(system_stats.system_task.status_message, "Running");

    TickType_t last_wake = xTaskGetTickCount();

    while (tasks_running && task_enabled[3]) {
        uint32_t loop_start = millis();
        system_stats.system_task.loop_count++;

        // Process diagnostic commands
        diagnostics::processCommands();

        // Memory monitoring (re-enable memory manager safely)
        static uint32_t last_memory_check = 0;
        uint32_t now = millis();
        if (now - last_memory_check >= 30000) { // Every 30 seconds
            last_memory_check = now;
            updateMemoryStats();
        }

        // SD card status update
        static uint32_t last_sd_check = 0;
        if (now - last_sd_check >= 10000) { // Every 10 seconds
            last_sd_check = now;
            device_manager::updateSDStatus();
        }

        // System health monitoring
        checkTaskHealth();

        // Update status labels (replaces legacy timer1sCallback functionality)
        updateStatusLabels();

        // Calculate task statistics
        uint32_t loop_end = millis();
        system_stats.system_task.last_runtime_ms = loop_end - loop_start;
        system_stats.system_task.stack_high_water = uxTaskGetStackHighWaterMark(nullptr);

        // Task delay (5 second intervals)
        vTaskDelayUntil(&last_wake, pdMS_TO_TICKS(TaskConfig::SYSTEM_UPDATE_MS));
    }

    Serial.println("[TASK] System Task stopped");
    strcpy(system_stats.system_task.status_message, "Stopped");
    vTaskDelete(nullptr);
}

// =============================================================================
// HELPER FUNCTIONS
// =============================================================================

static void processI2CRequest(I2CRequest& request) {
    request.success = false;

    switch (request.operation) {
        case I2COperation::READ:
            if (request.device == I2CDeviceType::RTC) {
                i2c_manager::DeviceHandle rtc_dev = {0x51, "RTC"};
                request.success = i2c_manager::read(rtc_dev, request.reg_addr,
                                                   request.data, request.data_len);
            }
            else if (request.device == I2CDeviceType::IMU) {
                i2c_manager::DeviceHandle imu_dev = {request.device_addr, "IMU"};
                request.success = i2c_manager::read(imu_dev, request.reg_addr,
                                                   request.data, request.data_len);
            }
            // Add other device types as needed
            break;

        case I2COperation::WRITE:
            if (request.device == I2CDeviceType::EXIO) {
                i2c_manager::DeviceHandle exio_dev = {0x20, "EXIO"};
                request.success = i2c_manager::write(exio_dev, request.reg_addr,
                                                    request.data, request.data_len);
            }
            // Add other device types as needed
            break;

        case I2COperation::PING:
            {
                i2c_manager::DeviceHandle dev = {request.device_addr, "PING"};
                request.success = i2c_manager::ping(dev);
            }
            break;
    }

    if (!request.success) {
        system_stats.failed_i2c_requests++;
    }
}

static void processUIUpdate(const UIUpdate& update) {
    ui_manager::UIState& ui = ui_manager::getUIState();

    switch (update.type) {
        case UIUpdateType::STATUS_LABEL:
            // Simple clock mode - no status labels
            break;

        case UIUpdateType::SENSOR_DATA:
            // Simple clock mode - no sensor display
            break;

        case UIUpdateType::NETWORK_INFO:
            // Simple clock mode - no network info display
            break;

        case UIUpdateType::MEMORY_STATS:
            // Simple clock mode - no memory stats display
            break;
    }
}

static void queuePeriodicRTCRead() {
    // Create an I2C request for RTC time reading
    I2CRequest rtc_request;
    rtc_request.device = I2CDeviceType::RTC;
    rtc_request.operation = I2COperation::READ;
    rtc_request.device_addr = 0x51; // RTC address
    rtc_request.reg_addr = 0x04;    // Time register start address

    static uint8_t rtc_data[7];     // Store RTC time data
    rtc_request.data = rtc_data;
    rtc_request.data_len = 7;       // Read 7 bytes (time registers)
    rtc_request.timestamp = millis();
    rtc_request.requester_task = nullptr;
    rtc_request.callback = rtcReadCallback;

    // Queue the request
    if (!queueI2CRequest(rtc_request)) {
        Serial.println("[I2C] Failed to queue RTC read request");
    }
}

static void queuePeriodicIMURead() {
    // IMU disabled - simple clock has no gyro screen
    return;
}

static void queueNetworkStatusUpdate() {
    UIUpdate update;
    update.type = UIUpdateType::STATUS_LABEL;
    update.timestamp = millis();

    // WiFi status update
    int wifi_count = scanner::getWiFiCount();
    if (!scanner::isWiFiEnabled()) {
        strcpy(update.data, "WiFi: disabled");
    } else if (wifi_count >= 0) {
        snprintf(update.data, sizeof(update.data), "WiFi: %d", wifi_count);
    } else {
        strcpy(update.data, "WiFi: scanning...");
    }
    queueUIUpdate(update);

    // BLE status update
    int ble_count = scanner::getBLECount();
    if (!scanner::isBLEEnabled()) {
        strcpy(update.data, "Bluetooth: disabled");
    } else if (ble_count >= 0) {
        snprintf(update.data, sizeof(update.data), "Bluetooth: %d", ble_count);
    } else {
        strcpy(update.data, "Bluetooth: scanning...");
    }
    queueUIUpdate(update);
}

static void updateMemoryStats() {
    // Basic memory monitoring without full memory manager
    uint32_t heap_free = esp_get_free_heap_size();
    uint32_t psram_free = heap_caps_get_free_size(MALLOC_CAP_SPIRAM);

    system_stats.memory_usage_bytes = heap_free + psram_free;
}

static void checkTaskHealth() {
    // Check if all tasks are responding
    system_stats.tasks_running = tasks_running;
    system_stats.uptime_ms = millis();

    // Health checks can be expanded here
    // For now, just verify task handles are valid
    system_stats.ui_task.is_healthy = (ui_task_handle != nullptr);
    system_stats.i2c_task.is_healthy = (i2c_task_handle != nullptr);
    system_stats.network_task.is_healthy = (network_task_handle != nullptr);
    system_stats.system_task.is_healthy = (system_task_handle != nullptr);
}

static void rtcReadCallback(const I2CRequest& req) {
    if (req.success && req.data_len == 7) {
        // Parse RTC data and update UI
        UIUpdate update;
        update.type = UIUpdateType::STATUS_LABEL;
        update.timestamp = millis();

        // Basic RTC parsing (BCD format)
        uint8_t second = (req.data[0] & 0x7F);
        uint8_t minute = (req.data[1] & 0x7F);
        uint8_t hour = (req.data[2] & 0x3F);
        uint8_t day = (req.data[3] & 0x3F);
        uint8_t month = (req.data[5] & 0x1F);
        uint8_t year = req.data[6];

        // Convert BCD to decimal
        auto bcd_to_dec = [](uint8_t bcd) -> uint8_t {
            return (bcd >> 4) * 10 + (bcd & 0x0F);
        };

        second = bcd_to_dec(second);
        minute = bcd_to_dec(minute);
        hour = bcd_to_dec(hour);
        day = bcd_to_dec(day);
        month = bcd_to_dec(month);
        year = bcd_to_dec(year);

        snprintf(update.data, sizeof(update.data), "RTC: 20%02d-%02d-%02d %02d:%02d:%02d",
                 year, month, day, hour, minute, second);

        queueUIUpdate(update);
    } else {
        // RTC read failed
        UIUpdate update;
        update.type = UIUpdateType::STATUS_LABEL;
        update.timestamp = millis();
        strcpy(update.data, "RTC: error");
        queueUIUpdate(update);
    }
}

static void imuReadCallback(const I2CRequest& req) {
    if (req.success && req.data_len == 6) {
        // Parse IMU gyro data and update UI
        // Note: This is a simplified version - full IMU processing should use imu_clean.cpp
        int16_t gx = (int16_t)((req.data[1] << 8) | req.data[0]);
        int16_t gy = (int16_t)((req.data[3] << 8) | req.data[2]);
        int16_t gz = (int16_t)((req.data[5] << 8) | req.data[4]);

        // Convert to degrees per second (assuming ±500 dps range)
        const float scale = 500.0f / 32768.0f;
        float gx_dps = gx * scale;
        float gy_dps = gy * scale;
        float gz_dps = gz * scale;

        // Update UI labels via UI update queue
        UIUpdate update;
        update.type = UIUpdateType::SENSOR_DATA;
        update.timestamp = millis();

        snprintf(update.data, sizeof(update.data), "gx:%.1f gy:%.1f gz:%.1f",
                 gx_dps, gy_dps, gz_dps);

        queueUIUpdate(update);
    }
}

// =============================================================================
// PUBLIC API IMPLEMENTATION
// =============================================================================

bool init() {
    Serial.println("[TASK] Initializing Task Manager...");

    // Create synchronization primitives
    i2c_request_queue = xQueueCreate(TaskConfig::I2C_QUEUE_SIZE, sizeof(I2CRequest));
    ui_update_queue = xQueueCreate(TaskConfig::UI_QUEUE_SIZE, sizeof(UIUpdate));
    display_mutex = xSemaphoreCreateMutex();
    i2c_mutex = xSemaphoreCreateMutex();

    if (!i2c_request_queue || !ui_update_queue || !display_mutex || !i2c_mutex) {
        Serial.println("[TASK] Failed to create synchronization primitives");
        return false;
    }

    // Initialize statistics
    memset(&system_stats, 0, sizeof(system_stats));
    last_tick = millis();

    Serial.println("[TASK] Task Manager initialized successfully");
    return true;
}

bool startTasks() {
    if (tasks_running) {
        Serial.println("[TASK] Tasks already running");
        return true;
    }

    Serial.println("[TASK] Starting FreeRTOS tasks...");

    // Set flag before creating tasks to avoid race condition
    tasks_running = true;

    // Create UI Task (Core 1, Highest Priority)
    BaseType_t ui_result = xTaskCreatePinnedToCore(
        uiTask, "UI_Task", TaskConfig::UI_STACK_SIZE, nullptr,
        TaskConfig::UI_PRIORITY, &ui_task_handle, TaskConfig::UI_CORE
    );

    // Create I2C Task (Core 0, Medium Priority)
    BaseType_t i2c_result = xTaskCreatePinnedToCore(
        i2cTask, "I2C_Task", TaskConfig::I2C_STACK_SIZE, nullptr,
        TaskConfig::I2C_PRIORITY, &i2c_task_handle, TaskConfig::OTHER_CORE
    );

    // Create Network Task (Core 0, Low Priority)
    BaseType_t net_result = xTaskCreatePinnedToCore(
        networkTask, "NET_Task", TaskConfig::NETWORK_STACK_SIZE, nullptr,
        TaskConfig::NETWORK_PRIORITY, &network_task_handle, TaskConfig::OTHER_CORE
    );

    // Create System Task (Core 0, Low Priority)
    BaseType_t sys_result = xTaskCreatePinnedToCore(
        systemTask, "SYS_Task", TaskConfig::SYSTEM_STACK_SIZE, nullptr,
        TaskConfig::SYSTEM_PRIORITY, &system_task_handle, TaskConfig::OTHER_CORE
    );

    if (ui_result != pdPASS || i2c_result != pdPASS ||
        net_result != pdPASS || sys_result != pdPASS) {
        Serial.println("[TASK] Failed to create one or more tasks");
        stopTasks();
        return false;
    }

    Serial.println("[TASK] All tasks started successfully");
    return true;
}

void stopTasks() {
    if (!tasks_running) {
        return;
    }

    Serial.println("[TASK] Stopping all tasks...");
    tasks_running = false;

    // Give tasks time to clean up
    vTaskDelay(pdMS_TO_TICKS(100));

    // Delete task handles if they exist
    if (ui_task_handle) { vTaskDelete(ui_task_handle); ui_task_handle = nullptr; }
    if (i2c_task_handle) { vTaskDelete(i2c_task_handle); i2c_task_handle = nullptr; }
    if (network_task_handle) { vTaskDelete(network_task_handle); network_task_handle = nullptr; }
    if (system_task_handle) { vTaskDelete(system_task_handle); system_task_handle = nullptr; }

    Serial.println("[TASK] All tasks stopped");
}

bool isTaskModeActive() {
    return tasks_running;
}

bool queueI2CRequest(const I2CRequest& req) {
    if (!i2c_request_queue) return false;
    return xQueueSend(i2c_request_queue, &req, pdMS_TO_TICKS(10)) == pdTRUE;
}

bool queueUIUpdate(const UIUpdate& update) {
    if (!ui_update_queue) return false;
    return xQueueSend(ui_update_queue, &update, pdMS_TO_TICKS(5)) == pdTRUE;
}

SystemStats getSystemStats() {
    return system_stats;
}

void setTasksEnabled(bool ui_enabled, bool i2c_enabled, bool network_enabled, bool system_enabled) {
    task_enabled[0] = ui_enabled;
    task_enabled[1] = i2c_enabled;
    task_enabled[2] = network_enabled;
    task_enabled[3] = system_enabled;

    Serial.printf("[TASK] Task enables: UI=%d I2C=%d NET=%d SYS=%d\n",
                  ui_enabled, i2c_enabled, network_enabled, system_enabled);
}

void printTaskStatus() {
    Serial.println("==== Task Manager Status ====");
    Serial.printf("Tasks Running: %s\n", tasks_running ? "YES" : "NO");
    Serial.printf("UI Task:  loops=%lu runtime=%lums stack=%lu health=%s\n",
                  system_stats.ui_task.loop_count, system_stats.ui_task.last_runtime_ms,
                  system_stats.ui_task.stack_high_water,
                  system_stats.ui_task.is_healthy ? "OK" : "FAIL");
    Serial.printf("I2C Task: loops=%lu runtime=%lums stack=%lu health=%s\n",
                  system_stats.i2c_task.loop_count, system_stats.i2c_task.last_runtime_ms,
                  system_stats.i2c_task.stack_high_water,
                  system_stats.i2c_task.is_healthy ? "OK" : "FAIL");
    Serial.printf("NET Task: loops=%lu runtime=%lums stack=%lu health=%s\n",
                  system_stats.network_task.loop_count, system_stats.network_task.last_runtime_ms,
                  system_stats.network_task.stack_high_water,
                  system_stats.network_task.is_healthy ? "OK" : "FAIL");
    Serial.printf("SYS Task: loops=%lu runtime=%lums stack=%lu health=%s\n",
                  system_stats.system_task.loop_count, system_stats.system_task.last_runtime_ms,
                  system_stats.system_task.stack_high_water,
                  system_stats.system_task.is_healthy ? "OK" : "FAIL");
    Serial.printf("I2C Requests: total=%lu failed=%lu\n",
                  system_stats.total_i2c_requests, system_stats.failed_i2c_requests);
    Serial.printf("Uptime: %lums\n", system_stats.uptime_ms);
    Serial.println("==============================");
}

/**
 * @brief Update status labels (replaces legacy timer1sCallback)
 * Called every 5 seconds by System Task to update UI status information
 */
static void updateStatusLabels() {
    // Simple clock mode - no status labels to update
    // Clock only shows time via navigation::clockTimerCallback()
}

} // namespace task_manager