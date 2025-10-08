#pragma once

#include <stdint.h>

uint8_t* decode_png_to_rgb888(const char* file_path, uint32_t* width, uint32_t* height);
