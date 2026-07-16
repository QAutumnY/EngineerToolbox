cmake_minimum_required(VERSION 3.24)

project(HelloToolPlugin LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_AUTOMOC ON)

find_package(Qt6 6.8 REQUIRED COMPONENTS Core Widgets)
qt_standard_project_setup()

qt_add_plugin(HelloToolPlugin SHARED
    OUTPUT_NAME "90_hello_tool"
    HelloToolPlugin.h
    HelloToolPlugin.cpp
)

target_include_directories(HelloToolPlugin PRIVATE
    ${CMAKE_CURRENT_LIST_DIR}/../../src
)

target_link_libraries(HelloToolPlugin PRIVATE
    Qt6::Core
    Qt6::Widgets
)

if(MSVC)
    target_compile_options(HelloToolPlugin PRIVATE /W4 /permissive- /utf-8)
else()
    target_compile_options(HelloToolPlugin PRIVATE -Wall -Wextra -Wpedantic)
endif()
