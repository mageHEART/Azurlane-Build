cmake_minimum_required(VERSION 3.18.1)
project(alas CXX)

add_library(alas SHARED alas.cpp)

target_link_libraries(alas
    log
    android
)

target_compile_options(alas PRIVATE -O2 -fvisibility=hidden)
target_link_options(alas PRIVATE -Wl,--exclude-libs,ALL)
