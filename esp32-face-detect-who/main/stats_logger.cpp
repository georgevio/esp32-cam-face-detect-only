#include "stats_logger.h"
#include "esp_log.h"
#include "esp_vfs_fat.h"
#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"
#include "freertos/task.h"
#include "esp_heap_caps.h"
#include <time.h>
#include <stdio.h>
#include <string.h>
#include <sys/stat.h> // mkdir
#include <algorithm> // std::max
#include <stdlib.h>  // atof
#include "utils/config.h"  // for PIPELINE_PARALLELISM status
#include "shared_types.h"
#include "esp_timer.h" // for esp_timer_get_time

static const char* TAG = "LOGGER";
#define LOG_MOUNT_POINT "/sdcard"

static char log_file_path[128];
static SemaphoreHandle_t log_mutex = NULL;

// Store the start time for total runtime calculation
static int64_t g_total_run_start_time_us = 0;

// for summary report
static int summary_total_detected[NUM_TEST_CONFIGS] = {0};
static int64_t summary_total_pass_duration_us[NUM_TEST_CONFIGS] = {0};
static const face_det_config_t* g_configs = NULL;

// for average timing in summary report
static int64_t summary_total_img_quality_us = 0;
static int64_t summary_total_infer1_us = 0;
static int64_t summary_total_infer2_us = 0;
static int64_t summary_total_detection_total_us = 0;
static int64_t summary_total_pipeline_total_us = 0;

static char g_dataset_name[64] = {0};

// average CPU usage at the end
static float summary_cpu_face_det_total = 0.0f;
static float summary_cpu_idle0_total = 0.0f;
static float summary_cpu_idle1_total = 0.0f;
static int summary_cpu_sample_count = 0;
static float summary_cpu_sd_card_total = 0.0f;

void stats_logger_start_timer() {
    g_total_run_start_time_us = esp_timer_get_time();
    ESP_LOGD(TAG, "Overall runtime timer started.");
}

/**
 * @brief Calculates and logs the total elapsed time since `stats_logger_start_timer` was called.
 *
 * This function stops the master timer, calculates the duration in seconds,
 * prints it to the console, and appends it to the CSV log file.
 *
 * @note This should be called once at the end of the test run.
 */
void stats_logger_log_total_runtime() {
    if (g_total_run_start_time_us == 0) {
        ESP_LOGW(TAG, "Total runtime timer was never started.");
        return;
    }
    int64_t end_time_us = esp_timer_get_time();
    float duration_s = (end_time_us - g_total_run_start_time_us) / 1000000.0;

    ESP_LOGI(TAG, "\033[1;35m🕒 App Total Runtime: %.2f sec\033[0m", duration_s);

    if (xSemaphoreTake(log_mutex, portMAX_DELAY) == pdTRUE) {
        FILE* f = fopen(log_file_path, "a");
        if (f) {
            fprintf(f, "\n# App Total Runtime: %.2f sec\n", duration_s);
            fclose(f);
        }
        xSemaphoreGive(log_mutex);
    }
}

void stats_logger_print_cpu_usage(void) {
    char stats_buffer[1024];
    vTaskGetRunTimeStats(stats_buffer);

    char* face_det_line = strstr(stats_buffer, "AI_DET");
    char* idle0_line = strstr(stats_buffer, "IDLE0");
    char* idle1_line = strstr(stats_buffer, "IDLE1");
    char* sd_card_line = strstr(stats_buffer, "sd_card_task"); 

    char face_det_percent_str[8] = "N/A";
    char idle0_percent_str[8] = "N/A";
    char idle1_percent_str[8] = "N/A";
    char sd_card_percent_str[8] = "N/A";

    if (face_det_line) sscanf(face_det_line, "%*s %*u %s", face_det_percent_str);
    if (idle0_line)    sscanf(idle0_line, "%*s %*u %s", idle0_percent_str);
    if (idle1_line)    sscanf(idle1_line, "%*s %*u %s", idle1_percent_str);
    if (sd_card_line)  sscanf(sd_card_line, "%*s %*u %s", sd_card_percent_str); 

    summary_cpu_face_det_total += atof(face_det_percent_str);
    summary_cpu_idle0_total += atof(idle0_percent_str);
    summary_cpu_idle1_total += atof(idle1_percent_str);
    summary_cpu_sd_card_total += atof(sd_card_percent_str);
    summary_cpu_sample_count++;

    // check when wdt timeouts or other memory issues!
    ESP_LOGD(TAG, "🧠 [Heap Use] Free DRAM: %u B, Free PSRAM: %u B",
           heap_caps_get_free_size(MALLOC_CAP_INTERNAL),
           heap_caps_get_free_size(MALLOC_CAP_SPIRAM));
}

esp_err_t stats_logger_init(const char* dataset_name, const face_det_config_t* configs, int num_configs) {
    log_mutex = xSemaphoreCreateMutex();
    if (log_mutex == NULL) {
        ESP_LOGE(TAG, "Failed to create log mutex");
        return ESP_FAIL;
    }

    g_configs = configs;
    strncpy(g_dataset_name, dataset_name, sizeof(g_dataset_name) - 1);
    g_dataset_name[sizeof(g_dataset_name) - 1] = '\0';

    char log_dir_path[sizeof(LOG_MOUNT_POINT) + 6];
    sprintf(log_dir_path, "%s/logs", LOG_MOUNT_POINT);
    mkdir(log_dir_path, 0755);

    time_t now;
    struct tm timeinfo;
    time(&now);
    localtime_r(&now, &timeinfo);
    strftime(log_file_path, sizeof(log_file_path),
             "/sdcard/logs/%Y-%m-%d_%H-%M-%S_logs.csv", &timeinfo);

    FILE* f = fopen(log_file_path, "w");
    if (f == NULL) {
        ESP_LOGE(TAG, "Failed to open log file to write: %s", log_file_path);
        return ESP_FAIL;
    }

    fprintf(f, "# Detection Run Log\n");
    fprintf(f, "# Dataset: %s\n# Date: %s", g_dataset_name, ctime(&now));
    
    fprintf(f, "filename,avg_brightness,contrast_stddev,detected,score,box,pass_duration_s,ImgQual_s,Infer1_s,Infer2_s,DetTotal_s,PipeTotal_s\n");
    fclose(f);

    ESP_LOGI(TAG, "📊 Dataset '%s' to %s", g_dataset_name, log_file_path);
    return ESP_OK;
}

void stats_logger_log_entry(const char* filename,
                            float avg_brightness,
                            float contrast_stddev,
                            const detection_run_result_t* results,
                            int num_results) {
    if (xSemaphoreTake(log_mutex, portMAX_DELAY) == pdTRUE) {

        FILE* f = fopen(log_file_path, "a");
        if (f) {
            for (int i = 0; i < num_results; ++i) {
                fprintf(f, "%s,%.2f,%.2f,%d,%.2f,%s,%.2f,%.2f,%.2f,%.2f,%.2f,%.2f\n",
                        filename,
                        avg_brightness,
                        contrast_stddev,
                        results[i].detected,
                        results[i].score,
                        results[i].box_info,
                        results[i].duration_us / 1000000.0,
                        results[i].img_quality_us / 1000000.0,
                        results[i].infer1_us / 1000000.0,
                        results[i].infer2_us / 1000000.0,
                        results[i].detection_total_us / 1000000.0,
                        results[i].pipeline_total_us / 1000000.0);
            }
            fclose(f);
        } else {
            ESP_LOGE(TAG, "Failed to open log file to append entry: %s", log_file_path);
        }

        for (int i = 0; i < num_results; ++i) {
            if (results[i].detected) {
                summary_total_detected[i]++;
            }
            summary_total_pass_duration_us[i] += results[i].duration_us;

            // Accumulate timing for the final average report (only for the first config)
            if (i == 0) {
                summary_total_img_quality_us += results[i].img_quality_us;
                summary_total_infer1_us += results[i].infer1_us;
                summary_total_infer2_us += results[i].infer2_us;
                summary_total_detection_total_us += results[i].detection_total_us;
                summary_total_pipeline_total_us += results[i].pipeline_total_us;
            }
        }
        
        xSemaphoreGive(log_mutex);
    }
}

void stats_logger_log_summary(int total_files) {
    if (xSemaphoreTake(log_mutex, portMAX_DELAY) == pdTRUE) {
        FILE* f = fopen(log_file_path, "a");
        if (f == NULL) {
            ESP_LOGE(TAG, "Failed to open log file to append summary: %s", log_file_path);
            xSemaphoreGive(log_mutex);
            return;
        }

        fprintf(f, "\n# ==================================================\n");
        fprintf(f, "#               FINAL SUMMARY REPORT\n");
        fprintf(f, "# ==================================================\n");
        fprintf(f, "# Dataset: %s\n", g_dataset_name);
        fprintf(f, "# Total Files Processed: %d\n", total_files);
#if ENABLE_FACE_DETECTION == 1
        fprintf(f, "# Face Detection: ENABLED\n");
        fprintf(f, "# Parallelism: %s\n", PIPELINE_PARALLELISM ? "ON" : "OFF");
        fprintf(f, "# Source Folder: %s\n", ACTIVE_PHOTO_DIR);
        fprintf(f, "#\n");
        fprintf(f, "# Configuration,Total Detections,Success Rate (%%)\n");

        for (int i = 0; i < NUM_TEST_CONFIGS; ++i) {
            float success_rate = (total_files > 0) ? (float)summary_total_detected[i] * 100.0f / total_files : 0.0f;
            fprintf(f, "\"%d: S:%.2f, N:%.2f, M:%d\",%d,%.2f\n",
                    i + 1, g_configs[i].score_thresh, g_configs[i].nms_thresh, g_configs[i].min_face_size,
                    summary_total_detected[i],
                    success_rate);
            
            float avg_time_s = 0;
            if (total_files > 0) {
                 avg_time_s = (summary_total_pass_duration_us[i] / 1000000.0f) / total_files;
            }
            ESP_LOGI(TAG, "\033[1;32m📈 Config #%d (S:%.2f N:%.2f M:%d): Detected %d/%d (%.2f%%) | Avg Time: %.2f sec\033[0m",
                     i + 1,
                     g_configs[i].score_thresh,
                     g_configs[i].nms_thresh,
                     g_configs[i].min_face_size,
                     summary_total_detected[i],
                     total_files,
                     success_rate,
                     avg_time_s);
        }

        if (total_files > 0) {
            float avg_img_qual_s = (summary_total_img_quality_us / 1000000.0f) / total_files;
            float avg_infer1_s = (summary_total_infer1_us / 1000000.0f) / total_files;
            float avg_infer2_s = (summary_total_infer2_us / 1000000.0f) / total_files;
            float avg_det_total_s = (summary_total_detection_total_us / 1000000.0f) / total_files;
            float avg_pipe_total_s = (summary_total_pipeline_total_us / 1000000.0f) / total_files;

            fprintf(f, "\n# --- AVERAGE TIMINGS (s) ---\n");
            fprintf(f, "# Image Quality,Inference 1,Inference 2,Detection Total,Pipeline Total\n");
            fprintf(f, "%.3f,%.3f,%.3f,%.3f,%.3f\n",
                    avg_img_qual_s, avg_infer1_s, avg_infer2_s, avg_det_total_s, avg_pipe_total_s);

            ESP_LOGI(TAG, "\033[1;35m🕒 Avg T(s) -> ImgQual: %.2f, Infer1: %.2f, Infer2: %.2f, DetTotal: %.2f, PipeTotal: %.2f\033[0m",
                     avg_img_qual_s, avg_infer1_s, avg_infer2_s, avg_det_total_s, avg_pipe_total_s);
        }
#else
        fprintf(f, "# Face Detection: DISABLED\n");
        fprintf(f, "# Parallelism: %s\n", PIPELINE_PARALLELISM ? "ON" : "OFF");
        fprintf(f, "# Source Folder: %s\n", ACTIVE_PHOTO_DIR);
        ESP_LOGI(TAG, "\033[1;33m📊 Face Detection was DISABLED. No detection stats to report.\033[0m");
#endif

        fprintf(f, "# --- END SUMMARY ---\n");
        fclose(f);
        xSemaphoreGive(log_mutex);
    }
}

void stats_logger_log_runtime_stats(void) {
     if (summary_cpu_sample_count == 0) {
        ESP_LOGW(TAG, "No CPU samples recorded, skipping runtime stats log.");
        return;
    }
     if (xSemaphoreTake(log_mutex, portMAX_DELAY) == pdTRUE) {
        FILE* f = fopen(log_file_path, "a");
        if (f == NULL) {
            ESP_LOGE(TAG, "Failed to open log file to append runtime stats: %s", log_file_path);
            xSemaphoreGive(log_mutex);
            return;
        }

        float avg_face_det = summary_cpu_face_det_total / summary_cpu_sample_count;
        float avg_idle0 = summary_cpu_idle0_total / summary_cpu_sample_count;
        float avg_idle1 = summary_cpu_idle1_total / summary_cpu_sample_count;
        float avg_sd_card = summary_cpu_sd_card_total / summary_cpu_sample_count;

        fprintf(f, "\n# --- AVERAGE CPU USAGE ---\n");
        fprintf(f, "# Face Detection Task Avg CPU: %.2f%%\n", avg_face_det);
        fprintf(f, "# SD Card Task Avg CPU: %.2f%%\n", avg_sd_card);
        fprintf(f, "# Core 0 Idle Avg CPU: %.2f%%\n", avg_idle0);
        fprintf(f, "# Core 1 Idle Avg CPU: %.2f%%\n", avg_idle1);
        fprintf(f, "# --- END OF REPORT ---\n");

        fclose(f);
        xSemaphoreGive(log_mutex);
        
        ESP_LOGI(TAG, "\033[1;35m⚙️  Parallelism: %s\033[0m", PIPELINE_PARALLELISM ? "ON" : "OFF");
        ESP_LOGI(TAG, "\033[1;35m⚙️  Avg CPU -> FaceDet: %.2f%%, SD_Card: %.2f%%, Core0_Idle: %.2f%%, Core1_Idle: %.2f%%\033[0m",
                 avg_face_det, avg_sd_card, avg_idle0, avg_idle1);
    }
}

/**
 * @brief A helper function for other modules to potentially update memory usage stats.
 * @note Currently a placeholder for future memory tracking enhancements.
 */
void stats_logger_update_memory_usage() {
    // use in conjusction with heap_caps_get_free_size() and other memory functions
}