#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "freertos/queue.h"
#include <cstdint>
#include <cctype>
#include "esp_log.h"
#include "offline_processor.h"
#include "png_decoder.h"
#include "utils/config.h"
#include <dirent.h>
#include <string.h>
#include <inttypes.h>
#include <stdio.h>
#include <stdlib.h>
#include "esp_heap_caps.h"
#include "who_camera.h"
#include "shared_types.h"
#include "esp_timer.h"
#include "stats_logger.h"
#include "esp_heap_trace.h"
#include "esp_task_wdt.h"  // For watchdog timer. Enable in menuconfig.

#if ENABLE_FACE_DETECTION
#include "who_human_face_detection.hpp"
#endif

#define STB_IMAGE_RESIZE_IMPLEMENTATION
#include "img_process/stb_image_resize.h"

atomic_int g_files_remaining = 0;

static QueueHandle_t xQueueAIFrame_local = NULL;
static int g_total_files_to_process = 0;
static const char* TAG = "OF_PRC";

// Get trace_record buffer from app_main.cpp
extern heap_trace_record_t trace_record[];

#define TARGET_WIDTH  320
#define TARGET_HEIGHT 240

#define OPTIMIZED_BIG_ENDIAN_OUTPUT true
#define OPTIMIZED_BGR_COLOR_ORDER   true

/**
 * @brief Converts an RGB888 (24-bit) image buffer to RGB565 (16-bit).
 *
 * This utility function performs pixel format conversion. It includes optimizations
 * to output in big-endian format and to swap red and blue channels (BGR order),
 * which may be required by specific display drivers or AI models.
 *
 * @param rgb565_out Pointer to the output buffer for the RGB565 data.
 * @param rgb888_in Pointer to the input buffer with the RGB888 data.
 * @param num_pixels The total number of pixels to convert.
 * @param convert_to_big_endian If true, outputs in big-endian format (e.g., for some displays).
 * @param convert_to_bgr If true, swaps the R and B channels.
 */
static void convert_rgb888_to_rgb565(uint8_t *rgb565_out, const uint8_t *rgb888_in, size_t num_pixels,
                                     bool convert_to_big_endian, bool convert_to_bgr) {
    for (size_t i = 0; i < num_pixels; ++i) {
        uint8_t r = rgb888_in[i * 3 + 0];
        uint8_t g = rgb888_in[i * 3 + 1];
        uint8_t b = rgb888_in[i * 3 + 2];
        uint16_t rgb565_val;
        if (convert_to_bgr) {
            rgb565_val = ((b >> 3) << 11) | ((g >> 2) << 5) | (r >> 3);
        } else {
            rgb565_val = ((r >> 3) << 11) | ((g >> 2) << 5) | (b >> 3);
        }
        if (convert_to_big_endian) {
            rgb565_out[i * 2 + 0] = (uint8_t)(rgb565_val >> 8);
            rgb565_out[i * 2 + 1] = (uint8_t)(rgb565_val & 0xFF);
        } else {
            rgb565_out[i * 2 + 0] = (uint8_t)(rgb565_val & 0xFF);
            rgb565_out[i * 2 + 1] = (uint8_t)(rgb565_val >> 8);
        }
    }
}

/**
 * @brief The main task for processing images from the SD card.
 *
 * This FreeRTOS task is responsible for the first stage of the processing pipeline.
 * It iterates through all PNG files in the `ACTIVE_PHOTO_DIR`, performs the
 * following steps for each file:
 * 1. Decodes the PNG into an RGB888 buffer.
 * 2. Resizes the image to the target dimensions (320x240).
 * 3. Converts the image to RGB565 format.
 * 4. If face detection is enabled, it queues the prepared frame for the AI task.
 * 5. If disabled, it frees the resources and moves to the next file.
 */
static void sd_card_processing_task(void *arg)
{
    ESP_LOGD(TAG, "--- SD Card Process task init ---");
    if (xQueueAIFrame_local != NULL) {
        xQueueReset(xQueueAIFrame_local);
    }
    const char *photo_dir = ACTIVE_PHOTO_DIR;

    atomic_store(&g_files_remaining, g_total_files_to_process);

    if (g_total_files_to_process == 0) {
        ESP_LOGW(TAG, "📂 No PNG files in %s. Exiting task.", photo_dir);
        vTaskDelete(NULL);
        return;
    }

    DIR *dir = opendir(photo_dir);
    if (!dir) {
        ESP_LOGE(TAG, "Failed to re-open dir: %s.", photo_dir);
        vTaskDelete(NULL);
        return;
    }

    struct dirent *entry;
    while ((entry = readdir(dir)) != NULL) {
        if (!strstr(entry->d_name, ".png") && !strstr(entry->d_name, ".PNG")) {
            continue;
        }

        char vfs_path[512];
        snprintf(vfs_path, sizeof(vfs_path), "%s/%s", photo_dir, entry->d_name);
        ESP_LOGI(TAG, "📂 Processing %s", entry->d_name);

        int64_t start_time = esp_timer_get_time();
        frame_meta_t* meta = (frame_meta_t*)malloc(sizeof(frame_meta_t));
        if (!meta) {
            ESP_LOGE(TAG, "Failed to allocate memory for frame_meta_t");
            atomic_fetch_sub(&g_files_remaining, 1);
            continue;
        }
        strncpy(meta->file_name, entry->d_name, sizeof(meta->file_name) - 1);
        meta->file_name[sizeof(meta->file_name) - 1] = '\0';
        meta->start_time_us = start_time;

        uint32_t png_width = 0, png_height = 0;
        uint8_t *rgb888_buffer_psram = decode_png_to_rgb888(vfs_path, &png_width, &png_height);
        stats_logger_update_memory_usage(); // Update memory usage after decode. Prevent memory leaks.
        if (!rgb888_buffer_psram) {
            ESP_LOGE(TAG, "🖼️❌ PNG decoding failed for %s.", vfs_path);
            free(meta);
            atomic_fetch_sub(&g_files_remaining, 1);
            continue;
        }

        uint8_t *resized_rgb888_buffer = (uint8_t*)heap_caps_malloc(TARGET_WIDTH * TARGET_HEIGHT * 3, MALLOC_CAP_SPIRAM);
        stats_logger_update_memory_usage(); // Update memory usage after resize buffer alloc. Prevent memory leaks.
        if (!resized_rgb888_buffer) {
            ESP_LOGE(TAG, "🖼️❌ Failed to allocate resized RGB888 buffer for %s.", vfs_path);
            free(rgb888_buffer_psram);
            free(meta);
            atomic_fetch_sub(&g_files_remaining, 1);
            continue;
        }

        stbir_resize_uint8(rgb888_buffer_psram, png_width, png_height, 0,
                resized_rgb888_buffer, TARGET_WIDTH, TARGET_HEIGHT, 0, 3);
        free(rgb888_buffer_psram);

        camera_fb_t *fb = (camera_fb_t*)heap_caps_malloc(sizeof(camera_fb_t), 
                MALLOC_CAP_INTERNAL | MALLOC_CAP_DMA);
        
        if (xQueueAIFrame_local != NULL) { // Face detection is ENABLED
            if (!fb) {
                ESP_LOGE(TAG, "🖼️❌ Failed to allocate camera_fb_t for %s.", vfs_path);
                free(meta);
                atomic_fetch_sub(&g_files_remaining, 1);
            } else {
                fb->buf = (uint8_t*)heap_caps_malloc(TARGET_WIDTH * TARGET_HEIGHT * 2, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
                stats_logger_update_memory_usage(); // Update memory usage after final frame buffer alloc. Prevent memory leaks.
                if (!fb->buf) {
                    ESP_LOGE(TAG, "🖼️❌ Failed to allocate frame buffer data for %s.", vfs_path);
                    heap_caps_free(fb);
                    free(meta);
                    atomic_fetch_sub(&g_files_remaining, 1);
                } else {
                    fb->width = TARGET_WIDTH;
                    fb->height = TARGET_HEIGHT;
                    fb->format = PIXFORMAT_RGB565;
                    const char *num_str = entry->d_name;
                    while (*num_str && !isdigit((int)*num_str)) num_str++;
                    fb->timestamp.tv_sec = (uint32_t)atoi(num_str);
                    fb->timestamp.tv_usec = 0;

                    convert_rgb888_to_rgb565(fb->buf, resized_rgb888_buffer, (size_t)TARGET_WIDTH * TARGET_HEIGHT,
                                             OPTIMIZED_BIG_ENDIAN_OUTPUT, OPTIMIZED_BGR_COLOR_ORDER);
                    fb->len = (size_t)TARGET_WIDTH * TARGET_HEIGHT * 2;

                    meta->fb = fb;

                    if (xQueueSend(xQueueAIFrame_local, &meta, portMAX_DELAY) != pdPASS) {
                        ESP_LOGE(TAG, "➡️🧠 Failed to send %s to AI.", vfs_path);
                        heap_caps_free(fb->buf);
                        heap_caps_free(fb);
                        free(meta);
                        atomic_fetch_sub(&g_files_remaining, 1);
                    }
                }
            }
        } else { // Face detection is disabled (queue is NULL)
            if (fb) heap_caps_free(fb);
            if (meta) free(meta);
            atomic_fetch_sub(&g_files_remaining, 1); // Mark file as "processed"
            // Reset this task's watchdog timer, no queueing.
            esp_task_wdt_reset();
            // Prevent WDT timeout
            vTaskDelay(1);
        }

        // This buffer is now either in the queue or no longer needed.
        if (resized_rgb888_buffer) free(resized_rgb888_buffer);

        // Collect CPU stats for this file run
        stats_logger_print_cpu_usage();
    }
    closedir(dir);

    ESP_LOGI(TAG, "✅ All files queued. Waiting to complete processing...");

    int last_known_remaining = atomic_load(&g_files_remaining);
    while (last_known_remaining > 0) {
        vTaskDelay(pdMS_TO_TICKS(100)); 
        int current_remaining = atomic_load(&g_files_remaining);
        if (current_remaining < last_known_remaining) {
            ESP_LOGI(TAG, "⏳ Waiting %d files to process...", current_remaining);
            last_known_remaining = current_remaining;
        }
        esp_task_wdt_reset(); 
    }

    ESP_LOGD(TAG, "--- FINAL DIAGNOSTICS ----");

    esp_task_wdt_reset();
    
    // Detailed heap dump. BE CAREFUL, it creates watchdog timeouts.
    // COuld be more than 500 X 5 lines
    // heap_trace_stop();
    // ESP_LOGI(TAG, "--- HEAP TRACE DUMP (LEAKS) ----");
    // heap_trace_dump();

    TaskStatus_t tasks[20];
    UBaseType_t count = uxTaskGetSystemState(tasks, 20, NULL);
    ESP_LOGI(TAG, "--- STACK MEM USAGE (HIGH WATER MARKS) ---");
    for (int i = 0; i < count; ++i) {
        ESP_LOGI(TAG, "Task '%s': Stack High Water Mark: %lu bytes", tasks[i].pcTaskName, tasks[i].usStackHighWaterMark * sizeof(StackType_t));
    }
    
    ESP_LOGI(TAG, "--- Finished SD card task. Deleting. ---");
    esp_task_wdt_delete(NULL); 
    vTaskDelete(NULL);
}


/**
 * @brief Starts the offline image processing task.
 *
 * @param ai_queue_handle Handle to the queue for sending frames to the AI task.
 * @param total_files The total number of PNG files to be processed.
 */
void offline_processor_start(QueueHandle_t ai_queue_handle, int total_files) {
    xQueueAIFrame_local = ai_queue_handle;
    g_total_files_to_process = total_files;
    TaskHandle_t sd_card_task_handle = NULL;

#if PIPELINE_PARALLELISM
    ESP_LOGI(TAG, "🚀 Parallelism ON (Task pinned to Core 1).");
    xTaskCreatePinnedToCore(sd_card_processing_task,
                            "sd_card_task",
                            4096,
                            NULL,
                            5,
                            &sd_card_task_handle,
                            1);
#else
    ESP_LOGI(TAG, "🚀 Parallelism OFF.");
    xTaskCreate(sd_card_processing_task,
                "sd_card_task",
                4096,
                NULL,
                5,
                &sd_card_task_handle);
#endif //PIPELINE_PARALLELISM

    if (sd_card_task_handle != NULL) {
        esp_task_wdt_add(sd_card_task_handle);
    }
}