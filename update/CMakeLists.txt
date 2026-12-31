# The toy's update mode: makes its own Wi-Fi and takes new words from a phone. A program of its own, in its own place in
# the flash. The toy's build (../main/CMakeLists.txt) builds it too and writes it to the board.
cmake_minimum_required(VERSION 3.16)
include($ENV{IDF_PATH}/tools/cmake/project.cmake)
project(update_mode)
