# ESP32 Face Detection Performance Testbed

This project is a framework for analyzing the performance of face detection on ESP32 platforms in a purely **offline** environment. It reads a folder of PNG images from an SD card, runs them through a configurable detection pipeline, and generates detailed performance logs both to the console and a CSV file.

The primary goal is to evaluate how different parameters, e.g., model sensitivity, CPU parallelism, and image quality, affect detection success rates and processing speed (It seems they do affect the success rate, quite a lot!)

**IMPORTANT NOTES:**

Make sure that the `/components/esp-dl` directory is from `esp-who v1.1.0`, as it contains the correct face recognition libraries. Newer libraries may not be compatible. Several files in the components libraries have been heavily adapted (e.g., `../components/modules/ai/who_human_face_detection.cpp`). All alterations have comments starting with "// George".
If you want to use long file names on the SD card, enable it in menuconfig:
`idf.py menuconfig --> Components --> Fat long name support`

** Readme files **
The reference project is https://github.com/georgevio/TriCloudEdge. Whatever information is not covered here, go to that initial project (v3.0) to find more.

**IMPORTANT:** 
Remember to set the particular project and camera settings via `idf.py menuconfig`. Make sure you set the correct memory size and custom partitions (provided in the project `partitions.csv'), otherwise you will get "bin does not fit into memory" errors.

## Project Architecture
The system is built on a two-stage, multi-tasking pipeline that processes images sequentially or in parallel, controlled by the `PIPELINE_PARALLELISM` flag in `config.h`.

## Core Components
`app_main.cpp`: Initializes all system components, including the SD card, before starting the processing pipeline.

### `offline_processor.cpp` (Stage 1 - Pre-processing): This task is responsible for:

* Reading PNG files from the /sdcard/ACTIVE_FOLDER.
* Decoding the PNG image data.
* Resizing the image to the required dimensions (320x240).
* Converting the color format to RGB565 for the AI model.
* Passing the prepared image frame to the detection task via a FreeRTOS queue.

### `who_human_face_detection.cpp` (in `components/modules/ai`, heavily modified from the original version) (Stage 2 - AI Inference): This task receives frames from the pre-processing stage and performs the core AI work:

* Calculates image quality metrics (brightness and contrast).
* Runs a one or two-stage face detection model on the image.
* Captures detailed timestamps for each step of the process.
* Passes the complete results to the stats_logger.

### `stats_logger.cpp` (Logging & Analysis): This module is doing all data collection and reporting.

* Aggregates performance data for each processed image.
* Saves a detailed, comma-separated CSV log file to the SD card (`/sdcard/logs/`).
* Prints a comprehensive final summary to the console at the end of the run, including detection rates, average timings, and average CPU usage.


## Performance Testing & Configuration
All major test parameters are controlled from the `main/utils/config.h` file, allowing for central organization.

### Key Configuration Options

* `ENABLE_FACE_DETECTION`: Set to `1` to run the full AI pipeline. Set to `0` to disable face detection, allowing you to measure only the I/O and image pre-processing performance.
* `PIPELINE_PARALLELISM`: Set to `1` to run the pre-processing and detection tasks on separate CPU cores for maximum throughput. Set to `0` to run them sequentially.
* NUM_TEST_CONFIGS: Controls how many detection configurations are tested for each image.
* `TWO_STAGE_ON` (in `who_human_face_detection.cpp`): Set to `1` to use the more accurate two-stage detection model, or `0` for the faster single-stage model.

* TEST_CONFIGS Array: This array define one or more sets of sensitivity parameters (score_thresh, nms_thresh, min_face_size) to test how they affect detection rates. **Can be extended**.

## How to Run a Test
Format an SD card with a FAT32 filesystem. **Be careful** with SD cards, ESP32-CAM seems to accept <=16GB, FAT32. If you want to use long file names, enable it in menuconfig.

* Create a folder named ACTIVE_FOLDER in the root of the SD card.
* Copy the PNG image files you want to test into the ACTIVE_FOLDER.
* (Optional) Create a text file in the ACTIVE_FOLDER (e.g., MyDataset.txt) to give the test run a specific name in the logs.
* Modify the parameters in `config.h` as needed.
* The process will start automatically on boot.

## Analyzing the Results
The framework produces two primary outputs for analysis:

* **Console Log**: At the end of the run, a detailed summary is printed to the console, including:
  * **Detection Summary**: Success rate and average processing time for each tested configuration.
  * **Average Timings**: A breakdown of the average time spent in each part of the pipeline (Image Quality, Inference, etc.).
  * **Average CPU Usage**: The average CPU load for the main tasks (`AI_DET`, `sd_card_task`) and CPU cores.
  * **Stack High Water Marks**: At the very end, the minimum free stack space for each task is printed, which is crucial for detecting potential stack overflows.

* **CSV Log File**: A CSV file is saved to `/sdcard/logs/` for each run. This file contains the detailed, per-image data for in-depth analysis, including all timing metrics, image quality values, and detection results for each configuration. The final summary is also appended to the end of this file.

**How to Build**
To build the project, run the following commands within the project's root directory:

```
Bash
# Clean any previous build artifacts (recommended)
idf.py fullclean

# Build the project
idf.py build

# Flash to the device and open a serial monitor
idf.py flash monitor

# or if you wish, all together (Highly recommended, saves time and errors!) XX=port num in Windows.
idf.py -p COMXX fullclean build flash monitor
```