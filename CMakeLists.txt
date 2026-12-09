cmake_minimum_required(VERSION 3.16)
project(E46Tools LANGUAGES CXX)

add_executable(ms42_decode scripts/ms42_decode.cpp)
target_compile_features(ms42_decode PRIVATE cxx_std_17)
target_include_directories(ms42_decode PRIVATE include)
