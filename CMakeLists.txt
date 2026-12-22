cmake_minimum_required(VERSION 3.21)
project(RustLitematica LANGUAGES CXX)

set(client_source "${CMAKE_CURRENT_SOURCE_DIR}/src/client/p60")
add_library(litematica_blueprints INTERFACE)
target_include_directories(litematica_blueprints INTERFACE "${client_source}")
target_compile_features(litematica_blueprints INTERFACE cxx_std_20)

# A checkout without the local Rust pack can still build the offline tests.
set(client_default OFF)
if(WIN32 AND EXISTS "${client_source}/models/model-assets.bin")
  set(client_default ON)
endif()
option(RUST_LITEMATICA_BUILD_DLL "Build the Windows x64 P60 client" ${client_default})
if(RUST_LITEMATICA_BUILD_DLL)
  # Keep the large, asset-embedding development executables opt-in.
  add_subdirectory(src/client/p60 client EXCLUDE_FROM_ALL)
  add_custom_target(client_dll ALL DEPENDS RustSilentBuildC2U1P60)
else()
  message(STATUS "Offline build only. See README.md to generate the local pack and enable RUST_LITEMATICA_BUILD_DLL.")
endif()

include(CTest)
if(BUILD_TESTING)
  add_executable(preview_core_test "${client_source}/tests/preview_core_test.cpp")
  target_link_libraries(preview_core_test PRIVATE litematica_blueprints)
  add_test(NAME blueprint_preview COMMAND preview_core_test
    "${CMAKE_CURRENT_SOURCE_DIR}/blueprints/default-2x2.blueprint.json")

  if(WIN32)
    add_executable(settings_test "${client_source}/tests/settings_test.cpp")
    target_link_libraries(settings_test PRIVATE litematica_blueprints)
    target_compile_definitions(settings_test PRIVATE NOMINMAX)
    add_test(NAME settings_round_trip COMMAND settings_test)
  endif()
endif()
