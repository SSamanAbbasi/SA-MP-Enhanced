cmake_minimum_required(VERSION 3.25)
project(SAMPE VERSION 0.1.0 LANGUAGES CXX)

if(NOT WIN32 OR NOT MSVC OR NOT CMAKE_CXX_COMPILER_ID STREQUAL "MSVC"
   OR NOT CMAKE_CXX_COMPILER_ARCHITECTURE_ID STREQUAL "X86")
    message(FATAL_ERROR "Use the MSVC x86 developer environment and the Ninja generator.")
endif()

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
add_compile_definitions(UNICODE _UNICODE WINVER=0x0601 _WIN32_WINNT=0x0601 NOMINMAX)
add_compile_options(/W4 /permissive- /sdl /utf-8 /arch:SSE2)
add_link_options(/DYNAMICBASE /NXCOMPAT /SAFESEH)

add_library(sampe_installation STATIC src/installation.cpp)
target_include_directories(sampe_installation PUBLIC include)

add_library(sampe_settings STATIC src/settings.cpp)
target_include_directories(sampe_settings PUBLIC include)
target_link_libraries(sampe_settings PUBLIC advapi32)

add_library(sampe_assets STATIC src/assets/img.cpp)
target_include_directories(sampe_assets PUBLIC include)

add_executable(sampe WIN32 src/launcher.cpp)
target_link_libraries(sampe PRIVATE sampe_installation sampe_settings ole32 shell32 uuid gdi32)
target_link_options(sampe PRIVATE /SUBSYSTEM:WINDOWS,6.01)

add_executable(sampe-img-check src/img_check.cpp)
target_link_libraries(sampe-img-check PRIVATE sampe_assets)

include(CTest)
if(BUILD_TESTING)
    add_executable(installation_tests tests/installation_tests.cpp)
    target_link_libraries(installation_tests PRIVATE sampe_installation)
    add_test(NAME installation.inspect COMMAND installation_tests)
    add_executable(img_tests tests/img_tests.cpp)
    target_link_libraries(img_tests PRIVATE sampe_assets)
    add_test(NAME assets.img_directory COMMAND img_tests)
    add_executable(settings_tests tests/settings_tests.cpp)
    target_link_libraries(settings_tests PRIVATE sampe_settings)
    add_test(NAME settings.round_trip COMMAND settings_tests)
    add_test(NAME settings.player_name COMMAND settings_tests --player-name)
    add_test(NAME launcher.rejects_invalid_local_port COMMAND sampe --connect-local . 65536)
    set_tests_properties(launcher.rejects_invalid_local_port PROPERTIES WILL_FAIL TRUE TIMEOUT 5)
endif()
