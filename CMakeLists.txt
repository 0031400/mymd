cmake_minimum_required(VERSION 3.16)
project(QtTextEditor VERSION 1.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_AUTOMOC ON)

find_package(Qt6 REQUIRED COMPONENTS Widgets)

add_executable(QtTextEditor WIN32
    main.cpp
    mainwindow.h
    mainwindow.cpp
)

if(MSVC)
    target_compile_options(QtTextEditor PRIVATE /utf-8)
endif()

target_link_libraries(QtTextEditor PRIVATE Qt6::Widgets)