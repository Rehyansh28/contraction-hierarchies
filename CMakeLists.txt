cmake_minimum_required(VERSION 3.10)
project(contraction_hierarchies CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

add_library(ch_core
    cpp/src/graph.cpp
)

target_include_directories(ch_core PUBLIC cpp/include)