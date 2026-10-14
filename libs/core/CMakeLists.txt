add_library(art_core STATIC src/HandleDomain.cpp)
target_compile_features(art_core PUBLIC cxx_std_20)
target_include_directories(art_core PUBLIC
    "$<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>")
add_library(art::core ALIAS art_core)
