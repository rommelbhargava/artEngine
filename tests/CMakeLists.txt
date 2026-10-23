include("${PROJECT_SOURCE_DIR}/cmake/ArtTesting.cmake")

add_executable(art_build_smoke build_smoke.cpp)
target_link_libraries(art_build_smoke PRIVATE art_task_executors)
add_test(NAME art.build_smoke COMMAND art_build_smoke)
set_tests_properties(art.build_smoke PROPERTIES LABELS "headless;build")

if(ART_ENABLE_ENGINE)
    add_executable(art_engine_build_smoke build_smoke.cpp)
    target_link_libraries(art_engine_build_smoke PRIVATE
        art_engine_runtime art_animation art_world_streaming art_neural_runtime)
    add_test(NAME art.engine_build_smoke COMMAND art_engine_build_smoke)
    set_tests_properties(art.engine_build_smoke PROPERTIES LABELS "headless;build")
endif()

add_executable(art_core_tests core_tests.cpp)
target_link_libraries(art_core_tests PRIVATE art_core Catch2::Catch2WithMain)
catch_discover_tests(art_core_tests TEST_PREFIX "core."
    PROPERTIES LABELS "headless;core" TIMEOUT 30)

# Public core headers compile without prerequisite/transitive includes.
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
target_link_libraries(art_diagnostics_tests PRIVATE
    art_diagnostics Threads::Threads Catch2::Catch2WithMain)
catch_discover_tests(art_diagnostics_tests TEST_PREFIX "diagnostics."
    PROPERTIES LABELS "headless;diagnostics" TIMEOUT 30)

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

# The deliberately failing case is hidden from normal discovery. Its wrapper
# passes only if Catch2 fails as expected and writes an actual assertion report.
add_executable(art_framework_probe framework_failure_probe.cpp)
target_link_libraries(art_framework_probe PRIVATE Catch2::Catch2WithMain)
add_test(NAME art.framework_failure_report COMMAND "${CMAKE_COMMAND}"
    "-DART_PROBE=$<TARGET_FILE:art_framework_probe>"
    "-DART_REPORT=${CMAKE_CURRENT_BINARY_DIR}/failure-report-$<CONFIG>.xml"
    -P "${CMAKE_CURRENT_SOURCE_DIR}/verify_failure_report.cmake")
set_tests_properties(art.framework_failure_report PROPERTIES
    LABELS "headless;framework" TIMEOUT 30)

add_test(NAME art.architecture_policy COMMAND "${CMAKE_COMMAND}"
    "-DART_SOURCE_ROOT=${PROJECT_SOURCE_DIR}"
    "-DART_TEST_ROOT=${CMAKE_CURRENT_BINARY_DIR}/architecture-fixtures"
    "-DART_GENERATOR=${CMAKE_GENERATOR}"
    "-DART_PLATFORM=${CMAKE_GENERATOR_PLATFORM}"
    -P "${CMAKE_CURRENT_SOURCE_DIR}/architecture_policy_tests.cmake")
set_tests_properties(art.architecture_policy PROPERTIES LABELS "headless;architecture" TIMEOUT 180)

add_test(NAME art.task_independence COMMAND "${CMAKE_COMMAND}"
    "-DART_SOURCE_ROOT=${PROJECT_SOURCE_DIR}"
    "-DART_TEST_ROOT=${CMAKE_CURRENT_BINARY_DIR}/task-independence"
    "-DART_GENERATOR=${CMAKE_GENERATOR}"
    "-DART_PLATFORM=${CMAKE_GENERATOR_PLATFORM}"
    "-DART_CONFIG=$<CONFIG>"
    -P "${CMAKE_CURRENT_SOURCE_DIR}/verify_task_independence.cmake")
set_tests_properties(art.task_independence PROPERTIES LABELS "headless;architecture" TIMEOUT 300)

add_executable(art_task_graph_tests task_graph_tests.cpp)
target_link_libraries(art_task_graph_tests PRIVATE art_task_core Catch2::Catch2WithMain)
catch_discover_tests(art_task_graph_tests TEST_PREFIX "task."
    PROPERTIES LABELS "headless;task" TIMEOUT 30)
file(WRITE "${CMAKE_CURRENT_BINARY_DIR}/header_TaskGraph.cpp" "#include <art/task-core/TaskGraph.hpp>\n")
add_library(art_task_header_checks OBJECT "${CMAKE_CURRENT_BINARY_DIR}/header_TaskGraph.cpp")
target_link_libraries(art_task_header_checks PRIVATE art_task_core)

add_executable(art_sequential_executor_tests sequential_executor_tests.cpp)
target_link_libraries(art_sequential_executor_tests PRIVATE art_task_executors Catch2::Catch2WithMain)
catch_discover_tests(art_sequential_executor_tests TEST_PREFIX "executor."
    PROPERTIES LABELS "headless;executor" TIMEOUT 30)
file(WRITE "${CMAKE_CURRENT_BINARY_DIR}/header_SequentialExecutor.cpp" "#include <art/task-executors/SequentialExecutor.hpp>\n")
add_library(art_executor_header_checks OBJECT "${CMAKE_CURRENT_BINARY_DIR}/header_SequentialExecutor.cpp")
target_link_libraries(art_executor_header_checks PRIVATE art_task_executors)
add_executable(art_task_graph_basic ../examples/task-graph-basic/main.cpp)
target_link_libraries(art_task_graph_basic PRIVATE art_task_executors)
add_test(NAME art.task_graph_basic COMMAND art_task_graph_basic)
set_tests_properties(art.task_graph_basic PROPERTIES LABELS "headless;executor" TIMEOUT 30)

add_executable(art_thread_pool_tests thread_pool_executor_tests.cpp)
target_link_libraries(art_thread_pool_tests PRIVATE art_task_executors Catch2::Catch2WithMain)
catch_discover_tests(art_thread_pool_tests TEST_PREFIX "pool."
    PROPERTIES LABELS "headless" TIMEOUT 30)
file(WRITE "${CMAKE_CURRENT_BINARY_DIR}/header_ThreadPoolExecutor.cpp" "#include <art/task-executors/ThreadPoolExecutor.hpp>\n")
add_library(art_pool_header_checks OBJECT "${CMAKE_CURRENT_BINARY_DIR}/header_ThreadPoolExecutor.cpp")
target_link_libraries(art_pool_header_checks PRIVATE art_task_executors)
add_executable(art_task_graph_parallel ../examples/task-graph-parallel/main.cpp)
target_link_libraries(art_task_graph_parallel PRIVATE art_task_executors)
add_test(NAME art.task_graph_parallel COMMAND art_task_graph_parallel)
set_tests_properties(art.task_graph_parallel PROPERTIES LABELS "headless" TIMEOUT 30)

add_executable(art_task_instrumentation_tests task_instrumentation_tests.cpp)
target_link_libraries(art_task_instrumentation_tests PRIVATE art_task_executors Catch2::Catch2WithMain)
catch_discover_tests(art_task_instrumentation_tests TEST_PREFIX "trace."
    PROPERTIES LABELS "headless" TIMEOUT 30)

if(ART_ENABLE_ENGINE)
    add_executable(art_rhi_tests rhi_tests.cpp)
    target_link_libraries(art_rhi_tests PRIVATE art_rhi Catch2::Catch2WithMain)
    catch_discover_tests(art_rhi_tests TEST_PREFIX "rhi."
        PROPERTIES LABELS "headless" TIMEOUT 30)
    set(rhi_header_sources)
    foreach(header IN ITEMS Types Device Validation Presentation)
        set(source "${CMAKE_CURRENT_BINARY_DIR}/header_rhi_${header}.cpp")
        file(WRITE "${source}" "#include <art/rhi/${header}.hpp>\n")
        list(APPEND rhi_header_sources "${source}")
    endforeach()
    add_library(art_rhi_header_checks OBJECT ${rhi_header_sources})
    target_link_libraries(art_rhi_header_checks PRIVATE art_rhi)
endif()

if(ART_ENABLE_ENGINE)
    add_test(NAME art.rhi_independence COMMAND "${CMAKE_COMMAND}"
        "-DART_SOURCE_ROOT=${PROJECT_SOURCE_DIR}"
        "-DART_TEST_ROOT=${CMAKE_CURRENT_BINARY_DIR}/rhi-independence"
        "-DART_GENERATOR=${CMAKE_GENERATOR}"
        "-DART_PLATFORM=${CMAKE_GENERATOR_PLATFORM}"
        "-DART_CONFIG=$<CONFIG>"
        -P "${CMAKE_CURRENT_SOURCE_DIR}/verify_rhi_independence.cmake")
    set_tests_properties(art.rhi_independence PROPERTIES LABELS "headless;architecture" TIMEOUT 300)

    add_executable(art_asset_registry_tests asset_registry_tests.cpp)
    target_link_libraries(art_asset_registry_tests PRIVATE art_asset_core Catch2::Catch2WithMain)
    catch_discover_tests(art_asset_registry_tests TEST_PREFIX "asset."
        PROPERTIES LABELS "headless" TIMEOUT 30)

    add_executable(art_gpu_memory_tests gpu_memory_tests.cpp)
    target_link_libraries(art_gpu_memory_tests PRIVATE art_gpu_memory Catch2::Catch2WithMain)
    catch_discover_tests(art_gpu_memory_tests TEST_PREFIX "gpu_memory."
        PROPERTIES LABELS "headless;gpu-memory" TIMEOUT 30)
    add_executable(art_mcp_server_check mcp_server_check.cpp)
    target_link_libraries(art_mcp_server_check PRIVATE art_mcp_server)
    add_test(NAME art.mcp_server_check COMMAND art_mcp_server_check)
    set_tests_properties(art.mcp_server_check PROPERTIES LABELS "headless;mcp")
    add_executable(art_editor_model_check editor_model_check.cpp)
    target_link_libraries(art_editor_model_check PRIVATE art_editor_model)
    add_test(NAME art.editor_model_check COMMAND art_editor_model_check)
    set_tests_properties(art.editor_model_check PROPERTIES LABELS "headless;editor")
    add_executable(art_render_graph_executor_tests render_graph_executor_tests.cpp)
    target_link_libraries(art_render_graph_executor_tests PRIVATE art_render_graph Catch2::Catch2WithMain)
    catch_discover_tests(art_render_graph_executor_tests TEST_PREFIX "render_graph."
        PROPERTIES LABELS "headless;render-graph" TIMEOUT 30)
    file(WRITE "${CMAKE_CURRENT_BINARY_DIR}/header_asset_AssetRegistry.cpp" "#include <art/asset-core/AssetRegistry.hpp>\n")
    add_library(art_asset_header_checks OBJECT "${CMAKE_CURRENT_BINARY_DIR}/header_asset_AssetRegistry.cpp")
    target_link_libraries(art_asset_header_checks PRIVATE art_asset_core)
    add_executable(art_asset_registry_basic ../examples/asset-registry-basic/main.cpp)
    target_link_libraries(art_asset_registry_basic PRIVATE art_asset_core)
    add_test(NAME art.asset_registry_basic COMMAND art_asset_registry_basic)
    set_tests_properties(art.asset_registry_basic PROPERTIES LABELS "headless" TIMEOUT 30)

    add_executable(art_scene_tests scene_tests.cpp)
    target_link_libraries(art_scene_tests PRIVATE art_scene_core Catch2::Catch2WithMain)
    catch_discover_tests(art_scene_tests TEST_PREFIX "scene."
        PROPERTIES LABELS "headless" TIMEOUT 30)
    file(WRITE "${CMAKE_CURRENT_BINARY_DIR}/header_scene_Scene.cpp"
        "#include <art/scene-core/Scene.hpp>\n")
    add_library(art_scene_header_checks OBJECT
        "${CMAKE_CURRENT_BINARY_DIR}/header_scene_Scene.cpp")
    target_link_libraries(art_scene_header_checks PRIVATE art_scene_core)

    add_executable(art_command_processor_tests command_processor_tests.cpp)
    target_link_libraries(art_command_processor_tests PRIVATE art_engine_command Catch2::Catch2WithMain)
    catch_discover_tests(art_command_processor_tests TEST_PREFIX "command."
        PROPERTIES LABELS "headless" TIMEOUT 30)
    file(WRITE "${CMAKE_CURRENT_BINARY_DIR}/header_command_CommandProcessor.cpp"
        "#include <art/engine-command/CommandProcessor.hpp>\n")
    add_library(art_command_header_checks OBJECT
        "${CMAKE_CURRENT_BINARY_DIR}/header_command_CommandProcessor.cpp")
    target_link_libraries(art_command_header_checks PRIVATE art_engine_command)

    if(TARGET art_d3d12_adapter)
        add_executable(art_d3d12_probe_tests d3d12_probe_tests.cpp)
        target_link_libraries(art_d3d12_probe_tests PRIVATE art_d3d12_adapter Catch2::Catch2WithMain)
        catch_discover_tests(art_d3d12_probe_tests TEST_PREFIX "d3d12."
            PROPERTIES LABELS "gpu" TIMEOUT 30)
    endif()

    if(TARGET art_asset_importers)
        add_executable(art_gltf_importer_tests gltf_importer_tests.cpp)
        target_link_libraries(art_gltf_importer_tests PRIVATE art_asset_importers Catch2::Catch2WithMain)
        target_compile_definitions(art_gltf_importer_tests PRIVATE
            ART_TEST_FIXTURE_DIR="${CMAKE_CURRENT_SOURCE_DIR}/fixtures/gltf")
        catch_discover_tests(art_gltf_importer_tests TEST_PREFIX "importer."
            PROPERTIES LABELS "headless;importer" TIMEOUT 30)
        file(WRITE "${CMAKE_CURRENT_BINARY_DIR}/header_importer_GltfImporter.cpp"
            "#include <art/asset-importers/GltfImporter.hpp>\n")
        add_library(art_importer_header_checks OBJECT
            "${CMAKE_CURRENT_BINARY_DIR}/header_importer_GltfImporter.cpp")
        target_link_libraries(art_importer_header_checks PRIVATE art_asset_importers)
    endif()
endif()
