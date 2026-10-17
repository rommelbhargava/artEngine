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
set(QHWI_ENABLE_TRACY OFF CACHE BOOL "" FORCE)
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
        DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/shaders/pbr.slang" "${CMAKE_CURRENT_SOURCE_DIR}/shaders/camera.slang")
endforeach()
add_custom_target(art_qhwi_shaders DEPENDS
    "${ART_QHWI_SHADER_DIR}/triangle_vs.dxil" "${ART_QHWI_SHADER_DIR}/triangle_ps.dxil"
    "${ART_QHWI_SHADER_DIR}/scene_vs.dxil" "${ART_QHWI_SHADER_DIR}/scene_ps.dxil"
    "${ART_QHWI_SHADER_DIR}/material_vs.dxil" "${ART_QHWI_SHADER_DIR}/material_ps.dxil"
    "${ART_QHWI_SHADER_DIR}/pbr_vs.dxil" "${ART_QHWI_SHADER_DIR}/pbr_ps.dxil")

foreach(sdk_library IN ITEMS windowscodecs ole32)
    add_library(art_windows_${sdk_library} UNKNOWN IMPORTED GLOBAL)
    set_target_properties(art_windows_${sdk_library} PROPERTIES IMPORTED_LOCATION "${sdk_library}.lib")
endforeach()
add_library(art_qhwi_adapter STATIC src/QhwiAdapter.cpp src/ImageDecode.cpp)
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
