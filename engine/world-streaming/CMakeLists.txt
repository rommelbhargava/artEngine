art_add_module(art_world_streaming
    art_core
    art_diagnostics
    art_asset_core
    art_scene_core
    art_task_core
    art_rhi
)
if(BUILD_TESTING)
    add_executable(art_world_streaming_check EXCLUDE_FROM_ALL ../../tests/world_streaming_check.cpp)
    target_link_libraries(art_world_streaming_check PRIVATE art_world_streaming)
    set_target_properties(art_world_streaming_check PROPERTIES EXCLUDE_FROM_ALL FALSE)
    add_test(NAME art.world_streaming_check COMMAND art_world_streaming_check)
    set_tests_properties(art.world_streaming_check PROPERTIES LABELS "headless;streaming")
endif()
