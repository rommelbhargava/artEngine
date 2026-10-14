# INTERFACE targets are scaffolding, not compiled implementations.
function(art_add_module target)
    add_library(${target} INTERFACE)
    target_compile_features(${target} INTERFACE cxx_std_20)
    target_include_directories(${target} INTERFACE
        "$<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>"
    )
    foreach(dependency IN LISTS ARGN)
        if(NOT TARGET ${dependency})
            message(FATAL_ERROR "${target}: dependency ${dependency} is unavailable")
        endif()
    endforeach()
    if(ARGN)
        target_link_libraries(${target} INTERFACE ${ARGN})
    endif()
    string(REGEX REPLACE "^art_" "" alias_name "${target}")
    add_library(art::${alias_name} ALIAS ${target})
endfunction()
