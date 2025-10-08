# CMakeLists.txt for the 'main' component

idf_component_register(
    SRCS
        "app_main.cpp"
        "img_process/sd_card_reader.cpp"
        "img_process/png_decoder.cpp"
        "offline_processor.cpp"
        "img_process/lodepng.cpp"
        "utils/camera_config.cpp"
        "stats_logger.cpp"
    INCLUDE_DIRS
        "." utils img_process
    REQUIRES
        json
        esp_psram
        esp32-camera
        fatfs
        mbedtls
    PRIV_REQUIRES
        modules
)

# This forces all source files in this component, including
# lodepng.cpp,
# to be compiled without LodePNG's default memory allocators.
target_compile_definitions(${COMPONENT_LIB} PRIVATE LODEPNG_NO_COMPILE_ALLOCATORS)