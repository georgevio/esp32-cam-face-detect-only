#include "png_decoder.h"
#include "esp_log.h"
#include <stdlib.h>
#include "esp_heap_caps.h"


/**
 * @brief Custom allocator for LodePNG
 * 
 * This function allocates memory using the heap_caps API, which is
 * optimized for the ESP32's SPI RAM. The MALLOC_CAP_SPIRAM flag
 * is used to specify that the memory should be allocated from SPI
 * RAM. The MALLOC_CAP_8BIT flag is used to specify that the
 * memory should be 8-bit aligned, which is required by the
 * LodePNG library.
 * 
 * @param size The number of bytes to allocate.
 * 
 * @return A pointer to the allocated memory, or NULL if the
 * allocation failed.
 */
void* lodepng_malloc(size_t size) {
    return heap_caps_malloc(size, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
}

void* lodepng_realloc(void* ptr, size_t new_size) {
    return heap_caps_realloc(ptr, new_size, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
}

void lodepng_free(void* ptr) {
    heap_caps_free(ptr);
}

// The #define LODEPNG_NO_COMPILE_ALLOCATORS is in CMakeLists.txt
#include "lodepng.h"

static const char* TAG = "PNG_DECODER";

uint8_t* decode_png_to_rgb888(const char* file_path, uint32_t* width, uint32_t* height) {
    unsigned char* png_file_buffer = NULL;
    size_t png_file_size = 0;

    FILE* f = fopen(file_path, "rb");
    if (!f) {
        ESP_LOGE(TAG, "fopen failed on: %s", file_path);
        return nullptr;
    }

    fseek(f, 0, SEEK_END);
    png_file_size = ftell(f);
    fseek(f, 0, SEEK_SET);

    // Allocate file buffer in PSRAM
    png_file_buffer = (unsigned char*)heap_caps_malloc(png_file_size, MALLOC_CAP_SPIRAM);
    if (!png_file_buffer) {
        ESP_LOGE(TAG, "Failed to allocate %zu bytes for file buffer", png_file_size);
        fclose(f);
        return nullptr;
    }

    if (fread(png_file_buffer, 1, png_file_size, f) != png_file_size) {
        ESP_LOGE(TAG, "Failed to read %zu bytes from file", png_file_size);
        fclose(f);
        lodepng_free(png_file_buffer);
        return nullptr;
    }
    fclose(f);
    ESP_LOGD(TAG, "File read into memory (%zu bytes). Free PSRAM: %zu", png_file_size, heap_caps_get_free_size(MALLOC_CAP_SPIRAM));

    // Decode the PNG file from memory buffer
    unsigned char* rgba_buffer = NULL;
    unsigned w = 0, h = 0;

    ESP_LOGD(TAG, "Calling lodepng_decode32...");
    unsigned error = lodepng_decode32(&rgba_buffer, &w, &h, png_file_buffer, png_file_size);
    lodepng_free(png_file_buffer); 

    if (error) {
        ESP_LOGE(TAG, "Lodepng error %u: %s", error, lodepng_error_text(error));
        // rgba_buffer should be NULL if lodepng failed, but free it just in case
        if(rgba_buffer) lodepng_free(rgba_buffer);
        return nullptr;
    }
    ESP_LOGD(TAG, "PNG to RGBA dimensions: %u x %u. Free PSRAM: %zu", w, h, heap_caps_get_free_size(MALLOC_CAP_SPIRAM));

    *width = w;
    *height = h;

    // Convert RGBA to RGB
    size_t num_pixels = (size_t)w * h;
    uint8_t* p_read = rgba_buffer;
    uint8_t* p_write = rgba_buffer;

    for (size_t i = 0; i < num_pixels; i++) {
        p_write[0] = p_read[0]; // R
        p_write[1] = p_read[1]; // G
        p_write[2] = p_read[2]; // B
        p_write += 3;
        p_read += 4;
    }

    // Shrink the buffer to the final RGB size, release unused memory
    size_t rgb_size = num_pixels * 3;
    uint8_t* rgb_buffer = (uint8_t*)heap_caps_realloc(rgba_buffer, rgb_size, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
    
    if (!rgb_buffer && rgb_size > 0) {
        ESP_LOGE(TAG, "Failed to realloc RGBA buffer to RGB size. Freeing original buffer.");
        lodepng_free(rgba_buffer); 
        return nullptr;
    }

    ESP_LOGD(TAG, "In-place RGBA->RGB conversion complete. Free PSRAM: %zu", heap_caps_get_free_size(MALLOC_CAP_SPIRAM));
    
    return rgb_buffer;
}