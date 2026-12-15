cmake_minimum_required(VERSION 3.22.1)
project(micamnative C CXX)

add_library(micamnative SHARED kernels.cpp jni_bridge.cpp)
target_compile_features(micamnative PRIVATE cxx_std_17)
target_link_libraries(micamnative log)
