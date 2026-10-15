add_library(art_task_executors STATIC src/SequentialExecutor.cpp src/ThreadPoolExecutor.cpp)
target_include_directories(art_task_executors PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}/include")
target_compile_features(art_task_executors PUBLIC cxx_std_20)
target_link_libraries(art_task_executors PUBLIC art_task_core art_core art_diagnostics)
add_library(art::task_executors ALIAS art_task_executors)

find_package(Threads REQUIRED GLOBAL)
target_link_libraries(art_task_executors PRIVATE Threads::Threads)
