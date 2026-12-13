cmake_minimum_required(VERSION 3.28)
project(antimony VERSION 1.0.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_CXX_SCAN_FOR_MODULES OFF)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

find_package(Threads REQUIRED)

set(ANTIMONY_IS_TOP_LEVEL ${PROJECT_IS_TOP_LEVEL})
# The decoder compares build IDs, which not every toolchain adds by default.
if(PROJECT_IS_TOP_LEVEL)
  add_link_options(-Wl,--build-id)
endif()
option(ANTIMONY_BUILD_TOOLS "Build Antimony CLI tools (decoder)" ${ANTIMONY_IS_TOP_LEVEL})
option(ANTIMONY_BUILD_EXAMPLES "Build Antimony examples" ${ANTIMONY_IS_TOP_LEVEL})
option(ANTIMONY_BUILD_TESTS "Build Antimony unit tests" ${ANTIMONY_IS_TOP_LEVEL})
option(ANTIMONY_BUILD_AMALGAMATE_TESTS "Build tests against dist/ amalgamated headers" OFF)

if(ANTIMONY_IS_TOP_LEVEL)
  set(CMAKE_RUNTIME_OUTPUT_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}/output")
  set(CMAKE_LIBRARY_OUTPUT_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}/.bin")
  set(CMAKE_ARCHIVE_OUTPUT_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}/.bin")
endif()

# --- Header-only libraries ---

# sb::types
add_library(antimony-types INTERFACE)
target_include_directories(antimony-types INTERFACE
  $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/libs/types/include>
  $<INSTALL_INTERFACE:include>
)
target_compile_features(antimony-types INTERFACE cxx_std_23)
target_link_libraries(antimony-types INTERFACE Threads::Threads)
add_library(sb::types ALIAS antimony-types)

# sb::meta
add_library(antimony-meta INTERFACE)
target_include_directories(antimony-meta INTERFACE
  $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/libs/meta/include>
  $<INSTALL_INTERFACE:include>
)
target_compile_features(antimony-meta INTERFACE cxx_std_23)
add_library(sb::meta ALIAS antimony-meta)

# sb::container
add_library(antimony-container INTERFACE)
target_include_directories(antimony-container INTERFACE
  $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/libs/container/include>
  $<INSTALL_INTERFACE:include>
)
target_compile_features(antimony-container INTERFACE cxx_std_23)
target_link_libraries(antimony-container INTERFACE Threads::Threads)
add_library(sb::container ALIAS antimony-container)

# sb::logger
add_library(antimony-logger INTERFACE)
target_include_directories(antimony-logger INTERFACE
  $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/libs/logger/include>
  $<INSTALL_INTERFACE:include>
)
target_compile_features(antimony-logger INTERFACE cxx_std_23)
target_link_libraries(antimony-logger INTERFACE sb::types sb::meta sb::container)
add_library(sb::logger ALIAS antimony-logger)

# sb::event (and sb::system alias)
add_library(antimony-event INTERFACE)
target_include_directories(antimony-event INTERFACE
  $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/libs/event/include>
  $<INSTALL_INTERFACE:include>
)
target_compile_features(antimony-event INTERFACE cxx_std_23)
target_link_libraries(antimony-event INTERFACE sb::types sb::logger)
add_library(sb::event ALIAS antimony-event)
add_library(sb::system ALIAS antimony-event)

# Umbrella target: sb::antimony
add_library(antimony INTERFACE)
target_link_libraries(antimony INTERFACE sb::types sb::meta sb::container sb::logger sb::event)
add_library(sb::antimony ALIAS antimony)

# --- CLI tools ---
if(ANTIMONY_BUILD_TOOLS)
  add_executable(decoder libs/logger/tools/decoder.cpp)
  target_link_libraries(decoder PRIVATE sb::logger)
endif()
include(cmake/SbLoggerDictionary.cmake)

# --- Examples ---
if(ANTIMONY_BUILD_EXAMPLES)
  add_subdirectory(libs/types/examples)
  add_subdirectory(libs/meta/examples)
  add_subdirectory(libs/container/examples)
  add_subdirectory(libs/logger/examples)
  add_subdirectory(libs/event/examples)
endif()

# --- Tests ---
if(ANTIMONY_BUILD_TESTS OR ANTIMONY_BUILD_AMALGAMATE_TESTS)
  enable_testing()
  add_subdirectory(tests)
endif()
