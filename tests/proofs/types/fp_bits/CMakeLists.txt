# SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
cmake_minimum_required(VERSION 3.18)
project(fp_bits_replay LANGUAGES CXX)

add_executable(actual replay.cpp)
target_compile_features(actual PRIVATE cxx_std_17)
target_include_directories(actual PRIVATE "${headers}")
file(GENERATE OUTPUT "${CMAKE_BINARY_DIR}/actual-$<CONFIG>.txt" CONTENT "$<TARGET_FILE:actual>")
