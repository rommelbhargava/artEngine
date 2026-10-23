art_add_module(art_neural_runtime
    art_core
    art_diagnostics
    art_task_core
)

if(BUILD_TESTING)
    add_executable(art_neural_runtime_check
        ${CMAKE_SOURCE_DIR}/tests/neural_runtime_check.cpp
    )
    target_link_libraries(art_neural_runtime_check PRIVATE art_neural_runtime)
    target_compile_features(art_neural_runtime_check PRIVATE cxx_std_20)
    add_test(NAME art_neural_runtime_check COMMAND art_neural_runtime_check)
    add_executable(art_neural_interop_check
        ${CMAKE_SOURCE_DIR}/tests/neural_interop_check.cpp
    )
    target_link_libraries(art_neural_interop_check PRIVATE art_neural_runtime)
    target_compile_features(art_neural_interop_check PRIVATE cxx_std_20)
    add_test(NAME art_neural_interop_check COMMAND art_neural_interop_check)
endif()
