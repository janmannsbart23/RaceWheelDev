# PC simulator for the dashboard GUI (src/ui) - renders screenshots of all states to sim/out/*.bmp
#   cmake -S sim -B sim/build && cmake --build sim/build -j && ./sim/build/adw_sim
# LVGL is fetched in the same version as on the ESP32-P4 (platformio.ini: lvgl/lvgl@9.2.2).
cmake_minimum_required(VERSION 3.16)
project(adw_sim C)

include(FetchContent)
set(LVGL_DIR "" CACHE PATH "vorhandener LVGL-Checkout (leer = herunterladen)")
if(LVGL_DIR)
  set(lvgl_SOURCE_DIR ${LVGL_DIR})
else()
  FetchContent_Declare(lvgl GIT_REPOSITORY https://github.com/lvgl/lvgl.git GIT_TAG v9.2.2 GIT_SHALLOW TRUE)
  FetchContent_Populate(lvgl)
endif()

set(LV_CONF_PATH ${CMAKE_CURRENT_SOURCE_DIR}/../include/lv_conf.h CACHE STRING "" FORCE)
add_compile_definitions(LV_CONF_INCLUDE_SIMPLE ADW_FW_VERSION="sim")
include_directories(${CMAKE_CURRENT_SOURCE_DIR}/../include)
add_subdirectory(${lvgl_SOURCE_DIR} lvgl)

file(GLOB UI_SRC ${CMAKE_CURRENT_SOURCE_DIR}/../src/ui/*.c
                 ${CMAKE_CURRENT_SOURCE_DIR}/../src/ui/fonts/*.c
                 ${CMAKE_CURRENT_SOURCE_DIR}/../src/ui/img/*.c
                 ${CMAKE_CURRENT_SOURCE_DIR}/../src/ui/orig/*.c)
add_executable(adw_sim sim_main.c ${UI_SRC})
target_include_directories(adw_sim PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/../src/ui)
target_compile_options(adw_sim PRIVATE -Wall -Wextra -Wno-unused-parameter)
target_link_libraries(adw_sim lvgl m)
