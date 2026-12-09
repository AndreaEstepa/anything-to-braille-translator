cmake_minimum_required(VERSION 3.16)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

include($ENV{IDF_PATH}/tools/cmake/project.cmake)
# Firmware version (esp_app_get_description()->version). Increase it for
# every new firmware published for OTA.
set(PROJECT_VER "1.0")
project(anything_to_braille)
