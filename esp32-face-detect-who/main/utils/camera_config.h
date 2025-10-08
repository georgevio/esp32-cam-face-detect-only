// camera_config.h

#ifndef CAMERA_CONFIG_H
#define CAMERA_CONFIG_H

/**
 * @brief manual vs automatic settings to the camera sensor.
 * from the MANUAL_CAMERA_TUNING in config.h.
 * Settings seem to seriously affect the face detection performance.
 * It must be called AFTER the camera is initialized.
 */
void apply_camera_settings();

#endif // CAMERA_CONFIG_H