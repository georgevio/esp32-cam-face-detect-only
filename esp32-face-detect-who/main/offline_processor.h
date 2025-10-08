#pragma once

#include "freertos/queue.h"
#include <stdatomic.h> // Include for atomic operations

#ifdef __cplusplus
extern "C" {
#endif

/* counter to track remaining files. 
 * Ensure that the final stats are printed only after all files are processed.
 */
extern atomic_int g_files_remaining;

/**
 * @brief Starts the offline image processing task.
 * Read PNG files from the SD card, decode them,
 * resize them, and queue them for the AI processing task.
 * @param ai_queue_handle   Handle to the queue where frame metadata will be sent.
 * @param total_files       The total number of PNG files to be processed.
 */
void offline_processor_start(QueueHandle_t ai_queue_handle, int total_files);

#ifdef __cplusplus
}
#endif
