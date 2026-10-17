#
#  CMakeLists.txt
#  qre
#
#  Copyright (c) Qualcomm Technologies, Inc. and/or its subsidiaries.
#  SPDX-License-Identifier: BSD-3-Clause-Clear
#
cmake_minimum_required(VERSION 3.22.1)
cmake_policy(SET CMP0048 NEW)

include(CheckIncludeFile)

project(qre VERSION 1.0.0)

option(QRE_BUILD_UNIT_TESTS "Build QRE unit tests. Not required for apps that use QRE." ${PROJECT_IS_TOP_LEVEL})
option(QRE_ENABLE_AVX2 "Enable AVX2 instruction set (x64 only)." ON)

if (PROJECT_IS_TOP_LEVEL)
    set_property(GLOBAL PROPERTY USE_FOLDERS TRUE)
endif()

# Sets the warning level of the given target to the recommended settings
function(qre_set_target_recommended_warnings target)
    if(MSVC)
        target_compile_options(${target} PRIVATE
            /W4                           # warning level 4
            /WX                           # warnings as errors
            /wd4100                       # disable warning: unreferenced formal parameter
            /wd26451                      # disable warning: widening operator
            /wd26812                      # disable warning: non-class enum
            /wd4201                       # disable warning: nameless struct/union
            /w45038                       # enable warning: member1 will be initialized after member2
            $<$<CONFIG:Release>:/Zi>      # enable debug info in (full) Release
        )
        target_link_options(${target} PRIVATE
            $<$<CONFIG:Release>:/debug>   # enable debug info in (full) Release
        )
    else()
        target_compile_options(${target} PRIVATE
            -Wall                             # enable "all" warnings
            -Wextra                           # enable extra warnings
            -Werror                           # warnings as errors
            -Wno-unused-parameter             # disable warning: unused parameter
            -Wno-missing-field-initializers   # disable warning: missing field initializer
        )
    endif()
endfunction()

# Sets warning level for third-party libraries (suppress warnings but not errors)
function(qre_set_target_thirdparty_warnings target)
    if(MSVC)
        target_compile_options(${target} PRIVATE
            /W1                           # lower warning level for third-party
        )
    else()
        target_compile_options(${target} PRIVATE
            -w                            # suppress all warnings for third-party
        )
    endif()
endfunction()

set(qre_src
    src/math/float4.cpp
    src/text/json.cpp
    src/text/lexer.cpp
    src/text/unicode.cpp
    src/os/os.cpp
    src/os/threads.cpp
    src/configurationfile.cpp
    src/DDS.h
    src/image.cpp
    src/stb_image.h
    src/stb_image_write.h
    src/wuffs-v0.4.h
)

set(qre_include
    include/qre/math/float4.h
    include/qre/math/hash.h
    include/qre/math/random.h
    include/qre/math/vecmath.h
    include/qre/math/vecmath.inl
    include/qre/memory/align.h
    include/qre/memory/BumpAllocator.h
    include/qre/memory/IntrusiveList.h
    include/qre/memory/FreeList.h
    include/qre/memory/ObjectPool.h
    include/qre/memory/RefCountPtr.h
    include/qre/memory/RelPtr.h
    include/qre/memory/StaticQueue.h
    include/qre/memory/StaticVector.h
    include/qre/os/os.h
    include/qre/os/threads.h
    include/qre/text/json.h
    include/qre/text/lexer.h
    include/qre/text/textutil.h
    include/qre/text/unicode.h
    include/qre/algorithm.h
    include/qre/common.h
    include/qre/configurationfile.h
    include/qre/image.h
)

if(MSVC)
    set(qre_misc ${qre_misc}
        src/qre.natvis
    )
    if(CMAKE_SYSTEM_PROCESSOR STREQUAL "AMD64" OR CMAKE_SYSTEM_PROCESSOR STREQUAL "x86_64")
        set(qre_misc ${qre_misc}
            src/qre_x64.natvis
        )
    endif()
endif()

if(WIN32)
    set(qre_src ${qre_src}
        src/os/os_win32.cpp
    )
elseif(ANDROID)
    set(qre_src ${qre_src}
        src/os/os_android.cpp
    )
elseif(CMAKE_SYSTEM_NAME MATCHES "Linux")
    # Check libbsd is installed.
    CHECK_INCLUDE_FILE("bsd/string.h"
        BSD_INSTALLED
    )

    if(NOT BSD_INSTALLED)
        # Remove FALSE value from the cache, so next run
        # the include file will be rechecked.
        unset(BSD_INSTALLED CACHE)

        message(FATAL_ERROR "Unable to detect 'bsd' library. Install libbsd-dev and rerun cmake.")
    endif(NOT BSD_INSTALLED)

    set(qre_src ${qre_src}
        src/os/os_linux.cpp
    )
endif()

add_library(qre STATIC ${qre_src} ${qre_include} ${qre_misc})
target_compile_features(qre PUBLIC cxx_std_20)
target_include_directories(qre PUBLIC include)
qre_set_target_recommended_warnings(qre)
target_compile_definitions(qre PUBLIC "$<$<CONFIG:RelWithDebInfo>:QRE_ENABLE_ASSERT=1>")

if(CMAKE_GENERATOR MATCHES "Visual Studio" AND NOT (CMAKE_GENERATOR_PLATFORM STREQUAL ""))
    if(CMAKE_GENERATOR_PLATFORM STREQUAL "x64" OR CMAKE_GENERATOR_PLATFORM STREQUAL "X64")
        if(QRE_ENABLE_AVX2)
            if(MSVC)
                target_compile_options(qre PUBLIC /arch:AVX2)
            else()
                target_compile_options(qre PUBLIC -mavx2 -mfma)
            endif()
        else()
            if(NOT MSVC)
                target_compile_options(qre PUBLIC -msse4.2)
            endif()
        endif()
    endif()
else()
    if(CMAKE_SYSTEM_PROCESSOR STREQUAL "AMD64" OR CMAKE_SYSTEM_PROCESSOR STREQUAL "x86_64")
        if(QRE_ENABLE_AVX2)
            if(MSVC)
                target_compile_options(qre PUBLIC /arch:AVX2)
            else()
                target_compile_options(qre PUBLIC -mavx2 -mfma)
            endif()
        else()
            if(NOT MSVC)
                target_compile_options(qre PUBLIC -msse4.2)
            endif()
        endif()
    endif()
endif()

if(CMAKE_SYSTEM_NAME MATCHES "Linux")
    target_link_libraries(qre PUBLIC bsd m pthread)
endif()

source_group(TREE ${CMAKE_CURRENT_SOURCE_DIR}/src PREFIX src FILES ${qre_src})
source_group(TREE ${CMAKE_CURRENT_SOURCE_DIR}/include/qre PREFIX include FILES ${qre_include})

if(QRE_BUILD_UNIT_TESTS)
    message(FATAL_ERROR "QRE unit tests are excluded from the artEngine offline vendored build")

    set(qre_test_files
        test/algorithm.cpp
        test/hash.cpp
        test/logging.cpp
        test/StaticVector.cpp
        test/threads.cpp
        test/type_traits.cpp
        test/vecmath.cpp
        test/os.cpp
        test/random.cpp
    )

    add_executable(qre_test ${qre_test_files})
    target_link_libraries(qre_test PUBLIC qre PRIVATE GTest::gtest_main)
    qre_set_target_recommended_warnings(qre_test)

    # Suppress warnings for GoogleTest third-party library
    qre_set_target_thirdparty_warnings(gtest)
    qre_set_target_thirdparty_warnings(gtest_main)
    qre_set_target_thirdparty_warnings(gmock)
    
    source_group(TREE ${CMAKE_CURRENT_SOURCE_DIR}/test PREFIX test FILES ${qre_test_files})

    include(GoogleTest)
    gtest_discover_tests(qre_test 
        DISCOVERY_TIMEOUT 60
        DISCOVERY_MODE PRE_TEST
    )
endif()
