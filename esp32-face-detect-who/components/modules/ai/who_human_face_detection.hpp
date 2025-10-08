#pragma once
#include "freertos/queue.h"

// The old struct definitions have been removed from this file.
// We now use shared_types.h for these definitions.

/**
 * @brief Register the face detection task
 * @param frame_i       Queue to input frame
 * @param event         Queue to input event
 * @param result        Queue to output result
 * @param frame_o       Queue to output frame
 */
void register_human_face_detection(
        const QueueHandle_t frame_i, 
        const QueueHandle_t event, 
        const QueueHandle_t result, 
        const QueueHandle_t frame_o);