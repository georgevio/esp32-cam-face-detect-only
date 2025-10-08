// camera_config.cpp

#include "camera_config.h"
#include "esp_log.h"
#include "esp_camera.h"
#include "config.h" // To get the MANUAL_CAMERA_TUNING flag

static const char* TAG = "CAMCFG";

void apply_camera_settings() {
#if MANUAL_CAMERA_TUNING
    sensor_t *s = esp_camera_sensor_get();
    if (s == NULL) {
        ESP_LOGE(TAG, "Failed to get camera sensor instance. Camera may not be initialized.");
        return;
    }

    ESP_LOGW(TAG, "Applying manual camera settings...");
    
    // --- GAIN & EXPOSURE ---
    s->set_gain_ctrl(s, 0);      // Auto gain OFF
    s->set_agc_gain(s, 1);       // Manual gain (0-30)
    s->set_exposure_ctrl(s, 0);  // Auto exposure OFF
    s->set_aec_value(s, 200);    // Manual exposure (0-1200)

    // --- WHITE BALANCE ---
    s->set_awb_gain(s, 0);       // Auto White Balance OFF
    s->set_wb_mode(s, 0);        // White balance mode (0-4: auto, sunny, cloudy, office, home)

    // --- IMAGE QUALITY & EFFECTS ---
    s->set_brightness(s, 0);     // -2 to 2
    s->set_contrast(s, 0);       // -2 to 2
    s->set_saturation(s, 0);     // -2 to 2
    s->set_sharpness(s, 0);      // -2 to 2
    s->set_special_effect(s, 0); // 0-6 (No Effect, Negative, Grayscale, etc.)

    // --- LENS & FORMATTING ---
    s->set_lenc(s, 1);           // Lens correction ON
    s->set_hmirror(s, 0);        // Horizontal mirror OFF
    s->set_vflip(s, 0);          // Vertical flip OFF
#else
    ESP_LOGI(TAG, "Using automatic camera settings.");
#endif
}