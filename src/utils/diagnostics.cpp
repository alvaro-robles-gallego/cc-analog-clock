#include "diagnostics.h"
#include "system_config.h"
#include "scanner.h"
#include "ui_manager.h"
#include "memory_manager.h"
#include "task_manager.h"
#include "wifi_manager.h"
#include <Arduino.h>

namespace diagnostics {

// Global state
static Config g_config;
static DiagState g_diag_state;

DiagState& getDiagState() {
    return g_diag_state;
}

bool init(const Config& config) {
    g_config = config;

    // Initialize diagnostic state
    g_diag_state.lvgl_freeze = false;
    g_diag_state.lvgl_freeze_until_ms = 0;
    g_diag_state.cmd_length = 0;

    Serial.println("[DIAGNOSTICS] Initialized successfully");
    Serial.println("Type 'help' for available commands");

    return true;
}

void processCommands() {
    // Non-blocking serial command processing
    while (Serial.available() > 0) {
        char c = (char)Serial.read();
        if (c == '\r') continue;

        if (c == '\n') {
            g_diag_state.cmd_buffer[g_diag_state.cmd_length] = '\0';
            if (g_diag_state.cmd_length > 0) {
                parseCommand(g_diag_state.cmd_buffer);
            }
            g_diag_state.cmd_length = 0; // Reset buffer
        } else if (g_diag_state.cmd_length < sizeof(g_diag_state.cmd_buffer) - 1) {
            g_diag_state.cmd_buffer[g_diag_state.cmd_length++] = c;
        } else {
            // Overflow: reset buffer
            g_diag_state.cmd_length = 0;
        }
    }

    // Update LVGL freeze state
    updateLVGLFreezeState();
}

void parseCommand(const char* command) {
    // Skip leading whitespace
    const char* p = command;
    while (*p == ' ') p++;

    if (strncmp(p, "help", 4) == 0) {
        handleHelpCommand();
    } else if (strncmp(p, "diag", 4) == 0) {
        handleDiagCommand(p + 4);
    } else if (strncmp(p, "memory", 6) == 0) {
        handleMemoryCommand(p + 6);
    } else if (strncmp(p, "mem", 3) == 0) {
        handleMemoryCommand(p + 3);
    } else if (strncmp(p, "config", 6) == 0) {
        handleConfigCommand(p + 6);
    } else if (strncmp(p, "task", 4) == 0) {
        handleTaskCommand(p + 4);
    } else if (strncmp(p, "wifi", 4) == 0) {
        handleWiFiCommand(p + 4);
    } else {
        Serial.printf("Unknown command: %s\n", command);
        Serial.println("Type 'help' for available commands");
    }
}

void handleHelpCommand() {
    printAvailableCommands();
}

void handleDiagCommand(const char* args) {
    // Skip whitespace
    while (*args == ' ') args++;

    if (strncmp(args, "wifi", 4) == 0) {
        args += 4;
        while (*args == ' ') args++;
        bool on = (strncmp(args, "on", 2) == 0);
        bool off = (strncmp(args, "off", 3) == 0);
        if (on || off) {
            handleWiFiToggle(on);
        } else {
            Serial.println("Usage: diag wifi on|off");
        }
    } else if (strncmp(args, "ble", 3) == 0) {
        args += 3;
        while (*args == ' ') args++;
        bool on = (strncmp(args, "on", 2) == 0);
        bool off = (strncmp(args, "off", 3) == 0);
        if (on || off) {
            handleBLEToggle(on);
        } else {
            Serial.println("Usage: diag ble on|off");
        }
    } else if (strncmp(args, "freeze", 6) == 0 || strncmp(args, "lvgl_freeze", 11) == 0) {
        // Skip past the command name
        if (args[0] == 'f') args += 6; else args += 11;
        while (*args == ' ') args++;
        bool on = (strncmp(args, "on", 2) == 0);
        bool off = (strncmp(args, "off", 3) == 0);
        if (on || off) {
            handleLVGLFreezeToggle(on);
        } else {
            Serial.println("Usage: diag freeze on|off  or  diag lvgl_freeze on|off");
        }
    } else {
        Serial.println("Unknown diagnostic command");
        printAvailableCommands();
    }
}

void handleWiFiCommand(const char* args) {
    // Skip whitespace
    while (*args == ' ') args++;

    if (strncmp(args, "status", 6) == 0) {
        wifi_manager::printStatus();
    } else if (strncmp(args, "disconnect", 10) == 0) {
        if (wifi_manager::disconnect(false)) {
            Serial.println("[WIFI] Disconnected (credentials preserved)");
        } else {
            Serial.println("[WIFI] Failed to disconnect");
        }
    } else if (strncmp(args, "forget", 6) == 0) {
        if (wifi_manager::disconnect(true)) {
            Serial.println("[WIFI] Disconnected and credentials cleared");
        } else {
            Serial.println("[WIFI] Failed to disconnect");
        }
    } else {
        Serial.println("WiFi commands:");
        Serial.println("  wifi status      - Show connection status");
        Serial.println("  wifi disconnect  - Disconnect (keep credentials)");
        Serial.println("  wifi forget      - Disconnect and forget network");
    }
}

void handleWiFiToggle(bool enable) {
    scanner::setWiFiEnabled(enable);
    Serial.printf("[DIAG] WiFi scanning %s\n", enable ? "enabled" : "disabled");
}

void handleBLEToggle(bool enable) {
    scanner::setBLEEnabled(enable);
    Serial.printf("[DIAG] BLE scanning %s\n", enable ? "enabled" : "disabled");
}

void handleLVGLFreezeToggle(bool enable) {
    if (enable) {
        g_diag_state.lvgl_freeze = true;
        g_diag_state.lvgl_freeze_until_ms = millis() + g_config.freeze_duration_ms;
        Serial.printf("[DIAG] LVGL freeze enabled for %u ms\n", (unsigned)g_config.freeze_duration_ms);
    } else {
        g_diag_state.lvgl_freeze = false;
        g_diag_state.lvgl_freeze_until_ms = 0;
        Serial.println("[DIAG] LVGL freeze disabled");
    }
}

bool shouldSkipLVGLFlush() {
    if (g_diag_state.lvgl_freeze) {
        uint32_t now = millis();
        if (now <= g_diag_state.lvgl_freeze_until_ms) {
            return true; // Skip flush during freeze window
        } else {
            // Freeze window expired; clear flag
            g_diag_state.lvgl_freeze = false;
            return false;
        }
    }
    return false;
}

void updateLVGLFreezeState() {
    if (g_diag_state.lvgl_freeze) {
        uint32_t now = millis();
        if (now > g_diag_state.lvgl_freeze_until_ms) {
            g_diag_state.lvgl_freeze = false;
        }
    }
}

void handleMemoryCommand(const char* args) {
    // Skip whitespace
    while (*args == ' ') args++;

    if (strncmp(args, "stats", 5) == 0) {
        memory_manager::logCurrentStats();
    } else if (strncmp(args, "info", 4) == 0) {
        memory_manager::logMemoryInfo();
    } else if (strncmp(args, "report", 6) == 0) {
        memory_manager::generateMemoryReport();
    } else if (strncmp(args, "pools", 5) == 0) {
        memory_manager::pools::logPoolStats();
        Serial.println("[MEMORY] Phase 2: Static memory pools active (crash-safe)");
    } else if (strncmp(args, "cleanup", 7) == 0) {
        args += 7;
        while (*args == ' ') args++;
        if (strncmp(args, "lvgl", 4) == 0) {
            memory_manager::cleanup::cleanupLVGLObjects();
            Serial.println("[MEMORY] LVGL cleanup completed");
        } else if (strlen(args) == 0) {
            // Default cleanup - LVGL only (no test screens to clean)
            memory_manager::cleanup::cleanupLVGLObjects();
            Serial.println("[MEMORY] Full cleanup completed");
        } else {
            Serial.println("Usage: memory cleanup [lvgl]");
        }
    } else if (strncmp(args, "integrity", 9) == 0) {
        bool ok = memory_manager::checkHeapIntegrity();
        Serial.printf("[MEMORY] Heap integrity check: %s\n", ok ? "PASS" : "FAIL");
    } else if (strncmp(args, "leak", 4) == 0) {
        args += 4;
        while (*args == ' ') args++;
        if (strncmp(args, "start", 5) == 0) {
            memory_manager::cleanup::startLeakDetection();
        } else if (strncmp(args, "stop", 4) == 0) {
            memory_manager::cleanup::stopLeakDetection();
        } else if (strncmp(args, "report", 6) == 0) {
            memory_manager::cleanup::reportLeaks();
        } else {
            Serial.println("Usage: memory leak start|stop|report");
        }
    } else if (strncmp(args, "stress", 6) == 0) {
        Serial.println("[MEMORY] Phase 2: Memory stress test with static pools");

        memory_manager::logCurrentStats();
        memory_manager::pools::logPoolStats();

        // Test 1: Pool allocation cycling
        Serial.println("[MEMORY] Test 1: Pool allocation cycling");
        void* small_ptrs[4]; // Test 4 allocations
        void* string_ptrs[2]; // Test 2 string allocations

        for (int cycle = 0; cycle < 3; cycle++) {
            Serial.printf("  Cycle %d: Allocating from pools...\n", cycle + 1);

            // Allocate from small pool
            for (int i = 0; i < 4; i++) {
                small_ptrs[i] = memory_manager::pools::allocSmall(100);
            }

            // Allocate from string pool
            for (int i = 0; i < 2; i++) {
                string_ptrs[i] = memory_manager::pools::allocString(64);
            }

            memory_manager::pools::logPoolStats();

            // Free all allocations
            for (int i = 0; i < 4; i++) {
                memory_manager::pools::freeSmall(small_ptrs[i]);
            }
            for (int i = 0; i < 2; i++) {
                memory_manager::pools::freeString(string_ptrs[i]);
            }

            Serial.printf("  Cycle %d: Freed all pool allocations\n", cycle + 1);
        }

        // Test 2: LVGL memory cycling (clock screen only, no test screens)
        Serial.println("[MEMORY] Test 2: LVGL memory test");
        for (int i = 0; i < 3; i++) {
            memory_manager::updateStats();
            Serial.printf("  Cycle %d: heap=%u, psram=%u\n", i+1,
                          memory_manager::getFreeHeap(), memory_manager::getFreePSRAM());
        }

        // Final check
        bool integrity_ok = memory_manager::checkHeapIntegrity();
        memory_manager::logCurrentStats();
        memory_manager::pools::logPoolStats();
        Serial.printf("[MEMORY] Stress test completed. Integrity: %s\n",
                      integrity_ok ? "PASS" : "FAIL");

    } else if (strlen(args) == 0) {
        // Default to stats if no args
        memory_manager::logCurrentStats();
    } else {
        Serial.println("Unknown memory command");
        Serial.println("Available memory commands (Phase 2 - Static Memory Pools):");
        Serial.println("  memory stats         - Show current memory statistics");
        Serial.println("  memory info          - Show memory layout information");
        Serial.println("  memory report        - Generate memory report");
        Serial.println("  memory pools         - Show static pool usage");
        Serial.println("  memory integrity     - Check heap integrity");
        Serial.println("  memory stress        - Run memory stress test with pools");
        Serial.println("  memory cleanup screens - Clean up UI screens");
        Serial.println("  memory leak start/stop/report - Leak detection");
        Serial.println("Note: Static memory pools active (crash-safe)");
    }
}

void handleConfigCommand(const char* args) {
    // Skip whitespace
    while (*args == ' ') args++;

    if (strncmp(args, "show", 4) == 0) {
        showCurrentConfiguration();
    } else if (strncmp(args, "set", 3) == 0) {
        args += 3;
        while (*args == ' ') args++;
        handleConfigSet(args);
    } else if (strncmp(args, "timing", 6) == 0) {
        showTimingConfiguration();
    } else if (strncmp(args, "display", 7) == 0) {
        showDisplayConfiguration();
    } else if (strncmp(args, "pins", 4) == 0) {
        showPinConfiguration();
    } else if (strlen(args) == 0) {
        showCurrentConfiguration();
    } else {
        Serial.println("Unknown config command");
        Serial.println("Available config commands:");
        Serial.println("  config show          - Show all configuration values");
        Serial.println("  config display       - Show display configuration");
        Serial.println("  config timing        - Show timing configuration");
        Serial.println("  config pins          - Show pin configuration");
        Serial.println("  config set <param> <value> - Set configuration parameter");
        Serial.println("");
        Serial.println("Settable parameters:");
        Serial.println("  wifi_interval <ms>   - WiFi scan interval");
        Serial.println("  ble_interval <ms>    - BLE scan interval");
        Serial.println("  rtc_interval <ms>    - RTC read interval");
        Serial.println("  brightness <0-100>   - Display brightness");
    }
}

void showCurrentConfiguration() {
    Serial.println("==== System Configuration ====");

    // Hardware identification
    Serial.printf("Hardware:        %s\n", system_config::HARDWARE_NAME);
    Serial.printf("Description:     %s\n", system_config::HARDWARE_DESCRIPTION);

    showDisplayConfiguration();
    showTimingConfiguration();
    showPinConfiguration();

    Serial.println("===============================");
}

void showDisplayConfiguration() {
    Serial.println("---- Display Configuration ----");
    Serial.printf("Screen Size:     %dx%d\n",
                  system_config::display::SCREEN_WIDTH,
                  system_config::display::SCREEN_HEIGHT);
    Serial.printf("Pixel Clock:     %d Hz\n", system_config::display::PCLK_HZ);
    Serial.printf("Buffer Lines:    %d\n", system_config::display::BUFFER_LINES);
    Serial.printf("Header Height:   %d px\n", system_config::ui::HEADER_HEIGHT);
    Serial.printf("Safe Margin:     %d px\n", system_config::ui::SAFE_MARGIN);
    Serial.printf("PWM Frequency:   %d Hz\n", system_config::backlight::PWM_FREQ_HZ);
}

void showTimingConfiguration() {
    Serial.println("---- Timing Configuration ----");
    Serial.printf("WiFi Scan:       %d ms\n", system_config::timing::WIFI_SCAN_INTERVAL_MS);
    Serial.printf("BLE Scan:        %d ms\n", system_config::timing::BLE_SCAN_INTERVAL_MS);
    Serial.printf("BLE Duration:    %d ms\n", system_config::timing::BLE_SCAN_DURATION_MS);
    Serial.printf("RTC Read:        %d ms\n", system_config::timing::RTC_READ_INTERVAL_MS);
    Serial.printf("IMU Update:      %d ms\n", system_config::timing::IMU_UPDATE_INTERVAL_MS);
    Serial.printf("Memory Check:    %d ms\n", system_config::timing::MEMORY_CHECK_INTERVAL_MS);
    Serial.printf("Health Check:    %d ms\n", system_config::timing::HEALTH_CHECK_INTERVAL_MS);
}

void showPinConfiguration() {
    Serial.println("---- Pin Configuration ----");
    Serial.printf("LED:             %d\n", system_config::pins::LED);
    Serial.printf("I2C SDA:         %d\n", system_config::pins::I2C_SDA);
    Serial.printf("I2C SCL:         %d\n", system_config::pins::I2C_SCL);
    Serial.printf("LCD Backlight:   %d\n", system_config::pins::LCD_BL);
    Serial.printf("LCD PCLK:        %d\n", system_config::pins::LCD_PCLK);
    Serial.printf("LCD DE:          %d\n", system_config::pins::LCD_DE);
    Serial.printf("LCD VSYNC:       %d\n", system_config::pins::LCD_VSYNC);
    Serial.printf("LCD HSYNC:       %d\n", system_config::pins::LCD_HSYNC);
    Serial.printf("GPS TX:          %d\n", system_config::pins::GPS_TX);
    Serial.printf("GPS RX:          %d\n", system_config::pins::GPS_RX);
}

void handleConfigSet(const char* args) {
    Serial.println("[CONFIG] Runtime configuration changes not implemented yet");
    Serial.println("[CONFIG] Configuration values are compile-time constants");
    Serial.println("[CONFIG] To change values, modify system_config.h and recompile");
    Serial.println("");
    Serial.println("Future enhancement: Save configuration to SD card for runtime changes");
}

void printAvailableCommands() {
    Serial.println("Available commands:");
    Serial.println("  help                 - Show this help");
    Serial.println("  diag wifi on|off     - Enable/disable WiFi scanning");
    Serial.println("  diag ble on|off      - Enable/disable Bluetooth scanning");
    Serial.println("  diag freeze on|off   - Freeze/unfreeze LVGL display");
    Serial.println("  wifi status          - Show WiFi connection status");
    Serial.println("  wifi disconnect      - Disconnect from WiFi");
    Serial.println("  wifi forget          - Disconnect and forget saved credentials");
    Serial.println("  task status          - Show FreeRTOS task status and health");
    Serial.println("  task stats           - Show task performance statistics");
    Serial.println("  task enable/disable  - Switch between task and loop mode");
    Serial.println("  memory [stats]       - Show memory statistics (currently disabled)");
    Serial.println("  memory info          - Show memory layout info");
    Serial.println("  memory report        - Generate memory report");
    Serial.println("  memory pools         - Show static pool usage");
    Serial.println("  memory cleanup       - Force cleanup");
    Serial.println("  memory integrity     - Check heap integrity");
    Serial.println("  memory leak <cmd>    - Leak detection commands");
    Serial.println("  config show          - Show current configuration values");
    Serial.println("  config set <param> <value> - Set configuration parameter");
}

void handleTaskCommand(const char* args) {
    // Skip whitespace
    while (*args == ' ') args++;

    if (strncmp(args, "status", 6) == 0) {
        if (task_manager::isTaskModeActive()) {
            Serial.println("==== FreeRTOS Task Status ====");
            task_manager::printTaskStatus();
        } else {
            Serial.println("[TASK] Tasks not active - running in legacy loop mode");
            Serial.println("Use 'task enable' to switch to task mode");
        }
    } else if (strncmp(args, "stats", 5) == 0) {
        if (task_manager::isTaskModeActive()) {
            task_manager::SystemStats stats = task_manager::getSystemStats();
            Serial.println("==== Task Statistics ====");
            Serial.printf("System Uptime: %lu ms\n", stats.uptime_ms);
            Serial.printf("I2C Requests: %lu total, %lu failed (%.1f%% success)\n",
                         stats.total_i2c_requests, stats.failed_i2c_requests,
                         stats.total_i2c_requests > 0 ?
                         100.0f * (stats.total_i2c_requests - stats.failed_i2c_requests) / stats.total_i2c_requests : 0.0f);
            Serial.printf("UI Updates Queued: %lu\n", stats.ui_updates_queued);
            Serial.printf("Memory Usage: %lu bytes\n", stats.memory_usage_bytes);
            Serial.println("========================");
        } else {
            Serial.println("[TASK] Tasks not active - no statistics available");
        }
    } else if (strncmp(args, "enable", 6) == 0) {
        if (task_manager::isTaskModeActive()) {
            Serial.println("[TASK] Tasks already active");
        } else {
            Serial.println("[TASK] Attempting to start FreeRTOS tasks...");
            if (task_manager::init() && task_manager::startTasks()) {
                Serial.println("[TASK] FreeRTOS tasks started successfully");
            } else {
                Serial.println("[TASK] Failed to start tasks");
            }
        }
    } else if (strncmp(args, "disable", 7) == 0) {
        if (task_manager::isTaskModeActive()) {
            Serial.println("[TASK] Stopping FreeRTOS tasks...");
            task_manager::stopTasks();
            Serial.println("[TASK] Tasks stopped - switched to legacy loop mode");
        } else {
            Serial.println("[TASK] Tasks already disabled");
        }
    } else if (strncmp(args, "control", 7) == 0) {
        args += 7;
        while (*args == ' ') args++;

        // Parse task enable/disable flags: ui i2c net sys
        // Example: task control 1 1 0 1 (enable ui, i2c, sys; disable net)
        if (strlen(args) >= 7) { // At least "1 1 1 1"
            bool ui = (args[0] == '1');
            bool i2c = (args[2] == '1');
            bool net = (args[4] == '1');
            bool sys = (args[6] == '1');

            task_manager::setTasksEnabled(ui, i2c, net, sys);
            Serial.printf("[TASK] Task control: UI=%s I2C=%s NET=%s SYS=%s\n",
                         ui ? "ON" : "OFF", i2c ? "ON" : "OFF",
                         net ? "ON" : "OFF", sys ? "ON" : "OFF");
        } else {
            Serial.println("Usage: task control <ui> <i2c> <net> <sys>");
            Serial.println("Example: task control 1 1 0 1  (enable ui,i2c,sys; disable net)");
        }
    } else {
        Serial.println("Available task commands:");
        Serial.println("  task status     - Show task status and health");
        Serial.println("  task stats      - Show task statistics");
        Serial.println("  task enable     - Start FreeRTOS tasks");
        Serial.println("  task disable    - Stop tasks, use legacy loop");
        Serial.println("  task control <ui> <i2c> <net> <sys> - Enable/disable individual tasks (1/0)");
    }
}

} // namespace diagnostics