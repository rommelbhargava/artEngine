art_add_module(art_animation_render
    art_animation
    art_render_graph
    art_rhi
)
if(BUILD_TESTING)
    add_executable(art_animation_render_check EXCLUDE_FROM_ALL ../../tests/animation_render_check.cpp)
    target_link_libraries(art_animation_render_check PRIVATE art_animation_render)
    set_target_properties(art_animation_render_check PROPERTIES EXCLUDE_FROM_ALL FALSE)
    add_test(NAME art.animation_render_check COMMAND art_animation_render_check)
    set_tests_properties(art.animation_render_check PROPERTIES LABELS "headless;animation;render-graph")
endif()
