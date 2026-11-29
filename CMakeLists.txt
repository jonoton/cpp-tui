cmake_minimum_required(VERSION 3.10)
project(cpptui)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
if(CMAKE_PROJECT_NAME STREQUAL PROJECT_NAME)
    set(CMAKE_EXPORT_COMPILE_COMMANDS ON)
endif()

if(MSVC)
    add_compile_options(/utf-8)
endif()

add_library(cpptui INTERFACE)
add_library(cpptui::cpptui ALIAS cpptui)
target_include_directories(cpptui INTERFACE ${CMAKE_CURRENT_SOURCE_DIR})

if(CMAKE_PROJECT_NAME STREQUAL PROJECT_NAME)
    set(CPPTUI_BUILD_EXAMPLES_DEFAULT ON)
    set(CPPTUI_BUILD_TESTS_DEFAULT ON)
else()
    set(CPPTUI_BUILD_EXAMPLES_DEFAULT OFF)
    set(CPPTUI_BUILD_TESTS_DEFAULT OFF)
endif()

option(CPPTUI_BUILD_EXAMPLES "Build the example programs" ${CPPTUI_BUILD_EXAMPLES_DEFAULT})
option(CPPTUI_BUILD_TESTS "Build the automated unit tests" ${CPPTUI_BUILD_TESTS_DEFAULT})
option(CPPTUI_SANITIZE "Enable ASan/UBSan sanitizers for test builds" OFF)
option(CPPTUI_FUZZ "Build libFuzzer targets (requires Clang)" OFF)

if(CPPTUI_BUILD_EXAMPLES)
    file(GLOB EXAMPLE_SOURCES "examples/*.cpp")
    foreach(EXAMPLE_SOURCE ${EXAMPLE_SOURCES})
        get_filename_component(EXAMPLE_NAME ${EXAMPLE_SOURCE} NAME_WE)
        add_executable(${EXAMPLE_NAME} ${EXAMPLE_SOURCE})
        target_link_libraries(${EXAMPLE_NAME} PRIVATE cpptui::cpptui)
    endforeach()
endif()

if(CPPTUI_BUILD_TESTS)
    enable_testing()
    set(CPPTUI_TEST_SOURCES
        tests/main.cpp
        tests/test_vtparser.cpp
        tests/test_text.cpp
        tests/test_buffer.cpp
        tests/test_render_diff.cpp
        tests/test_layout.cpp
        tests/test_snapshots.cpp
        tests/test_widgets.cpp
        tests/test_app_focus.cpp
    )
    add_executable(cpptui_tests ${CPPTUI_TEST_SOURCES})
    target_link_libraries(cpptui_tests PRIVATE cpptui::cpptui)
    target_include_directories(cpptui_tests PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}/tests
        ${CMAKE_CURRENT_SOURCE_DIR}/tests/third_party
    )
    target_compile_definitions(cpptui_tests PRIVATE
        CPPTUI_NO_SYSTEM_CLIPBOARD
        CPPTUI_SOURCE_DIR="${CMAKE_CURRENT_SOURCE_DIR}"
    )
    if(NOT MSVC)
        target_compile_options(cpptui_tests PRIVATE -Wall -Wextra)
    endif()
    if(CPPTUI_SANITIZE)
        if(MSVC)
            target_compile_options(cpptui_tests PRIVATE /fsanitize=address)
            set_property(TARGET cpptui_tests APPEND_STRING PROPERTY LINK_FLAGS " /INCREMENTAL:NO")
            get_filename_component(_cpptui_msvc_bin_dir "${CMAKE_CXX_COMPILER}" DIRECTORY)
            file(GLOB _cpptui_asan_dlls "${_cpptui_msvc_bin_dir}/clang_rt.asan*dynamic*.dll")
            if(_cpptui_asan_dlls)
                add_custom_command(TARGET cpptui_tests POST_BUILD
                    COMMAND ${CMAKE_COMMAND} -E copy_if_different ${_cpptui_asan_dlls} $<TARGET_FILE_DIR:cpptui_tests>
                    COMMENT "Copying MSVC ASan runtime DLL(s)"
                )
            endif()
        else()
            target_compile_options(cpptui_tests PRIVATE -fsanitize=address,undefined -fno-omit-frame-pointer)
            target_link_libraries(cpptui_tests PRIVATE -fsanitize=address,undefined)
        endif()
    endif()
    add_test(NAME cpptui_tests COMMAND cpptui_tests)
endif()

if(CPPTUI_FUZZ)
    if(NOT CMAKE_CXX_COMPILER_ID MATCHES "Clang")
        message(FATAL_ERROR "CPPTUI_FUZZ requires Clang (e.g. -DCMAKE_CXX_COMPILER=clang++)")
    endif()
    add_executable(fuzz_vtparser tests/fuzz_vtparser.cpp)
    target_link_libraries(fuzz_vtparser PRIVATE cpptui::cpptui -fsanitize=fuzzer,address,undefined)
    target_compile_options(fuzz_vtparser PRIVATE -fsanitize=fuzzer,address,undefined -fno-omit-frame-pointer -Wall -Wextra)
endif()
