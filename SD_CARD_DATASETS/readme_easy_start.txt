copy all those folders in an SD card <=16GB. Mount to esp32-cam.

goto esp32-face-detect-websocket-client and insert your wifi credentials in utils/secret.h
run the project: idf.py -p COMXX fullclean build flash monitor
when it fiishes, compare the new logs with the ones inside the ACTIVE_FOLDER
