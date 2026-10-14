add_executable(art_build_smoke build_smoke.cpp)
target_link_libraries(art_build_smoke PRIVATE art_task_executors)
add_test(NAME art.build_smoke COMMAND art_build_smoke)
set_tests_properties(art.build_smoke PROPERTIES LABELS "headless;build")

# Prove the full configured public include closure also compiles.
if(ART_ENABLE_ENGINE)
    add_executable(art_engine_build_smoke build_smoke.cpp)
    target_link_libraries(art_engine_build_smoke PRIVATE
        art_engine_runtime art_animation art_world_streaming art_neural_runtime)
    add_test(NAME art.engine_build_smoke COMMAND art_engine_build_smoke)
    set_tests_properties(art.engine_build_smoke PROPERTIES LABELS "headless;build")
endif()
