if(NOT WIN32)
    return()
endif()

foreach(sdk_library IN ITEMS d3d12 dxgi dxguid user32)
    add_library(art_windows_${sdk_library} UNKNOWN IMPORTED GLOBAL)
    set_target_properties(art_windows_${sdk_library} PROPERTIES IMPORTED_LOCATION "${sdk_library}.lib")
endforeach()

add_library(art_d3d12_adapter STATIC src/D3D12Probe.cpp)
target_include_directories(art_d3d12_adapter PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}/include")
target_compile_features(art_d3d12_adapter PUBLIC cxx_std_20)
target_link_libraries(art_d3d12_adapter PUBLIC art_core art_rhi PRIVATE
    art_windows_d3d12 art_windows_dxgi art_windows_dxguid)
add_library(art::d3d12_adapter ALIAS art_d3d12_adapter)
