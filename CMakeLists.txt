cmake_minimum_required(VERSION 3.16)
project(TableTennisFreestyle LANGUAGES CXX)

add_executable(table-tennis src/main.cpp)
target_compile_features(table-tennis PRIVATE cxx_std_17)

if(MSVC)
    target_compile_options(table-tennis PRIVATE /W4)
else()
    target_compile_options(table-tennis PRIVATE -Wall -Wextra -pedantic)
endif()
