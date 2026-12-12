cmake_minimum_required(VERSION 3.16)
include($ENV{IDF_PATH}/tools/cmake/project.cmake)
project(xmas_train)
littlefs_create_partition_image(audio data FLASH_IN_PROJECT)
