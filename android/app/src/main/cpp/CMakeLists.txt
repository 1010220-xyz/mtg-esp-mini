cmake_minimum_required(VERSION 3.22)
project(mini C CXX)
set(CMAKE_CXX_STANDARD 17)
# the board's own files, used as they are
set(BOARD ${CMAKE_CURRENT_SOURCE_DIR}/../../../../../mtg_esp_mini)
add_library(mini SHARED jni.cpp app_core.cpp qrcodegen.c
            ${BOARD}/game.cpp ${BOARD}/api.cpp ${BOARD}/planes.c)
target_include_directories(mini PRIVATE ${BOARD} ${CMAKE_CURRENT_SOURCE_DIR})
# newer phones use 16 KB memory pages
target_link_options(mini PRIVATE -Wl,-z,max-page-size=16384)
