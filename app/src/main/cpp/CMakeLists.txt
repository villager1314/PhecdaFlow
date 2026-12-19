cmake_minimum_required(VERSION 3.22)
project(phecda LANGUAGES CXX)
add_library(phecda SHARED probe.cpp)
target_link_libraries(phecda neuralnetworks)
