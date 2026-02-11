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
include_directories(
    "${INCLUDE_DIR}"
    "${INCLUDE_DIR}/can"
    "${INCLUDE_DIR}/core"
    "${INCLUDE_DIR}/motor"
    "${INCLUDE_DIR}/input"
    "${INCLUDE_DIR}/dds"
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
# CycloneDDS-CXX Configuration
#===============================================================================
# Search for CycloneDDS-CXX in custom location
set(CycloneDDS-CXX_ROOT "/usr/local/cyclonedds-cxx")
set(CMAKE_PREFIX_PATH "${CycloneDDS-CXX_ROOT}/lib/cmake/CycloneDDS-CXX;${CMAKE_PREFIX_PATH}")
cmake_policy(SET CMP0074 NEW)

# Find CycloneDDS-CXX package (using correct package name)
find_package(CycloneDDS-CXX REQUIRED)

if(CycloneDDS-CXX_FOUND)
    message(STATUS "Found CycloneDDS-CXX: ${CycloneDDS-CXX_VERSION}")
    message(STATUS "  Include dir: ${CycloneDDS-CXX_INCLUDE_DIR}")
    message(STATUS "  Library: ${CycloneDDS-CXX_LIBRARIES}")
else()
    message(FATAL_ERROR "CycloneDDS-CXX not found!")
endif()

# IDL Generation using idlcxx
include(${CycloneDDS-CXX_ROOT}/lib/cmake/CycloneDDS-CXX/idlcxx-config.cmake OPTIONAL)
if(NOT TARGET idlcxx)
    message(STATUS "idlcxx not available as target, using manual compilation")
endif()

# IDL file and generated directory
set(IDL_FILE "${CMAKE_CURRENT_SOURCE_DIR}/idl/gm6020_types.idl")
set(IDL_GEN_DIR "${CMAKE_CURRENT_BINARY_DIR}/idl_gen")

# Copy manual IDL header to build directory if idlcxx not available
set(IDL_GENERATED_HEADER "${IDL_GEN_DIR}/gm6020.hpp")
set(IDL_GENERATED_SOURCE "${IDL_GEN_DIR}/gm6020.cpp")

# Copy the manual header to the build directory
add_custom_command(
    OUTPUT ${IDL_GENERATED_HEADER}
    COMMAND ${CMAKE_COMMAND} -E copy
            "${CMAKE_CURRENT_SOURCE_DIR}/idl_gen/gm6020.hpp"
            "${IDL_GENERATED_HEADER}"
    DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/idl_gen/gm6020.hpp"
    COMMENT "Copying IDL header to build directory"
)

# Try to generate from IDL file if idlcxx is available
if(TARGET idlcxx)
    add_custom_command(
        OUTPUT ${IDL_GENERATED_HEADER} ${IDL_GENERATED_SOURCE}
        COMMAND ${CycloneDDS-CXX_ROOT}/bin/idlcxx
                -d ${IDL_GEN_DIR}
                ${IDL_FILE}
        DEPENDS ${IDL_FILE}
        COMMENT "Generating IDL types from ${IDL_FILE}"
        VERBATIM
    )
    message(STATUS "IDL generation enabled")
else()
    message(STATUS "Using manual IDL header (idlcxx not available)")
endif()

# Add IDL generated directory to include path
include_directories(${IDL_GEN_DIR})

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

# DDS library
add_library(dds_library STATIC
    src/dds/dds_base.cpp
    src/dds/input_node.cpp
    src/dds/control_node.cpp
    src/dds/execution_node.cpp
    ${IDL_GENERATED_HEADER}
)
target_link_libraries(dds_library PRIVATE
    CycloneDDS-CXX::ddscxx
    input_library
    motor_library
    can_library
    core_library
)
target_include_directories(dds_library PRIVATE
    ${IDL_GEN_DIR}
    ${CycloneDDS-CXX_ROOT}/include/ddscxx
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
target_link_libraries(gm6020_control PRIVATE
    motor_library
    can_library
    core_library
    Threads::Threads
)

#===============================================================================
# DDS Executables
#===============================================================================

# DDS Main executable (combines all nodes)
add_executable(gm6020_dds_node
    dds_main.cpp
)
target_link_libraries(gm6020_dds_node PRIVATE
    dds_library
    input_library
    motor_library
    can_library
    core_library
    Threads::Threads
    CycloneDDS-CXX::ddscxx
)

#===============================================================================
# DDS Tests
#===============================================================================

add_executable(test_dds_nodes tests/test_dds_nodes.cpp)
target_link_libraries(test_dds_nodes PRIVATE
    dds_library
    input_library
    motor_library
    can_library
    core_library
    GTest::gtest_main
    Threads::Threads
)

# Tests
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

# Include GoogleTest for discover_tests
include(GoogleTest)
gtest_discover_tests(test_dds_nodes)
gtest_discover_tests(test_pid)
gtest_discover_tests(test_motor_manager)

# Print configuration
message(STATUS "")
message(STATUS "GM6020 C++ Configuration:")
message(STATUS "  Build type: ${CMAKE_BUILD_TYPE}")
message(STATUS "  C++ standard: ${CMAKE_CXX_STANDARD}")
message(STATUS "  Include dir: ${INCLUDE_DIR}")
message(STATUS "")
