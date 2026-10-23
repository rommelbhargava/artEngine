add_executable(art_cli main.cpp)
target_link_libraries(art_cli PRIVATE art_engine_command)
target_compile_features(art_cli PRIVATE cxx_std_20)
