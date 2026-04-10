cmake_minimum_required(VERSION 3.10)
project(mini-redis)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED True)

add_executable(mini-redis src/main.cpp)