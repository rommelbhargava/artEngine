add_executable(art_viewer src/main.cpp)
target_link_libraries(art_viewer PRIVATE art_qhwi_adapter art_renderer)
target_compile_features(art_viewer PRIVATE cxx_std_20)

if(ART_ENABLE_GLTF_IMPORTER)
    target_link_libraries(art_viewer PRIVATE art_asset_importers)
    target_compile_definitions(art_viewer PRIVATE
        ART_GLTF_FIXTURE_PATH="${PROJECT_SOURCE_DIR}/tests/fixtures/gltf/triangle.gltf")
endif()

if(ART_ENABLE_QHWI AND WIN32)
    set(ART_QHWI_RUNTIME_ROOT "${CMAKE_BINARY_DIR}/_deps/qhwi-packages")
    add_custom_command(TARGET art_viewer POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E copy_if_different
            "${ART_QHWI_RUNTIME_ROOT}/Microsoft.Direct3D.D3D12.1.618.4/build/native/bin/x64/D3D12Core.dll"
            "$<TARGET_FILE_DIR:art_viewer>"
        COMMAND ${CMAKE_COMMAND} -E copy_if_different
            "${ART_QHWI_RUNTIME_ROOT}/Microsoft.Direct3D.D3D12.1.618.4/build/native/bin/x64/d3d12SDKLayers.dll"
            "$<TARGET_FILE_DIR:art_viewer>"
        COMMAND ${CMAKE_COMMAND} -E copy_if_different
            "${ART_QHWI_RUNTIME_ROOT}/WinPixEventRuntime.1.0.231030001/bin/x64/WinPixEventRuntime.dll"
            "$<TARGET_FILE_DIR:art_viewer>"
        COMMENT "Deploying offline QHWI runtime"
    )
endif()

if(ART_ENABLE_GLTF_IMPORTER)
    add_executable(art_viewer_scene_check EXCLUDE_FROM_ALL ../../tests/viewer_scene_check.cpp)
    target_include_directories(art_viewer_scene_check PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/src")
    target_link_libraries(art_viewer_scene_check PRIVATE art_asset_importers art_qhwi_adapter)
    target_compile_definitions(art_viewer_scene_check PRIVATE
        ART_TEST_FIXTURE_DIR="${PROJECT_SOURCE_DIR}/tests/fixtures/gltf"
        ART_MULTIPART_TEST_ROOT="${CMAKE_BINARY_DIR}/tests/multipart-fixture")
    if(BUILD_TESTING)
        set_target_properties(art_viewer_scene_check PROPERTIES EXCLUDE_FROM_ALL FALSE)
        add_test(NAME art.viewer_scene_check COMMAND art_viewer_scene_check)
    endif()
endif()

# Explicit real-device fixture; never silently included in headless CTest runs.
add_executable(art_qhwi_capabilities_check EXCLUDE_FROM_ALL ../../tests/qhwi_capabilities_check.cpp)
target_link_libraries(art_qhwi_capabilities_check PRIVATE art_qhwi_adapter)
if(BUILD_TESTING)
    set_target_properties(art_qhwi_capabilities_check PROPERTIES EXCLUDE_FROM_ALL FALSE)
    add_test(NAME art.qhwi_capabilities_check COMMAND art_qhwi_capabilities_check)
    set_tests_properties(art.qhwi_capabilities_check PROPERTIES LABELS "headless;unit")
endif()
add_executable(art_ambient_occlusion_gpu_check EXCLUDE_FROM_ALL ../../tests/ambient_occlusion_gpu_check.cpp)
target_link_libraries(art_ambient_occlusion_gpu_check PRIVATE art_qhwi_adapter)
if(ART_ENABLE_QHWI AND WIN32)
    foreach(runtime IN ITEMS
        "${ART_QHWI_RUNTIME_ROOT}/Microsoft.Direct3D.D3D12.1.618.4/build/native/bin/x64/D3D12Core.dll"
        "${ART_QHWI_RUNTIME_ROOT}/Microsoft.Direct3D.D3D12.1.618.4/build/native/bin/x64/d3d12SDKLayers.dll"
        "${ART_QHWI_RUNTIME_ROOT}/WinPixEventRuntime.1.0.231030001/bin/x64/WinPixEventRuntime.dll")
        add_custom_command(TARGET art_ambient_occlusion_gpu_check POST_BUILD
            COMMAND ${CMAKE_COMMAND} -E copy_if_different "${runtime}" "$<TARGET_FILE_DIR:art_ambient_occlusion_gpu_check>")
    endforeach()
endif()
add_executable(art_local_lighting_gpu_check EXCLUDE_FROM_ALL ../../tests/local_lighting_gpu_check.cpp)
target_link_libraries(art_local_lighting_gpu_check PRIVATE art_renderer art_qhwi_adapter)

if(ART_ENABLE_QHWI AND WIN32)
    add_custom_command(TARGET art_local_lighting_gpu_check POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E copy_if_different
            "${ART_QHWI_RUNTIME_ROOT}/Microsoft.Direct3D.D3D12.1.618.4/build/native/bin/x64/D3D12Core.dll"
            "$<TARGET_FILE_DIR:art_local_lighting_gpu_check>"
        COMMAND ${CMAKE_COMMAND} -E copy_if_different
            "${ART_QHWI_RUNTIME_ROOT}/Microsoft.Direct3D.D3D12.1.618.4/build/native/bin/x64/d3d12SDKLayers.dll"
            "$<TARGET_FILE_DIR:art_local_lighting_gpu_check>"
        COMMAND ${CMAKE_COMMAND} -E copy_if_different
            "${ART_QHWI_RUNTIME_ROOT}/WinPixEventRuntime.1.0.231030001/bin/x64/WinPixEventRuntime.dll"
            "$<TARGET_FILE_DIR:art_local_lighting_gpu_check>"
    )
endif()

add_executable(art_qhwi_frame_memory_check EXCLUDE_FROM_ALL ../../tests/qhwi_frame_memory_check.cpp)
target_link_libraries(art_qhwi_frame_memory_check PRIVATE art_qhwi_adapter)
if(ART_ENABLE_QHWI AND WIN32)
    add_custom_command(TARGET art_qhwi_frame_memory_check POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E copy_if_different
            "${ART_QHWI_RUNTIME_ROOT}/Microsoft.Direct3D.D3D12.1.618.4/build/native/bin/x64/D3D12Core.dll"
            "$<TARGET_FILE_DIR:art_qhwi_frame_memory_check>"
        COMMAND ${CMAKE_COMMAND} -E copy_if_different
            "${ART_QHWI_RUNTIME_ROOT}/Microsoft.Direct3D.D3D12.1.618.4/build/native/bin/x64/d3d12SDKLayers.dll"
            "$<TARGET_FILE_DIR:art_qhwi_frame_memory_check>"
        COMMAND ${CMAKE_COMMAND} -E copy_if_different
            "${ART_QHWI_RUNTIME_ROOT}/WinPixEventRuntime.1.0.231030001/bin/x64/WinPixEventRuntime.dll"
            "$<TARGET_FILE_DIR:art_qhwi_frame_memory_check>"
    )
endif()
