cmake_minimum_required(VERSION 3.16)

project(syn)

set(CMAKE_CXX_STANDARD 17)

include_directories(include)

add_executable(syn
    src/main.cpp
)