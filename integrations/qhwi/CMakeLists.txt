if(NOT WIN32)
    return()
endif()

set(ART_QHWI_ROOT "${PROJECT_SOURCE_DIR}/third_party/qhwi")
set(ART_QHWI_PACKAGES "${PROJECT_SOURCE_DIR}/third_party/packages")
set(ART_QHWI_EXTRACTED "${CMAKE_BINARY_DIR}/_deps/qhwi-packages")
foreach(package IN ITEMS Microsoft.Direct3D.D3D12.1.618.4 WinPixEventRuntime.1.0.231030001)
    if(NOT EXISTS "${ART_QHWI_EXTRACTED}/${package}")
        file(ARCHIVE_EXTRACT INPUT "${ART_QHWI_PACKAGES}/${package}.nupkg"
            DESTINATION "${ART_QHWI_EXTRACTED}/${package}")
    endif()
endforeach()
# FetchContent sees fixed local source trees and performs no network operation.
set(ART_QHWI_D3D12_SOURCE "${ART_QHWI_EXTRACTED}/Microsoft.Direct3D.D3D12.1.618.4")
set(ART_QHWI_PIX_SOURCE "${ART_QHWI_EXTRACTED}/WinPixEventRuntime.1.0.231030001")
set(QHWI_ENABLE_D3D12_BACKEND ON CACHE BOOL "" FORCE)
set(QHWI_ENABLE_VULKAN_BACKEND OFF CACHE BOOL "" FORCE)
set(QHWI_ENABLE_PIX_SUPPORT OFF CACHE BOOL "" FORCE)
set(QHWI_ENABLE_SER OFF CACHE BOOL "" FORCE)
set(QHWI_ENABLE_COMPRESSED_STORAGE OFF CACHE BOOL "" FORCE)
include("${CMAKE_CURRENT_SOURCE_DIR}/ViewerDependencies.cmake")
set(QHWI_ENABLE_TRACY ${ART_ENABLE_TRACY} CACHE BOOL "" FORCE)
set(QHWI_TRACY_GPU_BACKEND "dx12" CACHE STRING "" FORCE)
set(QHWI_BUILD_UNIT_TESTS OFF CACHE BOOL "" FORCE)
set(QHWI_BUILD_EXAMPLES OFF CACHE BOOL "" FORCE)
set(QHWI_BUILD_SHADERS OFF CACHE BOOL "" FORCE)
set(QHWI_DOWNLOAD_DXC OFF CACHE BOOL "" FORCE)
add_subdirectory("${ART_QHWI_ROOT}" "${CMAKE_BINARY_DIR}/third_party/qhwi")

find_program(ART_SLANGC_EXECUTABLE slangc REQUIRED)
set(ART_QHWI_SHADER_DIR "${CMAKE_CURRENT_BINARY_DIR}/shaders")
file(MAKE_DIRECTORY "${ART_QHWI_SHADER_DIR}")
add_custom_command(OUTPUT "${ART_QHWI_SHADER_DIR}/triangle_vs.dxil"
    COMMAND ${CMAKE_COMMAND} -E make_directory "${ART_QHWI_SHADER_DIR}"
    COMMAND "${ART_SLANGC_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/shaders/triangle.slang"
        -target dxil -profile sm_6_6 -entry vertexMain -stage vertex -o "${ART_QHWI_SHADER_DIR}/triangle_vs.dxil"
    DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/shaders/triangle.slang")
add_custom_command(OUTPUT "${ART_QHWI_SHADER_DIR}/triangle_ps.dxil"
    COMMAND "${ART_SLANGC_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/shaders/triangle.slang"
        -target dxil -profile sm_6_6 -entry fragmentMain -stage fragment -o "${ART_QHWI_SHADER_DIR}/triangle_ps.dxil"
    DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/shaders/triangle.slang")
add_custom_command(OUTPUT "${ART_QHWI_SHADER_DIR}/scene_vs.dxil"
    COMMAND "${ART_SLANGC_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/shaders/scene.slang"
        -target dxil -profile sm_6_6 -entry vertexMain -stage vertex -o "${ART_QHWI_SHADER_DIR}/scene_vs.dxil"
    DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/shaders/scene.slang")
add_custom_command(OUTPUT "${ART_QHWI_SHADER_DIR}/scene_ps.dxil"
    COMMAND "${ART_SLANGC_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/shaders/scene.slang"
        -target dxil -profile sm_6_6 -entry fragmentMain -stage fragment -o "${ART_QHWI_SHADER_DIR}/scene_ps.dxil"
    DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/shaders/scene.slang")
foreach(stage IN ITEMS vs ps)
    if(stage STREQUAL "vs")
        set(entry vertexMain)
        set(shader_stage vertex)
    else()
        set(entry fragmentMain)
        set(shader_stage fragment)
    endif()
    add_custom_command(OUTPUT "${ART_QHWI_SHADER_DIR}/material_${stage}.dxil"
        COMMAND "${ART_SLANGC_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/shaders/material.slang"
            -target dxil -profile sm_6_6 -entry ${entry} -stage ${shader_stage}
            -o "${ART_QHWI_SHADER_DIR}/material_${stage}.dxil"
        DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/shaders/material.slang" "${CMAKE_CURRENT_SOURCE_DIR}/shaders/camera.slang")
endforeach()
foreach(stage IN ITEMS vs ps)
    if(stage STREQUAL "vs")
        set(entry vertexMain)
        set(shader_stage vertex)
    else()
        set(entry fragmentMain)
        set(shader_stage fragment)
    endif()
    add_custom_command(OUTPUT "${ART_QHWI_SHADER_DIR}/pbr_${stage}.dxil"
        COMMAND "${ART_SLANGC_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/shaders/pbr.slang"
            -target dxil -profile sm_6_6 -entry ${entry} -stage ${shader_stage}
            -o "${ART_QHWI_SHADER_DIR}/pbr_${stage}.dxil"
        DEPENDS shaders/ambient_occlusion.slang "${CMAKE_CURRENT_SOURCE_DIR}/shaders/ltc.slang" "${CMAKE_CURRENT_SOURCE_DIR}/shaders/clusters.slang" "${CMAKE_CURRENT_SOURCE_DIR}/shaders/pbr.slang" "${CMAKE_CURRENT_SOURCE_DIR}/shaders/camera.slang" "${CMAKE_CURRENT_SOURCE_DIR}/shaders/lighting.slang" "${CMAKE_CURRENT_SOURCE_DIR}/shaders/instances.slang")
endforeach()
foreach(stage IN ITEMS vs ps)
    if(stage STREQUAL "vs")
        set(entry vertexMain)
        set(shader_stage vertex)
    else()
        set(entry fragmentMain)
        set(shader_stage fragment)
    endif()
    add_custom_command(OUTPUT "${ART_QHWI_SHADER_DIR}/overlay_${stage}.dxil"
        COMMAND "${ART_SLANGC_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/shaders/overlay.slang"
            -target dxil -profile sm_6_6 -entry ${entry} -stage ${shader_stage}
            -o "${ART_QHWI_SHADER_DIR}/overlay_${stage}.dxil"
        DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/shaders/overlay.slang" "${CMAKE_CURRENT_SOURCE_DIR}/shaders/camera.slang")
endforeach()
add_custom_target(art_qhwi_shaders DEPENDS
    "${ART_QHWI_SHADER_DIR}/triangle_vs.dxil" "${ART_QHWI_SHADER_DIR}/triangle_ps.dxil"
    "${ART_QHWI_SHADER_DIR}/scene_vs.dxil" "${ART_QHWI_SHADER_DIR}/scene_ps.dxil"
    "${ART_QHWI_SHADER_DIR}/material_vs.dxil" "${ART_QHWI_SHADER_DIR}/material_ps.dxil"
    "${ART_QHWI_SHADER_DIR}/pbr_vs.dxil" "${ART_QHWI_SHADER_DIR}/pbr_ps.dxil"
    "${ART_QHWI_SHADER_DIR}/overlay_vs.dxil" "${ART_QHWI_SHADER_DIR}/overlay_ps.dxil")

foreach(sdk_library IN ITEMS windowscodecs ole32)
    add_library(art_windows_${sdk_library} UNKNOWN IMPORTED GLOBAL)
    set_target_properties(art_windows_${sdk_library} PROPERTIES IMPORTED_LOCATION "${sdk_library}.lib")
endforeach()
add_library(art_qhwi_adapter STATIC src/QhwiAdapter.cpp src/ImageDecode.cpp src/Capabilities.cpp src/XeGtao.cpp src/AoTemporal.cpp)
target_compile_options(art_qhwi_adapter PRIVATE "/I${PROJECT_SOURCE_DIR}/third_party/xegtao")
target_include_directories(art_qhwi_adapter PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}/include")
target_compile_features(art_qhwi_adapter PUBLIC cxx_std_20)
target_link_libraries(art_qhwi_adapter PUBLIC art_core art_rhi PRIVATE qhwi art_windows_windowscodecs art_windows_ole32)
add_dependencies(art_qhwi_adapter art_qhwi_shaders)
foreach(stage IN ITEMS vs ps)
    if(stage STREQUAL "vs")
        set(entry vertexMain)
        set(shader_stage vertex)
    else()
        set(entry fragmentMain)
        set(shader_stage fragment)
    endif()
    add_custom_command(OUTPUT "${ART_QHWI_SHADER_DIR}/depth_prepass_${stage}.dxil"
        COMMAND "${ART_SLANGC_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/shaders/depth_prepass.slang"
            -target dxil -profile sm_6_6 -entry ${entry} -stage ${shader_stage}
            -o "${ART_QHWI_SHADER_DIR}/depth_prepass_${stage}.dxil"
        DEPENDS shaders/depth_prepass.slang shaders/camera.slang shaders/lighting.slang shaders/instances.slang)
endforeach()
add_custom_target(art_qhwi_depth_shaders DEPENDS "${ART_QHWI_SHADER_DIR}/depth_prepass_vs.dxil" "${ART_QHWI_SHADER_DIR}/depth_prepass_ps.dxil")
add_dependencies(art_qhwi_adapter art_qhwi_depth_shaders)
add_custom_command(OUTPUT "${ART_QHWI_SHADER_DIR}/ao.dxil"
    COMMAND "${ART_SLANGC_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/shaders/ao.slang"
        -target dxil -profile sm_6_6 -entry computeMain -stage compute -o "${ART_QHWI_SHADER_DIR}/ao.dxil"
    DEPENDS shaders/ao.slang shaders/ambient_occlusion.slang shaders/camera.slang shaders/clusters.slang)
add_custom_target(art_qhwi_ao_shaders DEPENDS "${ART_QHWI_SHADER_DIR}/ao.dxil")
add_dependencies(art_qhwi_adapter art_qhwi_ao_shaders)
add_custom_command(OUTPUT "${ART_QHWI_SHADER_DIR}/ao_filter.dxil"
    COMMAND "${ART_SLANGC_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/shaders/ao_filter.slang"
        -target dxil -profile sm_6_6 -entry computeMain -stage compute -o "${ART_QHWI_SHADER_DIR}/ao_filter.dxil"
    DEPENDS shaders/ao_filter.slang shaders/ambient_occlusion.slang shaders/camera.slang shaders/clusters.slang)
add_custom_target(art_qhwi_ao_filter_shader DEPENDS "${ART_QHWI_SHADER_DIR}/ao_filter.dxil")
add_dependencies(art_qhwi_adapter art_qhwi_ao_filter_shader)
set(xegtao_outputs)
foreach(pass IN ITEMS encode prefilter main denoise_first denoise_final resolve)
    set(source "xegtao_${pass}.slang")
    set(final 0)
    if(pass MATCHES "^denoise")
        set(source "xegtao_denoise.slang")
    endif()
    if(pass STREQUAL "denoise_final")
        set(final 1)
    endif()
    set(output "${ART_QHWI_SHADER_DIR}/xegtao_${pass}.dxil")
    add_custom_command(OUTPUT "${output}"
        COMMAND "${ART_SLANGC_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/shaders/${source}"
            -I "${PROJECT_SOURCE_DIR}/third_party/xegtao" -DXE_FINAL=${final}
            -target dxil -profile sm_6_6 -entry computeMain -stage compute -o "${output}"
        DEPENDS "shaders/${source}" shaders/xegtao_common.slang shaders/clusters.slang
            "${PROJECT_SOURCE_DIR}/third_party/xegtao/XeGTAO.h" "${PROJECT_SOURCE_DIR}/third_party/xegtao/XeGTAO.hlsli")
    list(APPEND xegtao_outputs "${output}")
endforeach()
add_custom_target(art_qhwi_xegtao_shaders DEPENDS ${xegtao_outputs})
add_dependencies(art_qhwi_adapter art_qhwi_xegtao_shaders)
add_custom_command(OUTPUT "${ART_QHWI_SHADER_DIR}/ao_temporal.dxil"
    COMMAND "${ART_SLANGC_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/shaders/ao_temporal.slang"
        -target dxil -profile sm_6_6 -entry computeMain -stage compute -o "${ART_QHWI_SHADER_DIR}/ao_temporal.dxil"
    DEPENDS shaders/ao_temporal.slang shaders/ambient_occlusion.slang shaders/camera.slang shaders/clusters.slang)
add_custom_target(art_qhwi_ao_temporal_shader DEPENDS "${ART_QHWI_SHADER_DIR}/ao_temporal.dxil")
add_dependencies(art_qhwi_adapter art_qhwi_ao_temporal_shader)
foreach(probe IN ITEMS initialize probe)
    if(probe STREQUAL "initialize")
        set(probe_entry initializeMain)
    else()
        set(probe_entry computeMain)
    endif()
    add_custom_command(OUTPUT "${ART_QHWI_SHADER_DIR}/integer_gather_${probe}.dxil"
        COMMAND "${ART_SLANGC_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/shaders/integer_gather_probe.slang"
            -target dxil -profile sm_6_6 -entry ${probe_entry} -stage compute
            -o "${ART_QHWI_SHADER_DIR}/integer_gather_${probe}.dxil"
        DEPENDS shaders/integer_gather_probe.slang)
endforeach()
add_custom_target(art_qhwi_capability_shaders DEPENDS "${ART_QHWI_SHADER_DIR}/integer_gather_initialize.dxil" "${ART_QHWI_SHADER_DIR}/integer_gather_probe.dxil")
add_dependencies(art_qhwi_adapter art_qhwi_capability_shaders)

target_compile_definitions(art_qhwi_adapter PRIVATE ART_QHWI_SHADER_DIR="${ART_QHWI_SHADER_DIR}")
add_library(art::qhwi_adapter ALIAS art_qhwi_adapter)

# Standalone CPU image checks also run when the graphics test suite is disabled.
add_executable(art_qhwi_image_check EXCLUDE_FROM_ALL ../../tests/qhwi_image_check.cpp src/ImageDecode.cpp)
target_include_directories(art_qhwi_image_check PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/src")
target_compile_features(art_qhwi_image_check PRIVATE cxx_std_20)
target_compile_definitions(art_qhwi_image_check PRIVATE ART_IMAGE_FIXTURE="${PROJECT_SOURCE_DIR}/tests/fixtures/gltf/texture.png")
target_link_libraries(art_qhwi_image_check PRIVATE art_windows_windowscodecs art_windows_ole32)
if(BUILD_TESTING)
    set_target_properties(art_qhwi_image_check PROPERTIES EXCLUDE_FROM_ALL FALSE)
    add_test(NAME art.qhwi_image_check COMMAND art_qhwi_image_check)
endif()

add_executable(art_qhwi_camera_check EXCLUDE_FROM_ALL ../../tests/qhwi_camera_check.cpp)
target_include_directories(art_qhwi_camera_check PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/src")
target_compile_features(art_qhwi_camera_check PRIVATE cxx_std_20)
if(BUILD_TESTING)
    set_target_properties(art_qhwi_camera_check PROPERTIES EXCLUDE_FROM_ALL FALSE)
    add_test(NAME art.qhwi_camera_check COMMAND art_qhwi_camera_check)
endif()

if(ART_ENABLE_VIEWER_UI)
    target_sources(art_qhwi_adapter PRIVATE src/PerformanceOverlay.cpp)
    target_link_libraries(art_qhwi_adapter PRIVATE art_imgui)
    if(MSVC)
        target_compile_options(art_qhwi_adapter PRIVATE "/I${ART_IMGUI_SOURCE}" "/I${ART_IMGUI_SOURCE}/backends")
    else()
        target_compile_options(art_qhwi_adapter PRIVATE "-isystem${ART_IMGUI_SOURCE}" "-isystem${ART_IMGUI_SOURCE}/backends")
    endif()
    target_compile_definitions(art_qhwi_adapter PRIVATE ART_VIEWER_UI=1)
endif()
if(ART_ENABLE_TRACY)
    target_link_libraries(art_qhwi_adapter PRIVATE Tracy::TracyClient)
    target_compile_definitions(art_qhwi_adapter PRIVATE ART_VIEWER_TRACY=1)
endif()

foreach(stage IN ITEMS vs ps)
    if(stage STREQUAL "vs")
        set(entry vertexMain)
        set(shader_stage vertex)
    else()
        set(entry fragmentMain)
        set(shader_stage fragment)
    endif()
    add_custom_command(OUTPUT "${ART_QHWI_SHADER_DIR}/shadow_${stage}.dxil"
        COMMAND "${ART_SLANGC_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/shaders/shadow.slang"
            -target dxil -profile sm_6_6 -entry ${entry} -stage ${shader_stage}
            -o "${ART_QHWI_SHADER_DIR}/shadow_${stage}.dxil"
        DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/shaders/shadow.slang" "${CMAKE_CURRENT_SOURCE_DIR}/shaders/lighting.slang" "${CMAKE_CURRENT_SOURCE_DIR}/shaders/instances.slang")
endforeach()
add_custom_target(art_qhwi_shadow_shaders DEPENDS "${ART_QHWI_SHADER_DIR}/shadow_vs.dxil" "${ART_QHWI_SHADER_DIR}/shadow_ps.dxil")
add_dependencies(art_qhwi_adapter art_qhwi_shadow_shaders)

add_executable(art_qhwi_shadow_check EXCLUDE_FROM_ALL ../../tests/qhwi_shadow_check.cpp)
target_include_directories(art_qhwi_shadow_check PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/src")
target_compile_features(art_qhwi_shadow_check PRIVATE cxx_std_20)
if(BUILD_TESTING)
    set_target_properties(art_qhwi_shadow_check PROPERTIES EXCLUDE_FROM_ALL FALSE)
    add_test(NAME art.qhwi_shadow_check COMMAND art_qhwi_shadow_check)
endif()

add_executable(art_qhwi_frustum_check EXCLUDE_FROM_ALL ../../tests/qhwi_frustum_check.cpp)
target_include_directories(art_qhwi_frustum_check PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/src")
target_compile_features(art_qhwi_frustum_check PRIVATE cxx_std_20)
if(BUILD_TESTING)
    set_target_properties(art_qhwi_frustum_check PROPERTIES EXCLUDE_FROM_ALL FALSE)
    add_test(NAME art.qhwi_frustum_check COMMAND art_qhwi_frustum_check)
    set_tests_properties(art.qhwi_frustum_check PROPERTIES LABELS "headless;unit")
endif()

add_custom_command(OUTPUT "${ART_QHWI_SHADER_DIR}/cluster_assignment.dxil"
    COMMAND "${ART_SLANGC_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/shaders/cluster_assignment.slang"
        -target dxil -profile sm_6_6 -entry computeMain -stage compute
        -o "${ART_QHWI_SHADER_DIR}/cluster_assignment.dxil"
    DEPENDS shaders/cluster_assignment.slang shaders/clusters.slang shaders/camera.slang)
add_custom_target(art_qhwi_cluster_shaders DEPENDS "${ART_QHWI_SHADER_DIR}/cluster_assignment.dxil")
add_dependencies(art_qhwi_adapter art_qhwi_cluster_shaders)
