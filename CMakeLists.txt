cmake_minimum_required(VERSION 3.24)
project(artEngine VERSION 0.1.0 LANGUAGES CXX)

# Enforce the baseline on every first-party target.
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

if(MSVC AND MSVC_VERSION LESS 1930)
    message(FATAL_ERROR "artEngine requires MSVC 19.30 or newer.")
elseif(CMAKE_CXX_COMPILER_ID STREQUAL "GNU" AND CMAKE_CXX_COMPILER_VERSION VERSION_LESS 11)
    message(FATAL_ERROR "artEngine requires GCC 11 or newer.")
elseif(CMAKE_CXX_COMPILER_ID MATCHES "Clang" AND CMAKE_CXX_COMPILER_VERSION VERSION_LESS 14)
    message(FATAL_ERROR "artEngine requires Clang 14 or newer.")
endif()

option(ART_ENABLE_ENGINE "Configure the planned engine module scaffolding" OFF)
include(CTest)
include(cmake/ArtDependencies.cmake)
include(cmake/ArtModule.cmake)

add_subdirectory(libs/core)
add_subdirectory(libs/diagnostics)
add_subdirectory(libs/task-core)
add_subdirectory(libs/task-executors)

if(ART_ENABLE_ENGINE)
    add_subdirectory(libs/asset-core)
    add_subdirectory(libs/scene-core)
    add_subdirectory(libs/rhi)
    add_subdirectory(libs/gpu-memory)
    add_subdirectory(libs/engine-command)
    add_subdirectory(libs/render-graph)
    add_subdirectory(engine/animation)
    add_subdirectory(engine/world-streaming)
    add_subdirectory(engine/neural-runtime)
    add_subdirectory(engine/renderer)
    add_subdirectory(engine/engine-runtime)
endif()

if(BUILD_TESTING)
    add_subdirectory(tests)
endif()

# No dependency downloader is invoked by either configuration.

include(cmake/ArtArchitecture.cmake)
art_validate_architecture("${PROJECT_SOURCE_DIR}"
    "${PROJECT_SOURCE_DIR}/docs/architecture/modules.json")

option(ART_BUILD_TASK_BENCHMARKS "Build standalone CPU task benchmarks" OFF)
if(ART_BUILD_TASK_BENCHMARKS)
    add_subdirectory(examples/task-benchmark)
endif()
include("${PROJECT_SOURCE_DIR}/cmake/ArtArchitecture.cmake")
art_validate_architecture("${PROJECT_SOURCE_DIR}" "${PROJECT_SOURCE_DIR}/docs/architecture/modules.json")