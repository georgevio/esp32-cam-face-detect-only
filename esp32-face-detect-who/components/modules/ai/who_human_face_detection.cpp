/************************************************************************
 * 
 * NOTICE: THIS FILE HAS BEEN MODIFIED FROM THE ORIGINAL ESP-WHO VERSION    
 * 
 * Last modified by: George, August 8, 2025                                 
 *                                                                          
 * This file has been heavily altered for performance and time measuring, 
 * and detailed logging.                    
 * 
 * Some Key Modifications:                                                  
 * - `task_process_handler` altered for memory leaks and to only send     
 * frames where faces are detected.                                     
 * - Detector instantiation moved inside the `while` loop to 
 * prevent memory issues.                                     *
 * - Core Pinning : Task  uses the `PIPELINE_PARALLELISM` in config.h 
 * to switch between multi-core and  single-core  for performance testing 
 * (in logs and in terminal LOGI).
 * - Two-Stage Detection: Optional (`TWO_STAGE_ON` in config.h) for 
 * testing accuracy. Seems to bring far better results.                   
 * - Image Quality Metrics: Function `calculate_image_quality` has        
 * been added to assess brightness and contrast of input images.                                 
 * - A  heap check (`heap_caps_check_integrity`)                      
 * is done after each image to   memory leanks and corruption.          
 * - The task is using `vTaskDelay(1)` and uses                              
 * `esp_task_wdt_reset()` to prevent watchdog timeouts under                 
 * heavy loads (wdt error messages in terminal for heavy face detection).    
 * 
 ************************************************************************/

#include "esp_log.h"
#include "esp_camera.h"
#include "dl_image.hpp"
#include "who_human_face_detection.hpp"
#include "human_face_detect_msr01.hpp"
#include "human_face_detect_mnp01.hpp"
#include <stdio.h>
#include <list>
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include <vector>
#include <cmath> // For sqrt
#include "esp_heap_caps.h"
#include "stats_logger.h"
#include "shared_types.h"
#include "esp_timer.h"
#include "offline_processor.h" // global counter of remaining files. waits before print results
#include "esp_task_wdt.h"      // watchdog timer reset. May need menuconfig alterations

#define TWO_STAGE_ON 1
static const char* TAG = "AI_DET";

QueueHandle_t xQueueFrameI = NULL;
QueueHandle_t xQueueEvent = NULL;
QueueHandle_t xQueueFrameO = NULL;
static QueueHandle_t xQueueResult = NULL;
static bool gEvent = true;

// calculate image quality metrics
/**
 * @brief Calculates basic image quality metrics (brightness and contrast).
 *
 * This function computes the average brightness of the image and the contrast,
 * defined as the standard deviation of the pixel brightness values.
 *
 * @param frame Pointer to the camera frame buffer (must be in RGB565 format).
 * @param avg_brightness Pointer to a float to store the calculated average brightness.
 * @param contrast Pointer to a float to store the calculated contrast.
 */
static void calculate_image_quality(camera_fb_t* frame, float* avg_brightness, float* contrast) {
    if (!frame || !frame->buf) return;

    size_t num_pixels = frame->width * frame->height;
    uint16_t* p_buf = (uint16_t*)frame->buf;
    
    double sum_brightness = 0;
    for (size_t i = 0; i < num_pixels; ++i) {
        uint16_t pixel = p_buf[i];
        uint8_t r = (pixel >> 11) & 0x1F;
        uint8_t g = (pixel >> 5) & 0x3F;
        uint8_t b = pixel & 0x1F;
        sum_brightness += (r * 0.299 * (255.0/31.0)) + (g * 0.587 * (255.0/63.0)) + (b * 0.114 * (255.0/31.0));
    }
    *avg_brightness = (float)(sum_brightness / num_pixels);

    double sum_sq_diff = 0;
    for (size_t i = 0; i < num_pixels; ++i) {
        uint16_t pixel = p_buf[i];
        uint8_t r = (pixel >> 11) & 0x1F;
        uint8_t g = (pixel >> 5) & 0x3F;
        uint8_t b = pixel & 0x1F;
        float brightness = (r * 0.299 * (255.0/31.0)) + (g * 0.587 * (255.0/63.0)) + (b * 0.114 * (255.0/31.0));
        sum_sq_diff += (brightness - *avg_brightness) * (brightness - *avg_brightness);
    }
    *contrast = (float)sqrt(sum_sq_diff / num_pixels);
}

/**
 * @brief The main task for AI face detection processing.
 *
 * This FreeRTOS task forms the second stage of the pipeline. It continuously
 * waits for image frames from `xQueueFrameI`. For each frame, it performs:
 * 1. Instantiates the face detection model(s).
 * 2. Calculates image quality metrics.
 * 3. Runs the AI inference (one-stage or two-stage).
 * 4. Gathers detailed timing and result data.
 * 5. Logs the results using the `stats_logger`.
 * 6. Frees all associated memory for the frame.
 * The task terminates itself after all files have been processed.
 */
void task_process_handler(void* arg)
{
    ESP_LOGI(TAG, "🧠 AI ON %s %s", __DATE__, __TIME__);

    frame_meta_t* meta = NULL;

    while (true) {
        if (gEvent) {
            if (xQueueReceive(xQueueFrameI, &meta, portMAX_DELAY)) {
                
                const face_det_config_t& config = TEST_CONFIGS[0];
                HumanFaceDetectMSR01 detector(config.score_thresh, config.nms_thresh, config.min_face_size, 0.3F);
                #if TWO_STAGE_ON
                    HumanFaceDetectMNP01 detector2(config.score_thresh + 0.1f, config.nms_thresh, config.min_face_size);
                #endif

                camera_fb_t* frame = meta->fb;

                int64_t t_start, t_img_quality, t_infer1, t_infer2 = 0;
                t_start = esp_timer_get_time();

                float avg_brightness = 0.0f;
                float contrast = 0.0f;
                calculate_image_quality(frame, &avg_brightness, &contrast);
                t_img_quality = esp_timer_get_time();

                detection_run_result_t result; // Only one result per run
                bool any_face_detected = false;
                
                int i = 0; 

#if TWO_STAGE_ON
                std::list<dl::detect::result_t>& detect_candidates = detector.infer((uint16_t*)frame->buf, {(int)frame->height, (int)frame->width, 3});
                t_infer1 = esp_timer_get_time();
                std::list<dl::detect::result_t>& detect_results = detector2.infer((uint16_t*)frame->buf, {(int)frame->height, (int)frame->width, 3}, detect_candidates);
                t_infer2 = esp_timer_get_time();
#else
                std::list<dl::detect::result_t>& detect_results = detector.infer((uint16_t*)frame->buf, {(int)frame->height, (int)frame->width, 3});
                t_infer1 = esp_timer_get_time();
#endif
                
                // Results with timing data in microseconds (us)
                int64_t final_ts = (t_infer2 > 0) ? t_infer2 : t_infer1;
                result.duration_us = final_ts - t_img_quality;
                result.img_quality_us = t_img_quality - t_start;
                result.infer1_us = t_infer1 - t_img_quality;
                result.infer2_us = (t_infer2 > 0) ? (t_infer2 - t_infer1) : 0;
                result.detection_total_us = final_ts - t_start;
                result.pipeline_total_us = final_ts - meta->start_time_us;

                if (detect_results.size() > 0) {
                    dl::detect::result_t first_face = detect_results.front();
                    result.detected = true;
                    result.score = first_face.score;
                    snprintf(result.box_info, sizeof(result.box_info), "%dx%d", first_face.box[2] - first_face.box[0], first_face.box[3] - first_face.box[1]);
                    any_face_detected = true;
                } else {
                    result.detected = false;
                    result.score = 0.0f;
                    strncpy(result.box_info, "N/A", sizeof(result.box_info));
                }

                if (any_face_detected) {
                    if (xQueueFrameO) {
                        face_to_send_t *face_data = new face_to_send_t();
                        if(face_data) {
                            dl::detect::result_t& final_face = detect_results.front();
                            face_data->fb = frame;
                            face_data->box.x = final_face.box[0];
                            face_data->box.y = final_face.box[1];
                            face_data->box.w = final_face.box[2] - final_face.box[0];
                            face_data->box.h = final_face.box[3] - final_face.box[1];
                            face_data->keypoint = final_face.keypoint;
                            face_data->id = (uint32_t)frame->timestamp.tv_sec;
                            strncpy(face_data->file_name, meta->file_name, sizeof(face_data->file_name) - 1);
                            face_data->file_name[sizeof(face_data->file_name) - 1] = '\0';

                            if (xQueueSend(xQueueFrameO, &face_data, 0) != pdTRUE) {
                                ESP_LOGW(TAG, "➡️🖼️ Output frame queue full. Dropping frame.");
                                if (frame->buf) heap_caps_free(frame->buf);
                                heap_caps_free(frame);
                                delete face_data;
                            }
                        }
                    } else {
                        if (frame->buf) heap_caps_free(frame->buf);
                        heap_caps_free(frame);
                    }
                } else {
                    if (frame->buf) heap_caps_free(frame->buf);
                    heap_caps_free(frame);
                }
                
                stats_logger_log_entry(meta->file_name, 
                                       avg_brightness, 
                                       contrast, 
                                       &result, 
                                       1 // We are only processing one result
                                    );
                
                free(meta);
                meta = NULL;

                if (atomic_fetch_sub(&g_files_remaining, 1) == 1) {
                     ESP_LOGI(TAG, "🧠✅ All images processed. Task is finishing.");
                     esp_task_wdt_delete(NULL); 
                     vTaskDelete(NULL);
                }
                
                if (!heap_caps_check_integrity_all(true)) {
                    ESP_LOGE(TAG, "🧠❌ !!! HEAP CORRUPTION DETECTED !!!");
                }

                esp_task_wdt_reset();
                vTaskDelay(1); 
            }
        } else {
            vTaskDelay(pdMS_TO_TICKS(10));
        }
    }
}

/**
 * @brief A handler task for external events (currently unused in this project).
 *
 * This task is part of the original esp-who framework and is designed to
 * receive events that could pause or resume the AI processing task. In this
 * offline testbed, it is created but remains blocked as no events are sent.
 *
 * @param arg Unused task arguments.
 */
static void task_event_handler(void* arg) {
    while (true) {
        xQueueReceive(xQueueEvent, &(gEvent), portMAX_DELAY);
    }
}

/**
 * @brief Registers and starts the human face detection tasks.
 *
 * @param frame_i The input queue for image frames to be processed.
 * @param event The queue for control events (unused in this project).
 * @param result The output queue for results (unused in this project).
 * @param frame_o The output queue for frames with detected faces (unused in this project).
 */
void register_human_face_detection(const QueueHandle_t frame_i,
    const QueueHandle_t event,
    const QueueHandle_t result,
    const QueueHandle_t frame_o) {
    xQueueFrameI = frame_i;
    xQueueFrameO = frame_o;
    xQueueEvent = event;
    xQueueResult = result;

    TaskHandle_t process_task_handle = NULL;
    TaskHandle_t event_task_handle = NULL;

#if PIPELINE_PARALLELISM // in config.h
    xTaskCreatePinnedToCore(task_process_handler, TAG, 8 * 1024, NULL, 6, &process_task_handle, 0);
#else
    xTaskCreate(task_process_handler, TAG, 8 * 1024, NULL, 6, &process_task_handle);
#endif

    if (process_task_handle != NULL) {
        esp_task_wdt_add(process_task_handle);
    }

    if (xQueueEvent) {
#if PIPELINE_PARALLELISM
        xTaskCreatePinnedToCore(task_event_handler, TAG, 4 * 1024, NULL, 5, &event_task_handle, 1);
#else
        xTaskCreate(task_event_handler, TAG, 4 * 1024, NULL, 5, &event_task_handle);
#endif
    }
}
