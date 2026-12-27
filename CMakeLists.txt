cmake_minimum_required(VERSION 3.24)
project(Pacman VERSION 2.0.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
  set(CMAKE_BUILD_TYPE Release)
endif()
option(PACMAN_SANITIZE "Build with AddressSanitizer and UBSan" OFF)

# Uses an installed SDL if there is one, otherwise downloads and builds it.
find_package(SDL3 3.4 CONFIG QUIET)
if(NOT SDL3_FOUND)
  include(FetchContent)
  set(SDL_SHARED OFF)
  set(SDL_STATIC ON)
  FetchContent_Declare(SDL3
    URL https://github.com/libsdl-org/SDL/archive/refs/tags/release-3.4.22.tar.gz)
  FetchContent_MakeAvailable(SDL3)
endif()

add_library(project_options INTERFACE)
if(MSVC)
  target_compile_options(project_options INTERFACE /W4 /utf-8)
else()
  target_compile_options(project_options INTERFACE -Wall -Wextra -Wconversion -Wshadow)
  if(PACMAN_SANITIZE)
    target_compile_options(project_options INTERFACE -fsanitize=address,undefined -fno-sanitize-recover=all)
    target_link_options(project_options INTERFACE -fsanitize=address,undefined)
  endif()
endif()

# The rules of the game. Knows nothing about SDL.
add_library(core STATIC src/core/maze.cpp src/core/game.cpp src/core/high_scores.cpp)
target_include_directories(core PUBLIC src)
target_link_libraries(core PUBLIC project_options)

add_library(app STATIC src/app/app.cpp src/app/audio.cpp src/app/renderer.cpp)
target_link_libraries(app PUBLIC core SDL3::SDL3)

add_executable(pacman WIN32 src/app/main.cpp)
target_link_libraries(pacman PRIVATE app)
add_custom_command(TARGET pacman POST_BUILD
  COMMAND ${CMAKE_COMMAND} -E copy_directory
    ${CMAKE_SOURCE_DIR}/assets $<TARGET_FILE_DIR:pacman>/assets)

enable_testing()
add_executable(core_test tests/core_test.cpp)
target_link_libraries(core_test PRIVATE core)
add_test(NAME core COMMAND core_test)
add_executable(app_test tests/app_test.cpp)
target_link_libraries(app_test PRIVATE app)
add_test(NAME quit COMMAND app_test ${CMAKE_SOURCE_DIR}/assets quit)
add_test(NAME score COMMAND app_test ${CMAKE_SOURCE_DIR}/assets score)
set_tests_properties(core quit score PROPERTIES TIMEOUT 30)
