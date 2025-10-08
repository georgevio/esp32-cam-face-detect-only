#ifndef SD_CARD_READER_H
#define SD_CARD_READER_H

#include "esp_err.h" // Required for esp_err_t

#ifdef __cplusplus
extern "C" {
#endif

/**
 * @brief Initializes the SD card and mounts the FAT filesystem.
 * * This function configures the SDMMC host and slot for the ESP32-CAM,
 * mounts the card to the virtual filesystem at "/sdcard", and prints
 * card information upon success.
 * * @return ESP_OK on success, or an error code otherwise.
 */
esp_err_t sd_card_init(void);

/**
 * @brief Lists all files and directories within a given path.
 * * @param path The absolute path of the directory to list.
 */
void list_files_in_dir(const char * path);

/**
 * @brief Test access to the SD card by listing files in a specific directory.
 * 
 */
void test_sd_card_access();


#ifdef __cplusplus
}
#endif

#endif // SD_CARD_READER_H
