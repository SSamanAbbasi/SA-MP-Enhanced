cmake_minimum_required(VERSION 3.25)
project(SAMPE VERSION 0.1.0 LANGUAGES CXX RC)

if(NOT WIN32 OR NOT MSVC OR NOT CMAKE_CXX_COMPILER_ID STREQUAL "MSVC"
   OR NOT CMAKE_CXX_COMPILER_ARCHITECTURE_ID STREQUAL "X86")
    message(FATAL_ERROR "Use the MSVC x86 developer environment and the Ninja generator.")
endif()

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
add_compile_definitions(UNICODE _UNICODE WINVER=0x0601 _WIN32_WINNT=0x0601 NOMINMAX)
add_compile_options("$<$<COMPILE_LANGUAGE:CXX>:/W4;/permissive-;/sdl;/utf-8;/arch:SSE2>")
add_link_options(/DYNAMICBASE /NXCOMPAT /SAFESEH)

add_library(sampe_installation STATIC src/installation.cpp src/preflight.cpp)
target_link_libraries(sampe_installation PUBLIC bcrypt)
target_include_directories(sampe_installation PUBLIC include)

add_library(sampe-runtime MODULE src/runtime/window.cpp src/runtime/exports.def)
target_link_libraries(sampe-runtime PRIVATE sampe_installation sampe_engine comctl32 user32)
set_target_properties(sampe-runtime PROPERTIES PREFIX "" SUFFIX ".asi"
    LIBRARY_OUTPUT_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}/components"
    RUNTIME_OUTPUT_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}/components")

add_library(sampe_timing STATIC src/runtime/timing.cpp)
target_include_directories(sampe_timing PUBLIC include)

add_library(sampe_engine STATIC src/runtime/engine.cpp)
target_link_libraries(sampe_engine PUBLIC sampe_timing user32)

add_library(sampe_settings STATIC src/settings.cpp)
target_include_directories(sampe_settings PUBLIC include)
target_link_libraries(sampe_settings PUBLIC advapi32)

add_library(sampe_assets STATIC src/assets/img.cpp src/assets/renderware.cpp src/assets/map.cpp)
target_include_directories(sampe_assets PUBLIC include)

add_library(sampe_server_query STATIC src/server_query.cpp)
target_include_directories(sampe_server_query PUBLIC include)
target_link_libraries(sampe_server_query PUBLIC ws2_32)

set(runtime_rc "${CMAKE_CURRENT_BINARY_DIR}/runtime.rc")
add_custom_command(OUTPUT "${runtime_rc}"
    COMMAND "${CMAKE_COMMAND}" "-DPLUGIN=$<TARGET_FILE:sampe-runtime>" "-DOUTPUT=${runtime_rc}"
        -P "${CMAKE_CURRENT_SOURCE_DIR}/scripts/embed-runtime.cmake"
    DEPENDS sampe-runtime scripts/embed-runtime.cmake docs/RUNTIME_NOTICES.md
    VERBATIM)
add_library(sampe_bundle STATIC src/bundled_runtime.cpp src/client_package.cpp)
target_link_libraries(sampe_bundle PUBLIC sampe_installation sampe_settings)
add_executable(sampe WIN32 src/launcher.cpp "${runtime_rc}")
target_link_libraries(sampe PRIVATE sampe_bundle sampe_settings ole32 shell32 uuid gdi32)
target_link_options(sampe PRIVATE /SUBSYSTEM:WINDOWS,6.01)
install(TARGETS sampe RUNTIME DESTINATION .)

add_executable(sampe-img-check src/img_check.cpp)
target_link_libraries(sampe-img-check PRIVATE sampe_assets)

include(CTest)
if(BUILD_TESTING)
    add_executable(package_tests tests/package_tests.cpp)
    target_link_libraries(package_tests PRIVATE sampe_bundle)
    add_test(NAME launcher.client_package COMMAND package_tests)
    add_executable(bundle_tests tests/bundle_tests.cpp)
    target_link_libraries(bundle_tests PRIVATE sampe_bundle)
    add_test(NAME launcher.bundled_runtime COMMAND bundle_tests "$<TARGET_FILE:sampe>" "$<TARGET_FILE:sampe-runtime>")
    add_test(NAME launcher.runtime_integrity COMMAND sampe --check-runtime)
    set_tests_properties(launcher.bundled_runtime launcher.runtime_integrity PROPERTIES TIMEOUT 15)
    enable_language(ASM_MASM)
    add_executable(engine_host tests/game_layout.asm tests/engine_host.cpp)
    target_link_libraries(engine_host PRIVATE dinput8 dxguid)
    target_compile_options(engine_host PRIVATE "$<$<COMPILE_LANGUAGE:ASM_MASM>:/safeseh>")
    # Only the synthetic host must emulate the fixed US 1.0 address space.
    target_link_options(engine_host PRIVATE /BASE:0x400000 /DYNAMICBASE:NO /FIXED /INCREMENTAL:NO)
    add_test(NAME runtime.binding COMMAND ${CMAKE_COMMAND}
        "-DHOST=$<TARGET_FILE:engine_host>" "-DPLUGIN=$<TARGET_FILE:sampe-runtime>"
        -P "${CMAKE_CURRENT_SOURCE_DIR}/tests/runtime_fixture.cmake")
    set_tests_properties(runtime.binding PROPERTIES TIMEOUT 20)
    add_executable(engine_tests tests/engine_tests.cpp)
    target_include_directories(engine_tests PRIVATE src/runtime)
    target_link_libraries(engine_tests PRIVATE sampe_engine sampe_installation d3d9)
    add_test(NAME runtime.devices COMMAND engine_tests)
    add_executable(timing_tests tests/timing_tests.cpp)
    target_link_libraries(timing_tests PRIVATE sampe_timing)
    add_test(NAME runtime.timing COMMAND timing_tests)
    add_executable(runtime_host tests/runtime_host.cpp)
    target_link_libraries(runtime_host PRIVATE user32)
    add_test(NAME runtime.window COMMAND ${CMAKE_COMMAND}
        "-DHOST=$<TARGET_FILE:runtime_host>" "-DPLUGIN=$<TARGET_FILE:sampe-runtime>"
        -P "${CMAKE_CURRENT_SOURCE_DIR}/tests/runtime_fixture.cmake")
    set_tests_properties(runtime.window PROPERTIES TIMEOUT 20)
    add_executable(map_tests tests/map_tests.cpp)
    target_link_libraries(map_tests PRIVATE sampe_assets)
    add_test(NAME assets.maps COMMAND map_tests)
    add_executable(renderware_tests tests/renderware_tests.cpp)
    target_link_libraries(renderware_tests PRIVATE sampe_assets)
    add_test(NAME assets.renderware COMMAND renderware_tests)
    add_executable(preflight_tests tests/preflight_tests.cpp)
    target_link_libraries(preflight_tests PRIVATE sampe_installation)
    add_test(NAME installation.preflight COMMAND preflight_tests)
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
    add_executable(server_query_tests tests/server_query_tests.cpp)
    target_link_libraries(server_query_tests PRIVATE sampe_server_query)
    add_test(NAME query.info_parser COMMAND server_query_tests parser)
    add_test(NAME query.loopback_transport COMMAND server_query_tests loopback)
    set_tests_properties(query.loopback_transport PROPERTIES TIMEOUT 15)
    add_test(NAME launcher.rejects_invalid_local_port COMMAND sampe --connect-local . 65536)
    set_tests_properties(launcher.rejects_invalid_local_port PROPERTIES WILL_FAIL TRUE TIMEOUT 5)
endif()
