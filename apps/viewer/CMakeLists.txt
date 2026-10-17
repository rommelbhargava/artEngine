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
