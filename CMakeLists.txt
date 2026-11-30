cmake_minimum_required(VERSION 3.16)
project(CPULoadBalancerV3 VERSION 1.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTOUIC ON)
set(CMAKE_AUTORCC ON)

find_package(Qt6 REQUIRED COMPONENTS Widgets)

add_executable(CPULoadBalancer
    src/main.cpp
    src/mainwindow.cpp
    src/engine.cpp
    include/mainwindow.h
    include/engine.h
    include/task.h
)

target_include_directories(CPULoadBalancer PRIVATE include)
target_link_libraries(CPULoadBalancer PRIVATE Qt6::Widgets)

if (MSVC)
    target_compile_options(CPULoadBalancer PRIVATE /W4)
else()
    target_compile_options(CPULoadBalancer PRIVATE -Wall -Wextra -Wpedantic)
endif()
