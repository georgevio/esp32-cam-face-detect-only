#ifndef STATS_LOGGER_H
#define STATS_LOGGER_H

#include "esp_err.h"
#include "shared_types.h"
#include "config.h"

/**
 * @brief Initializes the statistics logger.
 *
 * This function sets up the logger by creating a mutex for thread-safe file access,
 * creating the log directory on the SD card if it doesn't exist, generating a
 * unique timestamped filename for the CSV log, and writing the initial headers
 * to the file.
 *
 * @note This must be called once at the beginning of the application before any other
 *       logging functions are used.
 *
 * @param dataset_name The name of the dataset being tested, used for logging purposes.
 * @param configs A pointer to the array of face detection configurations being tested.
 * @param num_configs The number of configurations in the `configs` array.
 * @return esp_err_t ESP_OK on success, or ESP_FAIL on failure.
 */
esp_err_t stats_logger_init(const char* dataset_name, const face_det_config_t* configs, int num_configs);

/**
 * @brief Logs the results of a single image processing pass.
 *
 * This function writes a new row to the CSV file containing detailed timing,
 * image quality, and detection results for a single processed image. It also
 * aggregates the results in memory for the final summary report. This function
 * is thread-safe.
 *
 * @param filename The name of the image file that was processed.
 * @param avg_brightness The calculated average brightness of the image.
 * @param contrast_stddev The calculated contrast (standard deviation of brightness).
 * @param results A pointer to a struct containing the outcome for the test configuration.
 * @param num_results The number of results in the `results` array (should be 1).
 */
void stats_logger_log_entry(const char* filename,
                            float avg_brightness,
                            float contrast_stddev,
                            const detection_run_result_t* results,
                            int num_results);

/**
 * @brief Captures and aggregates CPU runtime statistics for one processing cycle.
 *
 * This function calls `vTaskGetRunTimeStats`, parses the output to find the CPU
 * usage for key tasks (AI_DET, sd_card_task, IDLE0, IDLE1), and adds these
 * values to running totals for later averaging.
 *
 * @note This should be called periodically (e.g., once per processed image) to
 *       collect sufficient samples for an accurate average CPU usage report.
 */
void stats_logger_print_cpu_usage(void);

/**
 * @brief Appends a final summary report to the CSV log file and prints it to the console.
 *
 * This function calculates and logs the final detection success rates and average
 * processing times for each tested configuration. If face detection is disabled,
 * it logs a message indicating that and skips the detection-specific stats.
 *
 * @param total_files The total number of files that were processed during the run.
 */
void stats_logger_log_summary(int total_files);

/**
 * @brief Appends the final average CPU usage statistics to the CSV log file and console.
 *
 * This function calculates the average CPU load for the main tasks and idle periods
 * based on the samples collected by `stats_logger_print_cpu_usage` and logs the result.
 *
 * @note It will print a warning and do nothing if no CPU samples were recorded.
 */
void stats_logger_log_runtime_stats(void);

/**
 * @brief A helper function for other modules to potentially update memory usage stats.
 * @note Currently a placeholder for future memory tracking enhancements.
 */
void stats_logger_update_memory_usage();

/**
 * @brief Starts the master timer for calculating the total application runtime.
 */
void stats_logger_start_timer();

/**
 * @brief Calculates and logs the total elapsed time since `stats_logger_start_timer` was called.
 */
void stats_logger_log_total_runtime();

#endif // STATS_LOGGER_H