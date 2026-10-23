add_library(art_engine_runtime STATIC src/HeadlessService.cpp)
target_include_directories(art_engine_runtime PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}/include")
target_compile_features(art_engine_runtime PUBLIC cxx_std_20)
target_link_libraries(art_engine_runtime PUBLIC
    art_core
    art_diagnostics
    art_task_core
    art_task_executors
    art_asset_core
    art_scene_core
    art_rhi
    art_gpu_memory
    art_render_graph
    art_engine_command
    art_renderer
)
add_library(art::engine_runtime ALIAS art_engine_runtime)
if(BUILD_TESTING)
    add_executable(art_engine_runtime_check EXCLUDE_FROM_ALL ../../tests/engine_runtime_check.cpp)
    target_link_libraries(art_engine_runtime_check PRIVATE art_engine_runtime)
    set_target_properties(art_engine_runtime_check PROPERTIES EXCLUDE_FROM_ALL FALSE)
    add_test(NAME art.engine_runtime_check COMMAND art_engine_runtime_check)
    set_tests_properties(art.engine_runtime_check PROPERTIES LABELS "headless;runtime")
endif()
