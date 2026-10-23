art_add_module(art_animation
    art_core
    art_diagnostics
    art_asset_core
    art_scene_core
    art_task_core
)
if(BUILD_TESTING)
    add_executable(art_animation_check EXCLUDE_FROM_ALL ../../tests/animation_check.cpp)
    target_link_libraries(art_animation_check PRIVATE art_animation)
    set_target_properties(art_animation_check PROPERTIES EXCLUDE_FROM_ALL FALSE)
    add_test(NAME art.animation_check COMMAND art_animation_check)
    set_tests_properties(art.animation_check PROPERTIES LABELS "headless;animation")
endif()
