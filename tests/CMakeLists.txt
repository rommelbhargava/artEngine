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

add_executable(art_core_tests core_tests.cpp)
target_link_libraries(art_core_tests PRIVATE art_core)
add_test(NAME art.core COMMAND art_core_tests)
set_tests_properties(art.core PROPERTIES LABELS "headless;core")

# Compile each public core header without a preceding/transitive include.
set(core_header_sources)
foreach(header IN ITEMS BuildInfo Error Result Handle HandlePool)
    set(source "${CMAKE_CURRENT_BINARY_DIR}/header_${header}.cpp")
    file(WRITE "${source}" "#include <art/core/${header}.hpp>\n")
    list(APPEND core_header_sources "${source}")
endforeach()
add_library(art_core_header_checks OBJECT ${core_header_sources})
target_link_libraries(art_core_header_checks PRIVATE art_core)

find_package(Threads REQUIRED)
add_executable(art_diagnostics_tests diagnostics_tests.cpp)
target_link_libraries(art_diagnostics_tests PRIVATE art_diagnostics Threads::Threads)
add_test(NAME art.diagnostics COMMAND art_diagnostics_tests)
set_tests_properties(art.diagnostics PROPERTIES LABELS "headless;diagnostics" TIMEOUT 30)

set(diagnostics_header_sources)
foreach(header IN ITEMS Diagnostics Assert)
    set(source "${CMAKE_CURRENT_BINARY_DIR}/header_diagnostics_${header}.cpp")
    file(WRITE "${source}" "#include <art/diagnostics/${header}.hpp>\n")
    list(APPEND diagnostics_header_sources "${source}")
endforeach()
add_library(art_diagnostics_header_checks OBJECT ${diagnostics_header_sources})
target_link_libraries(art_diagnostics_header_checks PRIVATE art_diagnostics)

add_test(NAME art.dependency_policy COMMAND "${CMAKE_COMMAND}"
    "-DART_SOURCE_ROOT=${PROJECT_SOURCE_DIR}"
    "-DART_TEST_ROOT=${CMAKE_CURRENT_BINARY_DIR}/dependency-fixtures"
    -P "${CMAKE_CURRENT_SOURCE_DIR}/dependency_policy_tests.cmake")
set_tests_properties(art.dependency_policy PROPERTIES LABELS "headless;dependencies" TIMEOUT 30)
