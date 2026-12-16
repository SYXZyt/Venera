cmake_minimum_required(VERSION 3.20)
project(Venera)

set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

if(MSVC AND CMAKE_CXX_COMPILER_VERSION VERSION_LESS "19.44")
    message(FATAL_ERROR
        "Venera requires MSVC toolset 14.44 or newer (found cl.exe ${CMAKE_CXX_COMPILER_VERSION}, "
        "which corresponds to an older toolset). Reconfigure with toolset 14.44+ active.")
endif()

set(LIBRARY_OUTPUT_PATH "${CMAKE_BINARY_DIR}/bin")
set(EXECUTABLE_OUTPUT_PATH "${CMAKE_BINARY_DIR}/bin")

find_package(LLVM REQUIRED CONFIG)
message(STATUS "Found LLVM ${LLVM_PACKAGE_VERSION}")
message(STATUS "Using LLVMConfig.cmake in: ${LLVM_DIR}")

if(MSVC AND NOT LLVM_BUILD_TYPE STREQUAL "Debug")
    set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreadedDLL")
    add_compile_definitions(_ITERATOR_DEBUG_LEVEL=0)
endif()

enable_testing()

add_subdirectory(venera)
add_subdirectory(tests)
