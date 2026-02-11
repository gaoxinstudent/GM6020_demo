cmake_minimum_required(VERSION 3.10)
project(GM6020_CPP VERSION 1.0.0 LANGUAGES CXX)

# C++ Standard
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

# Build Type
if(NOT CMAKE_BUILD_TYPE)
    set(CMAKE_BUILD_TYPE Release)
endif()

# Include directories
set(INCLUDE_DIR "${CMAKE_CURRENT_SOURCE_DIR}/include")
set(CycloneDDS_ROOT "/usr/local/cyclonedds")
set(CycloneDDS-CXX_ROOT "/usr/local/cyclonedds-cxx")
include_directories(
    "${INCLUDE_DIR}"
    "${INCLUDE_DIR}/can"
    "${INCLUDE_DIR}/core"
    "${INCLUDE_DIR}/motor"
    "${INCLUDE_DIR}/input"
    "${CycloneDDS_ROOT}/include"
    "${CycloneDDS-CXX_ROOT}/include/ddscxx"
)

# Link directories for CycloneDDS
link_directories(
    "${CycloneDDS_ROOT}/lib"
    "${CycloneDDS-CXX_ROOT}/lib"
)

# Enable testing
enable_testing()

# Fetch GoogleTest
include(FetchContent)
FetchContent_Declare(
    googletest
    GIT_REPOSITORY https://github.com/google/googletest.git
    GIT_TAG v1.14.0
)
FetchContent_MakeAvailable(googletest)

#===============================================================================
# Libraries
#===============================================================================

# CAN library
add_library(can_library STATIC
    src/can/can_factory.cpp
)

# Core library
add_library(core_library STATIC
    src/core/pid_controller.cpp
)

# Motor library
add_library(motor_library STATIC
    src/motor/motor_manager.cpp
)

# Input library
add_library(input_library STATIC
    src/input/mouse_input.cpp
    src/input/mouse_motor_control.cpp
)

# DDS library (CycloneDDS-CXX implementation)
add_library(dds_library STATIC
    src/dds/dds_base.cpp
    src/dds/input_node.cpp
    src/dds/control_node.cpp
    src/dds/execution_node.cpp
    include/dds/idl/gm6020_types.cpp
)
target_include_directories(dds_library PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/include")
target_link_libraries(dds_library PRIVATE
    ddscxx
    ddsc
)

# Find pthread
find_package(Threads REQUIRED)

# Main executable
add_executable(gm6020_control
    main.cpp
)

# Mouse demo executable
add_executable(mouse_demo
    mouse_demo.cpp
)
target_link_libraries(mouse_demo PRIVATE
    input_library
)

# Mouse motor demo executable
add_executable(mouse_motor_demo
    mouse_motor_demo.cpp
)
target_link_libraries(mouse_motor_demo PRIVATE
    input_library
    motor_library
    can_library
    core_library
    Threads::Threads
)

# DDS main executable
add_executable(dds_main
    src/dds_main.cpp
)
target_link_libraries(dds_main PRIVATE
    dds_library
    input_library
    motor_library
    can_library
    core_library
    ddscxx
    ddsc
    Threads::Threads
)

# ========== 独立节点可执行文件 ==========

# InputNode - 独立运行
add_executable(input_node src/dds/input_node_main.cpp)
target_link_libraries(input_node PRIVATE
    dds_library
    input_library
    ddscxx
    ddsc
    Threads::Threads
)

# ControlNode - 独立运行
add_executable(control_node src/dds/control_node_main.cpp)
target_link_libraries(control_node PRIVATE
    dds_library
    core_library
    ddscxx
    ddsc
    Threads::Threads
)

# ExecutionNode - 独立运行
add_executable(execution_node src/dds/execution_node_main.cpp)
target_link_libraries(execution_node PRIVATE
    dds_library
    motor_library
    can_library
    core_library
    ddscxx
    ddsc
    Threads::Threads
)

target_link_libraries(gm6020_control PRIVATE
    motor_library
    can_library
    core_library
    Threads::Threads
)

#===============================================================================
# Tests
#===============================================================================

add_executable(test_pid tests/test_pid.cpp)
target_link_libraries(test_pid PRIVATE
    core_library
    can_library
    GTest::gtest_main
)

add_executable(test_motor_manager tests/test_motor_manager.cpp)
target_link_libraries(test_motor_manager PRIVATE
    motor_library
    can_library
    core_library
    GTest::gtest_main
)

include(GoogleTest)
gtest_discover_tests(test_pid)
gtest_discover_tests(test_motor_manager)

# Print configuration
message(STATUS "")
message(STATUS "GM6020 C++ Configuration:")
message(STATUS "  Build type: ${CMAKE_BUILD_TYPE}")
message(STATUS "  C++ standard: ${CMAKE_CXX_STANDARD}")
message(STATUS "  Include dir: ${INCLUDE_DIR}")
message(STATUS "")
