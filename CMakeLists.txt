cmake_minimum_required(VERSION 3.21)
project(laser-cam VERSION 0.1.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTORCC ON)
set(CMAKE_AUTOUIC ON)

if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
    add_compile_options(-Wall -Wextra -Wpedantic)
endif()

find_package(Qt6 6.4 REQUIRED COMPONENTS Concurrent Widgets SerialPort Svg Test)

add_library(laser_core
    src/core/geometry.cpp
    src/core/bitmap_tracer.cpp
    src/core/gcode.cpp
)
target_include_directories(laser_core PUBLIC src)
target_link_libraries(laser_core PUBLIC Qt6::Gui)

add_executable(laser-cam
    src/app/main.cpp
    src/app/mainwindow.cpp
    src/app/canvas_widget.cpp
    src/app/grbl_controller.cpp
)
target_include_directories(laser-cam PRIVATE src)
target_link_libraries(laser-cam PRIVATE
    laser_core Qt6::Concurrent Qt6::Widgets Qt6::SerialPort Qt6::Svg
)

enable_testing()
add_executable(laser_core_tests tests/core_tests.cpp)
target_link_libraries(laser_core_tests PRIVATE laser_core Qt6::Test)
add_test(NAME laser_core_tests COMMAND laser_core_tests)
