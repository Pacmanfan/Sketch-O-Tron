# Sketch-O-Tron — desktop build: portable core, simulator, tests.
# The ESP32 firmware is built with PlatformIO (platformio.ini).
cmake_minimum_required(VERSION 3.16)
project(SketchOTron VERSION 1.0.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_C_STANDARD 99)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)
if(NOT CMAKE_BUILD_TYPE)
  set(CMAKE_BUILD_TYPE Debug)
endif()

option(SOT_BUILD_SIMULATOR "Build the desktop simulator (needs LVGL)" ON)
option(SOT_BUILD_TESTS "Build the automated tests" ON)
# The device's LVGL pool on the host (SOT-UI-017, ADR-000224): a 32-bit build
# (pointers and LVGL's structures of the ESP32's size) with the device's
# LV_MEM_SIZE, in which the pool tests (sot_simulator_tests sim_pool_) meet
# the device's limit. Needs the compiler's 32-bit libraries (g++-multilib);
# docs/BUILD_AND_TEST.md. Not a build to run the other tests in.
option(SOT_DEVICE_POOL "32-bit build with the device's LVGL pool, for the pool tests" OFF)
if(SOT_DEVICE_POOL)
  add_compile_options(-m32)
  add_link_options(-m32)
  add_compile_definitions(SOT_LVGL_DEVICE_POOL=1)
endif()
set(SOT_LVGL_DIR "" CACHE PATH "Existing LVGL source tree (skips the download)")
set(SOT_LVGL_VERSION "v9.2.2" CACHE STRING "Pinned LVGL release")

set(SOT_WARNINGS -Wall -Wextra -Wshadow -Wconversion -Wno-sign-conversion)

# ---- Portable core (no ESP32, no LVGL, no OS dependencies) -------------------
# The core reports errors through Status values. Exceptions stay enabled only
# so that an exhausted heap (std::bad_alloc) can be caught at the task
# boundaries (core/common/guard.h) instead of terminating.
file(GLOB_RECURSE SOT_CORE_SOURCES CONFIGURE_DEPENDS ${CMAKE_SOURCE_DIR}/core/*.cpp)
# TJpgDec, in C: core/image/decode.cpp decodes baseline JPEG files with it
# (third_party/tjpgd/README.md). Third-party code: its warnings are not ours.
set(SOT_TJPGD_SOURCES ${CMAKE_SOURCE_DIR}/third_party/tjpgd/tjpgd.c)
set_source_files_properties(${SOT_TJPGD_SOURCES} PROPERTIES COMPILE_OPTIONS "-w")
add_library(sot_core STATIC ${SOT_CORE_SOURCES} ${SOT_TJPGD_SOURCES})
target_include_directories(sot_core PUBLIC ${CMAKE_SOURCE_DIR}/core)
target_include_directories(sot_core SYSTEM PRIVATE ${CMAKE_SOURCE_DIR}/third_party)
target_compile_options(sot_core PRIVATE ${SOT_WARNINGS} -fno-rtti)
target_compile_definitions(sot_core PUBLIC SOT_VERSION="${PROJECT_VERSION}")
find_package(Threads REQUIRED)
target_link_libraries(sot_core PUBLIC Threads::Threads)

# ---- Desktop support: host filesystem, HTTP/WebSocket server, PNG output -----
file(GLOB SOT_DESKTOP_SOURCES CONFIGURE_DEPENDS ${CMAKE_SOURCE_DIR}/simulator/src/platform/*.cpp)
add_library(sot_desktop STATIC ${SOT_DESKTOP_SOURCES})
target_include_directories(sot_desktop PUBLIC ${CMAKE_SOURCE_DIR}/simulator/include)
target_include_directories(sot_desktop SYSTEM PRIVATE ${CMAKE_SOURCE_DIR}/third_party)
target_compile_options(sot_desktop PRIVATE ${SOT_WARNINGS})
target_link_libraries(sot_desktop PUBLIC sot_core)

# ---- Art lab: drawings scored against their pictures, with the device's pipeline
# (REQ-CHAT-20261205-003, -008); used by tools/gallery/build_gallery.py. A tool,
# not a test: it measures, it asserts nothing.
add_executable(sot-art-lab ${CMAKE_SOURCE_DIR}/tools/art_lab/art_lab.cpp)
target_compile_options(sot-art-lab PRIVATE ${SOT_WARNINGS})
target_link_libraries(sot-art-lab PRIVATE sot_desktop)

# ---- LVGL, the touchscreen UI and the simulator ---------------------------
if(SOT_BUILD_SIMULATOR)
  include(cmake/lvgl.cmake)

  file(GLOB SOT_UI_SOURCES CONFIGURE_DEPENDS ${CMAKE_SOURCE_DIR}/ui/cyd/*.cpp)
  add_library(sot_ui STATIC ${SOT_UI_SOURCES})
  target_include_directories(sot_ui PUBLIC ${CMAKE_SOURCE_DIR}/ui)
  target_compile_options(sot_ui PRIVATE ${SOT_WARNINGS} -Wno-conversion)
  target_link_libraries(sot_ui PUBLIC sot_core sot_lvgl)

  file(GLOB SOT_SIM_SOURCES CONFIGURE_DEPENDS ${CMAKE_SOURCE_DIR}/simulator/src/*.cpp)
  list(REMOVE_ITEM SOT_SIM_SOURCES ${CMAKE_SOURCE_DIR}/simulator/src/main.cpp)
  add_library(sot_sim STATIC ${SOT_SIM_SOURCES})
  target_compile_options(sot_sim PRIVATE ${SOT_WARNINGS} -Wno-conversion)
  target_compile_definitions(sot_sim PUBLIC SOT_WEB_ROOT="${CMAKE_SOURCE_DIR}/ui/web"
                                            SOT_EXAMPLES_DIR="${CMAKE_SOURCE_DIR}/examples")
  target_link_libraries(sot_sim PUBLIC sot_ui sot_desktop)

  add_executable(sketch-o-tron-sim ${CMAKE_SOURCE_DIR}/simulator/src/main.cpp)
  target_compile_options(sketch-o-tron-sim PRIVATE ${SOT_WARNINGS})
  target_link_libraries(sketch-o-tron-sim PRIVATE sot_sim)
endif()

# ---- Tests --------------------------------------------------------------------
if(SOT_BUILD_TESTS)
  enable_testing()
  add_library(sot_test_support STATIC ${CMAKE_SOURCE_DIR}/tests/support/test_main.cpp
                                      ${CMAKE_SOURCE_DIR}/tests/support/fixtures.cpp)
  target_include_directories(sot_test_support PUBLIC ${CMAKE_SOURCE_DIR}/tests/support)
  target_compile_definitions(sot_test_support PUBLIC SOT_SOURCE_DIR="${CMAKE_SOURCE_DIR}")
  target_link_libraries(sot_test_support PUBLIC sot_desktop)
  # Heap accounting counts malloc too (tests/support/alloc_track.h): every
  # test binary is linked with --wrap for the C allocator, where the linker
  # has it (not Apple's or Microsoft's).
  if(NOT APPLE AND NOT MSVC)
    target_link_options(sot_test_support PUBLIC "LINKER:--wrap=malloc,--wrap=free,--wrap=realloc,--wrap=calloc")
    target_compile_definitions(sot_test_support PUBLIC SOT_TEST_WRAP_MALLOC=1)
  else()
    target_compile_definitions(sot_test_support PUBLIC SOT_TEST_WRAP_MALLOC=0)
  endif()

  function(sot_add_test name dir)
    file(GLOB srcs CONFIGURE_DEPENDS ${CMAKE_SOURCE_DIR}/tests/${dir}/*.cpp)
    if(NOT srcs)
      return()
    endif()
    add_executable(${name} ${srcs})
    target_compile_options(${name} PRIVATE ${SOT_WARNINGS})
    target_link_libraries(${name} PRIVATE sot_test_support ${ARGN})
    add_test(NAME ${name} COMMAND ${name})
  endfunction()

  sot_add_test(sot_unit_tests unit)
  sot_add_test(sot_integration_tests integration)
  sot_add_test(sot_image_regression image_regression)
  if(SOT_BUILD_SIMULATOR)
    sot_add_test(sot_simulator_tests simulator sot_sim)
  endif()
endif()
