# TriCloudEdge-Testbed (Forked from TriCloudEdge v3.0)

## Fork Purpose
A testbed for edge facial recognition using ESP32-CAM only, over local datasets of images to test accuracy, false negatives, time consumed, and CPU load.

### Fork Overview and Differences

This fork of [TriCloudEdge](https://github.com/georgevio/TriCloudEdge) is targeting:
- Store AI created images on ESP32-CAM (SD Card will be used)
- Perform face detection and cropping on the ESP32-CAM
- Run extensive statistics and logs on multiple configuration sets for face detection. Includes one or two stage inference and parallelism for the two available cores.

![GitHub issues](https://img.shields.io/github/issues/georgevio/TriCloudEdge)
![GitHub forks](https://img.shields.io/github/forks/georgevio/TriCloudEdge)
![GitHub stars](https://img.shields.io/github/stars/georgevio/TriCloudEdge)
![GitHub license](https://img.shields.io/github/license/georgevio/TriCloudEdge)
![GitHub last commit](https://img.shields.io/github/last-commit/georgevio/TriCloudEdge)
![Repo size](https://img.shields.io/github/repo-size/georgevio/TriCloudEdge)

<img src="readme_pics/in_action.png" alt="face detection in action" width="700">

Typical console output at the end of processing
<img src="readme_pics/end_process.png" alt="end of process" width="700">

** IMPORTANT NOTE **
Currently, ONLY THE `esp32-face-detect-websocket-client` is active, as an offline face detection image processor. It processes image files from the SD cards, sends them to ESP32-CAM AI machine and logs all the details of the inference. Check the readme file inside the folder for detals.

**TriCloudEdge v3.0**, is a three-tier IoT system designed to distribute tasks across a **Far-Edge, Edge, and Cloud Continuum**. An ESP32-CAM at the far-edge detects a face, crops the image, and sends it to a more powerful ESP32-S3 acting as the edge server. The edge device then tries to recognize the face against a local database; if the face is not found, the image is forwarded to the CLoud (AWS) for more intensive analysis with services like Amazon Rekognition. This architecture can have speed and resource efficiency by processing data at the right level, utilizing WebSockets for edge communication and HTTP & MQTT for cloud integration.


### Dataset
For AI-generated face images, multiple free datasets were used, including DigiFace1M, a free academic dataset of AI-generated faces for training and testing: 
https://github.com/microsoft/DigiFace1M.git

**THIS FORK VERSION** is supposed to be compatible with the TriCloudEdge v3.0 it was forked from, but several topics, functions, etc. have been changed or added. For example, the SD card handling files sd_card_reader.\*), the necessary alterations of the logic in the app_main in order to read from the SD card and not from the camera feed, etc.

***Global Log Level***

The default log level for all modules (both system- and user-level) is set in config.h. Modify the DEFAULT_SYSTEM_LOG_LEVEL variable accordingly. Accepted levels are also mentioned as below.

```
// In config.h
/*
 * Set the default log level if not otherwise set, for
 * system level applications.
 * Available levels:
 * ESP_LOG_NONE, ESP_LOG_ERROR, ESP_LOG_WARN,
 * ESP_LOG_INFO, ESP_LOG_DEBUG, ESP_LOG_VERBOSE
 */
#define DEFAULT_SYSTEM_LOG_LEVEL ESP_LOG_WARN
```

***Module-Specific Log Levels***

For individual control, set the log level for specific modules within the ```configure_system_logging()``` function in main.cpp. You can debug individual component(s) without being flooded with messages from all other modules (CAREFUL: if all enabled it will be a cataclysm of messages!).

```
// In main.cpp
static void configure_system_logging() {
    // Set the level for all modules first
    esp_log_level_set("*", DEFAULT_SYSTEM_LOG_LEVEL);

    // Set differet level for individual modules
    esp_log_level_set("MAIN", ESP_LOG_INFO);
    esp_log_level_set("WIFI", ESP_LOG_INFO);
	
    esp_log_level_set("S3_UPLOADER", ESP_LOG_VERBOSE);
}
```
***Viewing Verbose Logs***

***IMPORTANT:*** To view log messages higher than INFO (e.g., DEBUG, VERBOSE), you ***MUST*** configure the project using the ESP-IDF menuconfig tool:
	Run ```idf.py menuconfig``` in the project's root directory.
	Goto ```Component config -> Log output```.
	Change ```Maximum log verbosity``` from Info to Verbose.
Save  and exit.


**Project Architecture and Purpose**


 **Far-Edge (ESP32-CAM):** This tier is responsible for initial **face detection**. Due to limited processing capabilities (remember the cost of an ESP32-CAM), it can only detect the presence of a face in the video feed. Once a face is detected, it crops the image to the face\'s bounding box and transmits only that smaller image to the edge device saving resources.


**IMPORTANT: Critical Library Versions**

-   **Client (ESP32-CAM):** The project requires a specific (older) version of the Espressif face detection libraries. You **must only** use the ```/components/esp-dl``` directory from **esp-who v1.1.0**, as newer versions are not compatible with the ESP32-CAM for face detection.  Several component files have been modified for this project (marked with ```// George```).


**Project Setup and Configuration**

**Step 1: Clone the Repository**
```
Bash
git clone weblink here
cd TriCloudEdge
```
**Step 2: Source the ESP-IDF Environment**

Activate the ESP-IDF toolchain in your terminal.
```
Bash
# Example for Linux/macOS
. \$IDF_PATH/export.sh
# Example for Windows
%IDF_PATH%\\export.bat
```

**Step 3: Configure Credentials (utils/secrets.h)**

**IMPORTANT:** Create a file named secrets.h inside the utils/ directory. There is a reference template ```secrets.h.template```.  This file should **not** be committed to version control (the name is in the ignore list). Put there all sensitive information (WIFI SSID/Password, AWS upload URI, etc.).

**Example secrets.h:**

```
C
#ifndef SECRETS_H
#define SECRETS_H

// WiFi Credentials
#define WIFI_SSID \"YOUR_WIFI_SSID\"
#define WIFI_PASSWORD \"YOUR_WIFI_PASSWORD\"

#endif // SECRETS_H

```


** Set Feature Flags (main/config.h)**

Modify main/config.h to enable or disable modules. 


**ESP-IDF Configuration (idf.py menuconfig)**

This is a critical step to ensure the hardware is configured correctly for the application\'s needs. Run ```idf.py menuconfig``` and set the following options.

**1. Partition Table**

The application requires a custom partition table to allocate enough space for the application, OTA updates, and a large SPIFFS filesystem for the face database.

-   Go to Partition Table \-\--\>
  -   Select (X) Custom partition table CSV.
  -   Set (partitions.csv) for the Partition table CSV file name.
  -   Save and exit.

The provided partitions.csv file for 16MB flash is defined as follows:

```
\# ESP-IDF Partition Table
\# Name, Type, SubType, Offset, Size, Flags nvs, data, 
   nvs, , 24K, otadata, data, ota, , 8K, app0, app, factory, , 3M, app1, app, ota_0, , 3M, storage, data, spiffs, , 9M,
```

**2. Flash and CPU Settings**

These are typically found at the top level of menuconfig.
-   Serial Flasher Config \-\--\>
    -   Flash SPI mode \-\--\> (X) Quad I/O (QIO)
    -   Flash SPI speed \-\--\> (X) 80 MHz
    -   Flash size \-\--\> Select your detected flash size (e.g., (X) 16MB).
-   CPU frequency \-\--\> (X) 240 MHz

**3. PSRAM Configuration**

-   Go to Component config \-\--\> ESP PSRAM \-\--\>
-   Enable \[\*\] Support for external, SPI-connected RAM.
-   Enable \[\*\] Initialize SPI RAM when booting.
-   Go into SPI RAM config \-\--\> and enable \[\*\] Try to allocate memory from PSRAM first.


**Build, Flash, and Monitor**

To build the project, flash it to your device, and view the serial output, use the following consolidated command. Replace YOUR_SERIAL_PORT with your device\'s port (e.g., COM9 on Windows, /dev/ttyUSB0 on Linux).

```
Bash
# This command cleans, builds, flashes, and monitors in one step.
idf.py -p YOUR_SERIAL_PORT fullclean build flash monitor
```

**Troubleshooting and Known Issues**
<img src="readme_pics/watchdog_error.png" alt="TriCloudEdge v3.0 Architecture" width="400">

-   **Compilation Error: \'xCoreID\' member not found.**
    -   **Error:** error: \'TaskStatus_t\' {aka \'struct xTASK_STATUS\'} has no member named \'xCoreID\'.
    -   **Solution:** This occurs in older code with newer FreeRTOS         versions. The field has been removed. Comment out the line that         references task_status_array\[i\].xCoreID in who_task_state.cpp.
-   **Compilation Error: format \'%llu\' warning.**
    -   **Error:** error: format \'%llu\' expects a matching \'long long         unsigned int\' argument \[-Werror=format=\].
    -   **Solution:** The type uint64_t is not always equivalent to long long unsigned int. Replace the standard printf format specifiers with PRI-family macros.
    -   Add ```#include \<inttypes.h\>``` and change the format specifier in the printf statement as indicated by the ```// George``` comment in the source file.

-   **Runtime Error: recv_udp errors and crashes.**

    -   **Symptom:** The server crashes shortly after the client        connects and sends an image.
    -   **Cause:** The client is sending an image packet that is too        large (\~150KB), corrupting the server\'s low-level networking        stack.
    -   **Solution:** The issue is resolved by the client-side
        fragmentation protocol described earlier. Ensure the client code correctly breaks the image into smaller chunks before sending.
-   **Build Error: \"bin does not fit into memory\"**
    -   **Cause:** The default partition table does not allocate enough        space for the large application binary.
    -   **Solution:** Ensure you have correctly configured menuconfig to use the custom partitions.csv file as described in the   instructions.
-	**Invalid argument Error with SD Card**
	If the application successfully mounts the SD card but cannot open a directory with a long name (e.g., photos2process), you have to remember the old 8-character days (DOS/WINDOWS users, does it ring a bell?):
	- Rename the directory on your SD card to 8 characters or less, or
	- Enable LFN support in the project configuration. Run idf.py menuconfig, Component config -> FAT Filesystem support -> Long filename support option. Save, rebuild.

If enable detailed runtime stats
<img src="readme_pics/stats_output.png" alt="runtime stats" width="700">

**QEMU Emulation (Optional)**

You can run the application in QEMU for testing, but with limitations. The following instructions are for Windows (Never succeded to run it, abandoned!).

1.  **Install QEMU:**

```
Bash
python %IDF_PATH%\\tools\\idf_tools.py install qemu-xtensa
```

2.  **Verify Installation:** The command where qemu-system-xtensa should return the path to the executable. If not, you may need to re-source the export script (%IDF_PATH%\\export.bat).

3.  **Configure for QEMU:**
    -   **Disable PSRAM:** QEMU does not emulate PSRAM. In menuconfig, go to Component config \-\--\> ESP PSRAM \-\--\> and **disable** \[\*\] Initialize PSRAM. Remember to re-enable this for real hardware.

-   **Set Target:** Set the target to esp32s3:
    ```
    Bash
    idf.py set-target esp32s3
    ```

4.  **Run QEMU:**
    -   The following command attempts to run the application in QEMU.
    -   **Note:** WiFi emulation has not been successfully implemented         and is expected to fail.
    ```
    Bash
    idf.py qemu monitor
    ```

## RUNTIME DISCUSSION

At the initialization phase of the far-edge device (ESP32-CAM) error occur while trying to trasfer a file:
<img src="readme_pics/image_transfer_error.png" alt="image_transfer_error" width="650">

