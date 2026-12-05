cmake_minimum_required(VERSION 3.22)
project(Wildpanel VERSION 0.1.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
if(APPLE)
  set(CMAKE_OSX_DEPLOYMENT_TARGET "11.0" CACHE STRING "")
endif()

option(WP_BUILD_PLUGIN "Build the JUCE plugin" ON)
option(WP_BUILD_TESTS "Build DSP core tests" ON)
option(WP_COPY_PLUGIN "Copy the built plugin into the system plugin folders" OFF)

# ---- JUCE-free DSP core
add_library(wp_core STATIC
  core/src/Engine.cpp
  core/src/Modules.cpp
  core/src/Scala.cpp)
target_include_directories(wp_core PUBLIC core/include)
set_target_properties(wp_core PROPERTIES POSITION_INDEPENDENT_CODE ON)
if(NOT MSVC)
  target_compile_options(wp_core PRIVATE -Wall -Wextra)
endif()

if(WP_BUILD_TESTS)
  enable_testing()
  add_executable(wp_tests tests/test_main.cpp)
  target_link_libraries(wp_tests PRIVATE wp_core)
  target_compile_definitions(wp_tests PRIVATE WP_SCALES_DIR="${CMAKE_CURRENT_SOURCE_DIR}/scales")
  add_test(NAME wp_tests COMMAND wp_tests)
endif()

if(WP_BUILD_PLUGIN)
  # Uses JUCE from FetchContent; point FETCHCONTENT_SOURCE_DIR_JUCE at a local
  # checkout to avoid the download.
  include(FetchContent)
  FetchContent_Declare(JUCE
    GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
    GIT_TAG 8.0.9
    GIT_SHALLOW ON)
  FetchContent_MakeAvailable(JUCE)
  add_subdirectory(plugin)
endif()

option(WP_BUILD_HOSTTEST "Build the headless VST3 host test" OFF)
if(WP_BUILD_PLUGIN AND WP_BUILD_HOSTTEST)
  add_subdirectory(tools/hosttest)
endif()
