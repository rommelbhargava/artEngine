find_package(Threads REQUIRED GLOBAL)
add_library(art_diagnostics STATIC src/Diagnostics.cpp)
target_compile_features(art_diagnostics PUBLIC cxx_std_20)
target_include_directories(art_diagnostics PUBLIC
    "$<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>")
target_link_libraries(art_diagnostics PUBLIC art_core PRIVATE Threads::Threads)
add_library(art::diagnostics ALIAS art_diagnostics)
