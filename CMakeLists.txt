cmake_minimum_required(VERSION 3.16)
project(ContractionHierarchies LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

# default to Debug (Visual Studio / Xcode choose it with --config instead)
get_property(CH_MULTI_CONFIG GLOBAL PROPERTY GENERATOR_IS_MULTI_CONFIG)
if(NOT CH_MULTI_CONFIG AND NOT CMAKE_BUILD_TYPE)
  set(CMAKE_BUILD_TYPE Debug)
endif()

if(MSVC)
  set(CH_WARNING_FLAGS /W4 /utf-8)
  set(CMAKE_CXX_FLAGS_RELEASE "/O2 /DNDEBUG")
else()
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

# core library
add_library(ch_core
  cpp/src/graph.cpp
  cpp/src/io.cpp
  cpp/src/binary_heap.cpp
  cpp/src/fibonacci_heap.cpp
  cpp/src/dijkstra.cpp
  cpp/src/astar.cpp
  cpp/src/node_ordering.cpp
  cpp/src/contraction.cpp
  cpp/src/ch_graph.cpp
  cpp/src/bidirectional_query.cpp
)
target_include_directories(ch_core PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/cpp/include)

# command-line tools
foreach(app preprocess_ch query_ch benchmark)
  add_executable(${app} cpp/apps/${app}.cpp)
  target_link_libraries(${app} PRIVATE ch_core)
endforeach()

# tests: ctest --test-dir build -C Release --output-on-failure
enable_testing()

set(CH_SAMPLES "${CMAKE_CURRENT_SOURCE_DIR}/data/samples")

# every test gets the sample data folder as its first argument
function(add_ch_test name)
  add_executable(${name} cpp/tests/${name}.cpp)
  target_link_libraries(${name} PRIVATE ch_core)
  add_test(NAME ${name} COMMAND ${name} "${CH_SAMPLES}")
endfunction()

add_ch_test(test_graph)
add_ch_test(test_heaps)
add_ch_test(test_dijkstra)
add_ch_test(test_astar)
add_ch_test(test_contraction)
add_ch_test(test_shortcut_preservation)
add_ch_test(test_ch_query)

# runs the three tools on the tiny graph (output goes to the build folder)
set(CH_TOOL_OUT "${CMAKE_CURRENT_BINARY_DIR}/tool_test_output")
file(MAKE_DIRECTORY "${CH_TOOL_OUT}")
add_test(NAME tool_preprocess_ch
         COMMAND preprocess_ch "${CH_SAMPLES}/tiny_nodes.csv" "${CH_SAMPLES}/tiny_edges.csv"
                 "${CH_TOOL_OUT}/tiny.ch")
set_tests_properties(tool_preprocess_ch PROPERTIES FIXTURES_SETUP tiny_hierarchy)
# query_ch exits with 3 if --verify finds a mismatch with Dijkstra
add_test(NAME tool_query_ch
         COMMAND query_ch "${CH_TOOL_OUT}/tiny.ch" 6100000001 6400000002
                 --route-out "${CH_TOOL_OUT}/tiny_route.csv"
                 --verify "${CH_SAMPLES}/tiny_nodes.csv" "${CH_SAMPLES}/tiny_edges.csv")
set_tests_properties(tool_query_ch PROPERTIES FIXTURES_REQUIRED tiny_hierarchy)
add_test(NAME tool_benchmark
         COMMAND benchmark "${CH_SAMPLES}/tiny_nodes.csv" "${CH_SAMPLES}/tiny_edges.csv"
                 --label tiny --queries 20 --preprocess-runs 1 --query-repeats 1
                 --out-dir "${CH_TOOL_OUT}")