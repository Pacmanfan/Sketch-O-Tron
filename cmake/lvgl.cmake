# LVGL for the desktop build. The version is pinned (SOT_LVGL_VERSION) and
# matches lib_deps in platformio.ini. Only the library sources are compiled
# (no examples or demos); the configuration is ui/cyd/lv_conf.h, shared with
# the firmware.
if(SOT_LVGL_DIR)
  set(lvgl_SOURCE_DIR ${SOT_LVGL_DIR})
else()
  include(FetchContent)
  FetchContent_Declare(lvgl
    GIT_REPOSITORY https://github.com/lvgl/lvgl.git
    GIT_TAG ${SOT_LVGL_VERSION}
    GIT_SHALLOW TRUE)
  FetchContent_GetProperties(lvgl)
  if(NOT lvgl_POPULATED)
    FetchContent_Populate(lvgl)
  endif()
endif()

file(GLOB_RECURSE SOT_LVGL_SOURCES ${lvgl_SOURCE_DIR}/src/*.c)
add_library(sot_lvgl STATIC ${SOT_LVGL_SOURCES})
target_include_directories(sot_lvgl SYSTEM PUBLIC ${lvgl_SOURCE_DIR} ${lvgl_SOURCE_DIR}/src)
target_include_directories(sot_lvgl PUBLIC ${CMAKE_SOURCE_DIR}/ui/cyd)
target_compile_definitions(sot_lvgl PUBLIC LV_CONF_INCLUDE_SIMPLE SOT_DESKTOP=1)
target_compile_options(sot_lvgl PRIVATE -w -O2)
if(NOT SOT_DEVICE_POOL)   # the device-pool build is headless: no 32-bit X11 is asked for
  find_package(X11)
endif()
if(X11_FOUND)
  target_compile_definitions(sot_lvgl PUBLIC SOT_HAVE_X11=1)
  target_link_libraries(sot_lvgl PUBLIC ${X11_LIBRARIES})
  target_include_directories(sot_lvgl SYSTEM PUBLIC ${X11_INCLUDE_DIR})
endif()
target_link_libraries(sot_lvgl PUBLIC m)
