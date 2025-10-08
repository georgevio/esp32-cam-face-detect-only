/******************************************************************************
 * @file    app_main.cpp
 * @author  George Violettas (george@example.com)
 * @brief   Main entry point for the ESP32 Face Detection Performance Testbed.
 * @version 1.0
 * @date    2025-08-15
 *
 * @copyright Copyright (c) 2025, George V. All rights reserved.
 *
 * This file contains the main application logic for an offline testbed designed
 * to evaluate the performance of face detection algorithms on the ESP32.
 *
 * The program performs the following key functions:
 *  - Initializes system-wide services like NVS and logging.
 *  - Sets up the FreeRTOS queues for inter-task communication.
 *  - Mounts the SD card and identifies the dataset to be processed.
 *  - Starts the two main processing tasks:
 *    1. `offline_processor`: Reads and pre-processes images from the SD card.
 *    2. `human_face_detection`: Runs AI inference on the pre-processed images.
 *  - Waits for all files to be processed and then triggers the final
 *    statistics logging, including performance summaries and CPU usage.
 *  - Enters an idle state upon completion.
 *
 ******************************************************************************/
 
#include "nvs_flash.h"
#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "freertos/queue.h"
#include "utils/camera_config.h"
#include <cstring>
#include <dirent.h>

#include "who_camera.h"

// app-level modules
#include "utils/config.h"
#include "img_process/sd_card_reader.h"
#include "offline_processor.h"
#include "stats_logger.h"
#include "shared_types.h"
#include "esp_heap_trace.h"

#if ENABLE_FACE_DETECTION
#include "who_human_face_detection.hpp"
#endif

heap_trace_record_t trace_record[HEAP_TRACE_NUM_RECORDS];

static QueueHandle_t xQueueAIFrame = NULL;

static const char* TAG = "MAIN  ";

/**
 * @brief Configures the system-wide logging levels for various components.
 *
 * This function sets the default log level and then adjusts the verbosity for
 * specific system and application components to reduce noise in the output.
 */
static void configure_system_logging() {
    esp_log_level_set("*", DEFAULT_SYSTEM_LOG_LEVEL);
    esp_log_level_set("cam_hal", ESP_LOG_ERROR); // annoyning cam_hal: EV-VSYNC-OVF
    esp_log_level_set("human_face_detection", ESP_LOG_WARN);
    esp_log_level_set("who_camera", ESP_LOG_WARN);
    esp_log_level_set("esp_netif_handlers", ESP_LOG_WARN);
    esp_log_level_set("ov2640", ESP_LOG_WARN);
    esp_log_level_set("esp32", ESP_LOG_WARN);
    esp_log_level_set("phy_init", ESP_LOG_WARN);
    esp_log_level_set("sccb-ng", ESP_LOG_WARN);
    esp_log_level_set("gpio", ESP_LOG_WARN);
    esp_log_level_set("esp_timer", ESP_LOG_WARN);
    esp_log_level_set("esp32 ll_cam", ESP_LOG_WARN);
    esp_log_level_set("camera", ESP_LOG_WARN);
    esp_log_level_set("main_task", ESP_LOG_WARN);
    esp_log_level_set("esp_psram", ESP_LOG_WARN);

    // User space applications (uppercase names)
    esp_log_level_set("MAIN  ", ESP_LOG_INFO);
    esp_log_level_set("SDCARD", ESP_LOG_INFO);
    esp_log_level_set("OFFLDR", ESP_LOG_INFO);
    esp_log_level_set("PNGDEC", ESP_LOG_INFO);
    esp_log_level_set("LODEPNG", ESP_LOG_WARN);
    esp_log_level_set("LOGGER", ESP_LOG_INFO);
}

/**
 * @brief Main entry point of the offline image processing program.
 *
 * This function initializes the system logging, mounts the SD card, and starts
 * the offline processing pipeline. It waits for all files to be processed
 * and then logs the final summary statistics and runtime information.
 *
 * @note This function does not return and enters an idle loop at the end.
 */
extern "C" void app_main() {
    configure_system_logging();
    ESP_LOGI(TAG, "🚀 ---- START APP_MAIN - LOCAL PROCESS ONLY ----- 🚀");

    // heap tracing for leaks
    heap_trace_init_standalone(trace_record, HEAP_TRACE_NUM_RECORDS);
    heap_trace_start(HEAP_TRACE_LEAKS);

    ESP_ERROR_CHECK(nvs_flash_init());

#if ENABLE_FACE_DETECTION == 1
    // Create queue used to pass frames from offline_processor -> AI
    xQueueAIFrame = xQueueCreate(FRAME_QUEUE_SIZE, sizeof(frame_meta_t*));
    if (!xQueueAIFrame) {
        ESP_LOGE(TAG, "Failed to create AI frame queue");
        return;
    }
    // Register AI processing (no output queue required for offline-only)
    register_human_face_detection(xQueueAIFrame, NULL, NULL, NULL);
#else
    ESP_LOGW(TAG, "Face detection is DISABLED.");
    xQueueAIFrame = NULL; 
#endif

    // Mount SD card and start offline processing
    if (sd_card_init() != ESP_OK) {
        ESP_LOGE(TAG, "SD card initialization failed! Exiting.");
        return;
    }

    // Count files and get dataset name 
    char dataset_name[64] = "Unknown_Dataset";
    int total_files = 0;
    DIR *dir = opendir(ACTIVE_PHOTO_DIR);
    if (dir) {
        struct dirent *entry;
        while ((entry = readdir(dir)) != NULL) {
            if (strstr(entry->d_name, ".txt") || strstr(entry->d_name, ".TXT")) {
                strncpy(dataset_name, entry->d_name, sizeof(dataset_name) - 1);
                dataset_name[sizeof(dataset_name) - 1] = '\0';
                char* ext = strstr(dataset_name, ".txt");
                if (ext) *ext = '\0';
            } else if (strstr(entry->d_name, ".png") || strstr(entry->d_name, ".PNG")) {
                total_files++;
            }
        }
        closedir(dir);
    }

    stats_logger_init(dataset_name, TEST_CONFIGS, NUM_TEST_CONFIGS);
    stats_logger_start_timer();

    offline_processor_start(xQueueAIFrame, total_files);

    /* Wait for offline processing to finish. offline_processor and AI tasks
     *decrement the shared atomic g_files_remaining when each file is done.
     */
    extern atomic_int g_files_remaining;

    ESP_LOGI(TAG, "Waiting offline processing to complete...");
    while (atomic_load(&g_files_remaining) > 0) {
        vTaskDelay(pdMS_TO_TICKS(200));
    }

    ESP_LOGI(TAG, "All files processed. Logging final stats...");
    stats_logger_log_summary(total_files);
    stats_logger_log_total_runtime();
    stats_logger_log_runtime_stats();

    ESP_LOGI(TAG, "Main completes. Entering idle state...");
    while (true) { vTaskDelay(pdMS_TO_TICKS(10000)); }
}