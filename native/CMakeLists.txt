cmake_minimum_required(VERSION 3.15)
project(lok_wrapper C)

# Set C standard
set(CMAKE_C_STANDARD 11)
set(CMAKE_C_STANDARD_REQUIRED ON)

# ============================================================================
# Find LibreOfficeKit Headers
# ============================================================================

find_path(LOK_INCLUDE_DIR 
    NAMES LibreOfficeKit/LibreOfficeKit.h
    PATHS
        /usr/include
        /usr/local/include
        ${CMAKE_CURRENT_SOURCE_DIR}/../assets/libreoffice/instdir/include
        ${CMAKE_CURRENT_SOURCE_DIR}/../../core/include
    DOC "LibreOfficeKit include directory"
)

if(NOT LOK_INCLUDE_DIR)
    message(FATAL_ERROR 
        "LibreOfficeKit headers not found!\n"
        "Please install: sudo apt install libreofficekit-dev"
    )
endif()

message(STATUS "✓ Found LibreOfficeKit headers: ${LOK_INCLUDE_DIR}")

# ============================================================================
# Build Wrapper Library
# ============================================================================

add_library(lok_wrapper SHARED
    wrapper.c
    wrapper.h
)

target_include_directories(lok_wrapper PRIVATE
    ${LOK_INCLUDE_DIR}
)

# Define LOK_USE_UNSTABLE_API at compile time
target_compile_definitions(lok_wrapper PRIVATE
    LOK_USE_UNSTABLE_API
)

# Compiler flags
target_compile_options(lok_wrapper PRIVATE
    -Wall
    -Wextra
    -Wno-unused-parameter
    $<$<CONFIG:Debug>:-g -O0>
    $<$<CONFIG:Release>:-O3>
)

# Set output properties
set_target_properties(lok_wrapper PROPERTIES
    OUTPUT_NAME "lok_wrapper"
    PREFIX "lib"
    SUFFIX ".so"
    POSITION_INDEPENDENT_CODE ON
)

# ============================================================================
# Installation
# ============================================================================

install(TARGETS lok_wrapper
    LIBRARY DESTINATION lib
)

# ============================================================================
# Test Executable (Optional)
# ============================================================================

add_executable(test_wrapper test.c)

target_link_libraries(test_wrapper PRIVATE lok_wrapper)

target_include_directories(test_wrapper PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}
)

# Don't install test executable

message(STATUS "==========================================")
message(STATUS "Build Configuration")
message(STATUS "==========================================")
message(STATUS "Language:         C11")
message(STATUS "Build type:       ${CMAKE_BUILD_TYPE}")
message(STATUS "LOK headers:      ${LOK_INCLUDE_DIR}")
message(STATUS "Output:           liblok_wrapper.so")
message(STATUS "==========================================")