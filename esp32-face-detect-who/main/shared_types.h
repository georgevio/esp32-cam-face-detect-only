#ifndef SHARED_TYPES_H
#define SHARED_TYPES_H

#include "who_camera.h"
#include <vector>
#include <cstdint>
#include "config.h" 

// Bounding box definition
typedef struct {
    int x;
    int y;
    int w;
    int h;
} box_t;

// Structure to pass from the AI task to the sending task
typedef struct {
    camera_fb_t *fb;
    box_t box;
    std::vector<int> keypoint;
    uint32_t id;
    char file_name[32]; 
} face_to_send_t;

// Structure to pass from the offline processor to the AI task
typedef struct {
    camera_fb_t *fb;
    char file_name[32];
    int64_t start_time_us;
} frame_meta_t;

// Structure for logging results of a single detection run
typedef struct {
    bool detected;
    float score;
    char box_info[16];
    int64_t duration_us; // Time for the inference pass only
    
    // Time elapsed (in microseconds us) 
    int64_t img_quality_us;
    int64_t infer1_us;
    int64_t infer2_us;
    int64_t detection_total_us;
    int64_t pipeline_total_us;
} detection_run_result_t;

#endif // SHARED_TYPES_H