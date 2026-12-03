cmake_minimum_required(VERSION 3.16)
project(NodesEngine VERSION 0.3 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
  set(CMAKE_BUILD_TYPE Release)
endif()
# Apple Silicon + Intel in one binary
set(CMAKE_OSX_ARCHITECTURES "arm64;x86_64" CACHE STRING "")

# --- engine library (no dependencies; the JUCE plugin links this) ---
add_library(nodes_engine STATIC
  src/Theory.cpp
  src/Json.cpp
  src/Profile.cpp
  src/Progression.cpp
  src/Voicing.cpp
  src/Generator.cpp
  src/MidiFile.cpp)
target_include_directories(nodes_engine PUBLIC include)
if(MSVC)
  target_compile_options(nodes_engine PRIVATE /W4 /utf-8)
else()
  target_compile_options(nodes_engine PRIVATE -Wall -Wextra)
endif()

# --- command-line test tool ---
add_executable(nodes_cli tools/nodes_cli.cpp)
target_link_libraries(nodes_cli PRIVATE nodes_engine)
if(MSVC)
  target_compile_options(nodes_cli PRIVATE /utf-8)
endif()

# copy the profile JSONs next to the executable
add_custom_command(TARGET nodes_cli POST_BUILD
  COMMAND ${CMAKE_COMMAND} -E copy_directory
          ${CMAKE_CURRENT_SOURCE_DIR}/profiles $<TARGET_FILE_DIR:nodes_cli>/profiles)
