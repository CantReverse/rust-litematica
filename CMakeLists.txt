cmake_minimum_required(VERSION 3.21)
project(RustLitematicaBlueprints LANGUAGES CXX)

set(client_source "${CMAKE_CURRENT_SOURCE_DIR}/src/client/p60")
add_library(litematica_blueprints INTERFACE)
target_include_directories(litematica_blueprints INTERFACE "${client_source}")
target_compile_features(litematica_blueprints INTERFACE cxx_std_20)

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
