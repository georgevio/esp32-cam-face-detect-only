#ifndef CONFIG_H
#define CONFIG_H

#define ENABLE_FACE_DETECTION 1 // Good for debugging

#include "esp_log.h" // Required for ESP_LOG_INFO

// Unified Log level for all components. Can be overridden per-component in app_main.cpp
// LEVELS: ESP_LOG_NONE, ESP_LOG_ERROR, ESP_LOG_WARN, ESP_LOG_INFO, ESP_LOG_DEBUG, ESP_LOG_VERBOSE
#define DEFAULT_SYSTEM_LOG_LEVEL ESP_LOG_VERBOSE

// DEBUGGING: Number of records to store for heap tracing to detect memory leaks.
#define HEAP_TRACE_NUM_RECORDS 1000

/*
================================================================================
 FACE DETECTION SENSITIVITY CONFIG
================================================================================
 - score_thresh (Score Threshold): Minimum confidence score (0.0 - 1.0) that a 
   potential face detection must have to be considered valid.
   LOWER values (e.g., 0.05) increase sensitivity, detecting more faces but
   also more false positives.
   HIGHER values (e.g., 0.7) make it stricter, i.e., fewer but more confident 
   detections.

 - nms_thresh (Non-Maximum Suppression Threshold): (0.0 - 1.0) controls how 
   overlapping bounding boxes are handled. When multiple boxes are
   detected for the same face, NMS will merge them. 
   LOWER values (e.g., 0.3) are stricter and will merge boxes more aggressively, 
   which can eliminate duplicate detections. 
   HIGHER values (e.g., 0.8) are looser and may result in multiple boxes for 
   the same face if the overlap is small.

 - min_face_size (Minimum Face Size): Smallest face (in pixels), that the system
   will search for.
   LOWER values (e.g., 24) allow detection of smaller, more distant faces but 
   increases processing time.
   HIGHER values (e.g., 80) are faster but smaller faces might go undetected.
*/

typedef struct {
    float score_thresh;
    float nms_thresh;
    int min_face_size;
} face_det_config_t;

/* Different config parameters to test face detection sensitivity.
 * 1: Good for initial debugging, only one parameter set (highest success rate). 
 * 10: For testing all configs. Compare success rates over different datasets.
 * MUST agree with the sets below.
 */
#define NUM_TEST_CONFIGS 1

#if NUM_TEST_CONFIGS ==1
const face_det_config_t TEST_CONFIGS[NUM_TEST_CONFIGS] = {
    //                                 Score, NMS, Min Face
    /* 1: Floor Score ONLY */          { 0.01f, 0.7f,  24 },
};
#elif NUM_TEST_CONFIGS == 10
const face_det_config_t TEST_CONFIGS[NUM_TEST_CONFIGS] = {
    //                                 Score, NMS, Min Face
    /* 1: Floor Score */              { 0.01f, 0.7f,  24 },
    /* 2: Max Sensitivity */         { 0.01f, 0.8f,  24 },
    /* 3: Looser NMS */               { 0.05f, 0.8f,  24 },
    /* 4: Improved initial */         { 0.05f, 0.7f,  24 },
    /* 5: Very Loose Score */         { 0.05f, 0.5f,  40 },
    /* 6: Small Face, Loose NMS */    { 0.1f,  0.7f,  24 },
    /* 7: Average */                  { 0.1f,  0.5f,  60 },
    /* 8: Good for Smaller Faces */   { 0.1f,  0.5f,  32 },
    /* 9: Very Small Face Search */   { 0.1f,  0.5f,  24 },
    /* 10: ORIGINAL Moderate */        { 0.15f, 0.4f,  40 }
};
/* NOTE: In the initial 48 images tests, the above scored from high to low */
/* ==================================================================*/
#endif


/*
=========================================
 CPU USAGE PARALLLISM
=========================================
The most consuming and blocking task is human_face_detection. 
If FreeRTOS chooses freely the CPU, the result in CPU load 
of a given picture processing is unbalanced as for example below:

--- TASK RUN-TIME STATS ---
human_face_dete 588076615               97%
stats_task      1954965         <1%
main            58720           <1%
IDLE1           543771754               89%
IDLE0           4518274         <1%
tiT             247673          <1%
ipc0            24478           <1%
face_sender_tas 359973          <1%
sd_card_task    59579459                9%
Tmr Svc         21              <1%
esp_timer       943535          <1%
wifi            11794246                1%
ipc1            64613           <1%
sys_evt         43589           <1%
---------------------------

if parallelism is enabled, it should give a more balanced result
*/
#define PIPELINE_PARALLELISM 0

/* Face Detection & Image Sending parameters */
#define FRAME_QUEUE_SIZE 2           // Size of the frames queue for processing
#define ACTIVE_PHOTO_DIR "/sdcard/ACTIVE_FOLDER" // Directory to search for photos
/* Face Detection Model (MTCNN) Parameters */
#define FACE_DET_MIN_FACE_SIZE 80     // Minimum face size in pixels to detect. Larger values are faster.
#define FACE_DET_PYRAMID_SCALE 0.707f // Image pyramid scale factor. Affects speed and detection ability.
#define FACE_DET_P_THRESH 0.6f        // Stage 1 (P-Net) confidence threshold.
#define FACE_DET_R_THRESH 0.7f        // Stage 2 (R-Net) confidence threshold.
#define FACE_DET_O_THRESH 0.7f        // Stage 3 (O-Net) confidence threshold.

#define PRINT_WHO_HUMAN_FACE_DETECTION_RESULTS 0 // in file who_human_face_detection.cpp

/* If automatic settings fail to (easily) detect a face, 
 * set to 1 and experiment with manual settings in app_main.cpp 
 * It seems that there is a big difference depending on ambient conditions!
 */
#define MANUAL_CAMERA_TUNING 1


#endif // CONFIG_H