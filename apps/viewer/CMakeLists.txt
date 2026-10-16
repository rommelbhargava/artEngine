add_executable(art_viewer src/main.cpp)
target_link_libraries(art_viewer PRIVATE art_d3d12_adapter)
target_compile_features(art_viewer PRIVATE cxx_std_20)
