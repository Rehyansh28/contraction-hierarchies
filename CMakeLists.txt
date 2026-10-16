cmake_minimum_required(VERSION 3.16)
project(ContractionHierarchies LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

# default to Debug
get_property(CH_MULTI_CONFIG GLOBAL PROPERTY GENERATOR_IS_MULTI_CONFIG)
if(NOT CH_MULTI_CONFIG AND NOT CMAKE_BUILD_TYPE)
  set(CMAKE_BUILD_TYPE Debug)
endif()

if(MSVC)
  set(CH_WARNING_FLAGS /W4 /utf-8)
  set(CMAKE_CXX_FLAGS_RELEASE "/O2 /DNDEBUG")
else()
  # GCC / Clang
  set(CH_WARNING_FLAGS -Wall -Wextra -Wpedantic)
  set(CMAKE_CXX_FLAGS_RELEASE "-O2 -DNDEBUG")
endif()
add_compile_options(${CH_WARNING_FLAGS})

# flags are saved here for python/machine_specs.py
file(WRITE "${CMAKE_BINARY_DIR}/build_flags.txt"
  "compiler=${CMAKE_CXX_COMPILER_ID} ${CMAKE_CXX_COMPILER_VERSION}\n"
  "generator=${CMAKE_GENERATOR}\n"
  "base_flags=${CMAKE_CXX_FLAGS}\n"
  "release_flags=${CMAKE_CXX_FLAGS_RELEASE}\n"
  "debug_flags=${CMAKE_CXX_FLAGS_DEBUG}\n"
  "warning_flags=${CH_WARNING_FLAGS}\n"
  "cxx_standard=${CMAKE_CXX_STANDARD}\n")

add_library(ch_core
  cpp/src/graph.cpp
  cpp/src/io.cpp
)
target_include_directories(ch_core PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/cpp/include)