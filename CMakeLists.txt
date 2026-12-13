cmake_minimum_required(VERSION 3.21)
project(shadcn_vi LANGUAGES CXX)

# The library: header-only.
add_library(shadcn_vi INTERFACE)
add_library(shadcn_vi::shadcn_vi ALIAS shadcn_vi)
target_include_directories(shadcn_vi INTERFACE ${CMAKE_CURRENT_SOURCE_DIR}/include)
target_compile_features(shadcn_vi INTERFACE cxx_std_20)

if(NOT PROJECT_IS_TOP_LEVEL)
  return()
endif()

enable_testing()
add_executable(shadcn_vi_tests tests/tests.cpp)
target_link_libraries(shadcn_vi_tests PRIVATE shadcn_vi)
if(MSVC)
  target_compile_options(shadcn_vi_tests PRIVATE /W4 /permissive- /utf-8 /EHsc)
else()
  target_compile_options(shadcn_vi_tests PRIVATE -Wall -Wextra)
endif()
add_test(NAME shadcn_vi_tests COMMAND shadcn_vi_tests)

# The preview (Windows, GDI+): renders docs/*.png. Needs the ScriptHook VI SDK's shvi/ui.hpp for text widths.
set(SHVI_SDK "C:/dev/tools/shvi-sdk-0.4.0" CACHE PATH "Unpacked shvi-sdk-0.4.0")
set(SHADCN_VI_PLAYER_UI "${CMAKE_CURRENT_SOURCE_DIR}/../vi-spotify-radio/src/player_ui.cpp" CACHE FILEPATH
    "vi-spotify-radio's player_ui.cpp, to render its panel in the preview (empty: skip)")
if(WIN32 AND MSVC AND EXISTS "${SHVI_SDK}/sdk/include/shvi/ui.hpp")
  add_executable(shadcn_vi_preview preview/preview.cpp)
  target_link_libraries(shadcn_vi_preview PRIVATE shadcn_vi gdiplus)
  target_include_directories(shadcn_vi_preview PRIVATE "${SHVI_SDK}/sdk/include")
  target_compile_definitions(shadcn_vi_preview PRIVATE WIN32_LEAN_AND_MEAN NOMINMAX UNICODE _UNICODE)
  target_compile_options(shadcn_vi_preview PRIVATE /W4 /permissive- /utf-8 /EHsc)
  if(SHADCN_VI_PLAYER_UI AND EXISTS "${SHADCN_VI_PLAYER_UI}")
    get_filename_component(_player_dir "${SHADCN_VI_PLAYER_UI}" DIRECTORY)
    target_include_directories(shadcn_vi_preview PRIVATE "${_player_dir}")
    target_compile_definitions(shadcn_vi_preview PRIVATE "SHADCN_VI_PLAYER_UI=\"${SHADCN_VI_PLAYER_UI}\"")
  endif()
  add_custom_target(preview
    COMMAND shadcn_vi_preview "${CMAKE_CURRENT_SOURCE_DIR}/docs" "${CMAKE_CURRENT_BINARY_DIR}/preview_cache"
    DEPENDS shadcn_vi_preview
    COMMENT "Rendering docs/*.png")
endif()
