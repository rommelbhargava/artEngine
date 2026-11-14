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
        DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/shaders/ltc.slang" "${CMAKE_CURRENT_SOURCE_DIR}/shaders/clusters.slang" "${CMAKE_CURRENT_SOURCE_DIR}/shaders/pbr.slang" "${CMAKE_CURRENT_SOURCE_DIR}/shaders/thin_material.slang" "${CMAKE_CURRENT_SOURCE_DIR}/shaders/camera.slang" "${CMAKE_CURRENT_SOURCE_DIR}/shaders/lighting.slang" "${CMAKE_CURRENT_SOURCE_DIR}/shaders/instances.slang")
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
add_library(art_qhwi_adapter STATIC src/QhwiAdapter.cpp src/ImageDecode.cpp src/SceneSettings.cpp src/RayTracing.cpp)
target_include_directories(art_qhwi_adapter PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}/include")
target_compile_features(art_qhwi_adapter PUBLIC cxx_std_20)
target_link_libraries(art_qhwi_adapter PUBLIC art_core art_rhi PRIVATE qhwi art_windows_windowscodecs art_windows_ole32)
add_dependencies(art_qhwi_adapter art_qhwi_shaders)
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

add_custom_command(OUTPUT "${ART_QHWI_SHADER_DIR}/ssao_depth_vs.dxil"
    COMMAND "${ART_SLANGC_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/shaders/ssao_depth.slang"
        -target dxil -profile sm_6_6 -entry vertexMain -stage vertex
        -o "${ART_QHWI_SHADER_DIR}/ssao_depth_vs.dxil"
    DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/shaders/ssao_depth.slang" "${CMAKE_CURRENT_SOURCE_DIR}/shaders/camera.slang" "${CMAKE_CURRENT_SOURCE_DIR}/shaders/lighting.slang" "${CMAKE_CURRENT_SOURCE_DIR}/shaders/instances.slang")
add_custom_target(art_qhwi_depth_shaders DEPENDS "${ART_QHWI_SHADER_DIR}/ssao_depth_vs.dxil")
add_dependencies(art_qhwi_adapter art_qhwi_depth_shaders)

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
add_custom_command(OUTPUT "${ART_QHWI_SHADER_DIR}/ssao.dxil"
    COMMAND "${ART_SLANGC_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/shaders/ssao.slang"
        -target dxil -profile sm_6_6 -entry computeMain -stage compute -o "${ART_QHWI_SHADER_DIR}/ssao.dxil"
    DEPENDS shaders/ssao.slang)
add_custom_target(art_qhwi_ssao_shaders DEPENDS "${ART_QHWI_SHADER_DIR}/ssao.dxil")
add_dependencies(art_qhwi_adapter art_qhwi_ssao_shaders)

foreach(stage IN ITEMS vs ps)
    if(stage STREQUAL "vs")
        set(entry vertexMain)
        set(shader_stage vertex)
    else()
        set(entry fragmentMain)
        set(shader_stage pixel)
    endif()
    add_custom_command(OUTPUT "${ART_QHWI_SHADER_DIR}/fog_${stage}.dxil"
        COMMAND "${ART_SLANGC_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/shaders/fog.slang"
            -target dxil -profile sm_6_6 -entry ${entry} -stage ${shader_stage}
            -o "${ART_QHWI_SHADER_DIR}/fog_${stage}.dxil"
        DEPENDS shaders/fog.slang shaders/sky.slang shaders/neural_sky.slang shaders/neural_sky_weights.slang)
endforeach()
add_custom_target(art_qhwi_fog_shaders DEPENDS "${ART_QHWI_SHADER_DIR}/fog_vs.dxil" "${ART_QHWI_SHADER_DIR}/fog_ps.dxil")
add_dependencies(art_qhwi_adapter art_qhwi_fog_shaders)
foreach(shader IN ITEMS ray_lighting clear_ray_lighting)
    add_custom_command(OUTPUT "${ART_QHWI_SHADER_DIR}/${shader}.dxil"
        COMMAND "${ART_SLANGC_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/shaders/${shader}.slang"
            -target dxil -profile sm_6_6 -entry computeMain -stage compute -o "${ART_QHWI_SHADER_DIR}/${shader}.dxil"
        DEPENDS shaders/${shader}.slang shaders/ray_query.slang shaders/thin_material.slang)
endforeach()
add_custom_target(art_qhwi_ray_shaders DEPENDS "${ART_QHWI_SHADER_DIR}/ray_lighting.dxil" "${ART_QHWI_SHADER_DIR}/clear_ray_lighting.dxil")
add_dependencies(art_qhwi_adapter art_qhwi_ray_shaders)
add_custom_command(OUTPUT "${ART_QHWI_SHADER_DIR}/fog_rt_ps.dxil"
    COMMAND "${ART_SLANGC_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/shaders/fog.slang"
        -DART_RAY_QUERY=1 -target dxil -profile sm_6_6 -entry fragmentMain -stage pixel -o "${ART_QHWI_SHADER_DIR}/fog_rt_ps.dxil"
    DEPENDS shaders/fog.slang shaders/sky.slang shaders/neural_sky.slang shaders/neural_sky_weights.slang shaders/ray_query.slang shaders/thin_material.slang)
add_custom_target(art_qhwi_ray_fog_shader DEPENDS "${ART_QHWI_SHADER_DIR}/fog_rt_ps.dxil")
add_dependencies(art_qhwi_adapter art_qhwi_ray_fog_shader)
add_executable(art_scene_settings_check EXCLUDE_FROM_ALL ../../tests/scene_settings_check.cpp)
target_include_directories(art_scene_settings_check PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/src")
target_link_libraries(art_scene_settings_check PRIVATE art_qhwi_adapter qhwi)
target_compile_features(art_scene_settings_check PRIVATE cxx_std_20)
if(BUILD_TESTING)
    set_target_properties(art_scene_settings_check PROPERTIES EXCLUDE_FROM_ALL FALSE)
    add_test(NAME art.scene_settings_check COMMAND art_scene_settings_check)
    set_tests_properties(art.scene_settings_check PROPERTIES LABELS "headless;unit")
endif()
add_executable(art_fog_check EXCLUDE_FROM_ALL ../../tests/fog_check.cpp)
target_include_directories(art_fog_check PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/src")
target_compile_features(art_fog_check PRIVATE cxx_std_20)
if(BUILD_TESTING)
    set_target_properties(art_fog_check PROPERTIES EXCLUDE_FROM_ALL FALSE)
    add_test(NAME art.fog_check COMMAND art_fog_check)
endif()

include("${CMAKE_CURRENT_SOURCE_DIR}/MeshoptimizerIntegrity.cmake")
add_library(art_meshoptimizer STATIC ../../third_party/meshoptimizer/allocator.cpp ../../third_party/meshoptimizer/indexgenerator.cpp ../../third_party/meshoptimizer/simplifier.cpp)
target_compile_options(art_qhwi_adapter PRIVATE "/I${PROJECT_SOURCE_DIR}/third_party/meshoptimizer")
target_link_libraries(art_qhwi_adapter PRIVATE art_meshoptimizer)
foreach(shader IN ITEMS visibility_tiles visibility_cull)
    add_custom_command(OUTPUT "${ART_QHWI_SHADER_DIR}/${shader}.dxil"
        COMMAND "${ART_SLANGC_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/shaders/${shader}.slang"
            -target dxil -profile sm_6_6 -entry computeMain -stage compute -o "${ART_QHWI_SHADER_DIR}/${shader}.dxil"
        DEPENDS shaders/${shader}.slang shaders/camera.slang)
endforeach()
add_custom_target(art_qhwi_visibility_shaders DEPENDS "${ART_QHWI_SHADER_DIR}/visibility_tiles.dxil" "${ART_QHWI_SHADER_DIR}/visibility_cull.dxil")
add_dependencies(art_qhwi_adapter art_qhwi_visibility_shaders)

add_executable(art_mesh_lod_check EXCLUDE_FROM_ALL ../../tests/mesh_lod_check.cpp)
target_link_libraries(art_mesh_lod_check PRIVATE art_meshoptimizer art_rhi)
target_compile_features(art_mesh_lod_check PRIVATE cxx_std_20)
target_compile_options(art_mesh_lod_check PRIVATE "/I${PROJECT_SOURCE_DIR}/third_party/meshoptimizer" "/I${CMAKE_CURRENT_SOURCE_DIR}/src" "/I${CMAKE_CURRENT_SOURCE_DIR}/include")
if(BUILD_TESTING)
    set_target_properties(art_mesh_lod_check PROPERTIES EXCLUDE_FROM_ALL FALSE)
    add_test(NAME art.mesh_lod_check COMMAND art_mesh_lod_check)
endif()

add_executable(art_draw_preparation_check EXCLUDE_FROM_ALL ../../tests/draw_preparation_check.cpp)
target_compile_features(art_draw_preparation_check PRIVATE cxx_std_20)
target_include_directories(art_draw_preparation_check PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/src")
if(BUILD_TESTING)
    set_target_properties(art_draw_preparation_check PROPERTIES EXCLUDE_FROM_ALL FALSE)
    add_test(NAME art.draw_preparation_check COMMAND art_draw_preparation_check)
endif()

# Shared material ABI must invalidate every consuming shader.
set_property(SOURCE shaders/pbr.slang shaders/ray_lighting.slang shaders/fog.slang APPEND PROPERTY OBJECT_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/shaders/thin_material.slang")

foreach(stage IN ITEMS vs ps)
    if(stage STREQUAL "vs")
        set(entry vertexMain)
        set(shader_stage vertex)
    else()
        set(entry fragmentMain)
        set(shader_stage pixel)
    endif()
    add_custom_command(OUTPUT "${ART_QHWI_SHADER_DIR}/fog_reconstruct_${stage}.dxil"
        COMMAND "${ART_SLANGC_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/shaders/fog_reconstruct.slang"
            -target dxil -profile sm_6_6 -entry ${entry} -stage ${shader_stage}
            -o "${ART_QHWI_SHADER_DIR}/fog_reconstruct_${stage}.dxil"
        DEPENDS shaders/fog_reconstruct.slang)
endforeach()
add_custom_target(art_qhwi_fog_reconstruct_shaders DEPENDS "${ART_QHWI_SHADER_DIR}/fog_reconstruct_vs.dxil" "${ART_QHWI_SHADER_DIR}/fog_reconstruct_ps.dxil")
add_dependencies(art_qhwi_adapter art_qhwi_fog_reconstruct_shaders)

add_custom_command(OUTPUT "${ART_QHWI_SHADER_DIR}/tree_wind.dxil"
    COMMAND "${ART_SLANGC_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/shaders/tree_wind.slang"
        -target dxil -profile sm_6_6 -entry computeMain -stage compute -o "${ART_QHWI_SHADER_DIR}/tree_wind.dxil"
    DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/shaders/tree_wind.slang")
add_custom_target(art_qhwi_tree_wind_shader DEPENDS "${ART_QHWI_SHADER_DIR}/tree_wind.dxil")
add_dependencies(art_qhwi_adapter art_qhwi_tree_wind_shader)

add_executable(art_tree_wind_gpu_check EXCLUDE_FROM_ALL ../../tests/tree_wind_gpu_check.cpp)
target_include_directories(art_tree_wind_gpu_check PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/src")
target_link_libraries(art_tree_wind_gpu_check PRIVATE art_qhwi_adapter qhwi)
target_compile_definitions(art_tree_wind_gpu_check PRIVATE ART_QHWI_SHADER_DIR="${ART_QHWI_SHADER_DIR}")
set_target_properties(art_tree_wind_gpu_check PROPERTIES RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/apps/viewer")

add_custom_command(OUTPUT "${ART_QHWI_SHADER_DIR}/neural_sky_check.dxil"
    COMMAND "${ART_SLANGC_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/shaders/neural_sky_check.slang"
        -target dxil -profile sm_6_6 -entry computeMain -stage compute -o "${ART_QHWI_SHADER_DIR}/neural_sky_check.dxil"
    DEPENDS shaders/neural_sky_check.slang shaders/neural_sky.slang shaders/neural_sky_weights.slang)
add_custom_target(art_qhwi_neural_sky_check_shader DEPENDS "${ART_QHWI_SHADER_DIR}/neural_sky_check.dxil")
add_executable(art_neural_sky_gpu_check EXCLUDE_FROM_ALL tests/neural_sky_gpu_check.cpp)
target_link_libraries(art_neural_sky_gpu_check PRIVATE art_qhwi_adapter qhwi)
target_compile_definitions(art_neural_sky_gpu_check PRIVATE ART_QHWI_SHADER_DIR="${ART_QHWI_SHADER_DIR}")
add_dependencies(art_neural_sky_gpu_check art_qhwi_neural_sky_check_shader)
set_target_properties(art_neural_sky_gpu_check PROPERTIES RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/apps/viewer")
