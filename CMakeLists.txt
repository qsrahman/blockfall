cmake_minimum_required(VERSION 3.22)

project(Blockfall LANGUAGES C CXX VERSION 1.0.1)

if(APPLE)
  if(NOT CMAKE_OSX_DEPLOYMENT_TARGET)
    set(CMAKE_OSX_DEPLOYMENT_TARGET "11.0" CACHE STRING "Minimum supported macOS version")
  endif()
  if(NOT CMAKE_OSX_ARCHITECTURES)
    set(CMAKE_OSX_ARCHITECTURES "arm64" CACHE STRING "Target macOS architecture (Apple Silicon only)")
  endif()
endif()

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

include(FetchContent)

set(BUILD_EXAMPLES OFF CACHE BOOL "" FORCE)
FetchContent_Declare(
  raylib
  GIT_REPOSITORY https://github.com/raysan5/raylib.git
  GIT_TAG 6.2
  GIT_SHALLOW TRUE
)
FetchContent_MakeAvailable(raylib)

add_library(blockfall_core
  src/board.cpp
  src/board.h
  src/game.cpp
  src/game.h
  src/game_types.h
  src/persistence.cpp
  src/persistence.h
  src/piece.cpp
  src/piece.h
)

target_include_directories(blockfall_core
  PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}/src
)

target_compile_features(blockfall_core PUBLIC cxx_std_17)

add_library(blockfall_ui
  src/app_controller.cpp
  src/app_controller.h
  src/input_mapping.cpp
  src/input_mapping.h
  src/ui_layout.cpp
  src/ui_layout.h
  src/ui_state.h
)

target_link_libraries(blockfall_ui
  PUBLIC
    blockfall_core
)

target_include_directories(blockfall_ui
  PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}/src
)

target_compile_features(blockfall_ui PUBLIC cxx_std_17)

add_executable(blockfall
  src/main.cpp
  src/input.cpp
  src/input.h
  src/audio.cpp
  src/audio.h
  src/renderer.cpp
  src/renderer.h
  src/ui_draw.cpp
  src/ui_draw.h
)

target_link_libraries(blockfall
  PRIVATE
    blockfall_ui
    raylib
)

target_compile_definitions(blockfall PRIVATE BLOCKFALL_VERSION="${PROJECT_VERSION}")

if(APPLE)
  enable_language(OBJC)
  target_sources(blockfall PRIVATE src/platform_macos.m)
  target_link_libraries(blockfall PRIVATE "-framework AppKit")
endif()

if(APPLE)
  set_target_properties(blockfall PROPERTIES
    OUTPUT_NAME "Blockfall"
    MACOSX_BUNDLE TRUE
    MACOSX_BUNDLE_BUNDLE_NAME "Blockfall"
    MACOSX_BUNDLE_GUI_IDENTIFIER "com.qsrahman.blockfall"
    MACOSX_BUNDLE_BUNDLE_VERSION "${PROJECT_VERSION}"
    MACOSX_BUNDLE_SHORT_VERSION_STRING "${PROJECT_VERSION}"
    MACOSX_BUNDLE_ICON_FILE "Blockfall.icns"
    MACOSX_BUNDLE_COPYRIGHT "Blockfall contributors"
    MACOSX_BUNDLE_INFO_PLIST "${CMAKE_CURRENT_SOURCE_DIR}/packaging/macos/Info.plist.in"
  )
  set(BLOCKFALL_ASSET_DIR "$<TARGET_BUNDLE_CONTENT_DIR:blockfall>/Resources/assets")
else()
  set(BLOCKFALL_ASSET_DIR "$<TARGET_FILE_DIR:blockfall>/assets")
endif()

add_custom_command(
  TARGET blockfall POST_BUILD
  COMMAND ${CMAKE_COMMAND} -E copy_directory
    "${CMAKE_CURRENT_SOURCE_DIR}/assets"
    "${BLOCKFALL_ASSET_DIR}"
  COMMENT "Copying assets into app resources"
)

if(APPLE)
  find_program(BLOCKFALL_CODESIGN codesign)
  add_custom_command(
    TARGET blockfall POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy_if_different
      "${CMAKE_CURRENT_SOURCE_DIR}/packaging/macos/Blockfall.icns"
      "$<TARGET_BUNDLE_CONTENT_DIR:blockfall>/Resources/Blockfall.icns"
    COMMENT "Bundling app icon"
  )
  if(BLOCKFALL_CODESIGN)
    add_custom_command(
      TARGET blockfall POST_BUILD
      COMMAND ${BLOCKFALL_CODESIGN} --force --sign - "$<TARGET_BUNDLE_DIR:blockfall>"
      COMMENT "Ad-hoc signing Blockfall.app"
      VERBATIM
    )
  endif()
endif()

add_executable(blockfall_tests
  tests/test_main.cpp
  tests/board_tests.cpp
  tests/piece_tests.cpp
  tests/srs_tests.cpp
  tests/queue_tests.cpp
  tests/game_lifecycle_tests.cpp
  tests/game_movement_tests.cpp
  tests/game_scoring_tests.cpp
  tests/persistence_tests.cpp
  tests/controller_tests.cpp
  tests/input_tests.cpp
  tests/game_test_access.h
  tests/game_test_helpers.h
  tests/test_support.h
)

target_link_libraries(blockfall_tests
  PRIVATE
    blockfall_ui
)

option(BLOCKFALL_SANITIZE "Build Blockfall targets with AddressSanitizer and UBSan" OFF)

# Warnings (and sanitizers) apply only to Blockfall-owned targets, never to raylib.
foreach(target IN ITEMS blockfall_core blockfall_ui blockfall blockfall_tests)
  if(MSVC)
    target_compile_options(${target} PRIVATE /W4)
  else()
    target_compile_options(${target} PRIVATE -Wall -Wextra -Wpedantic)
    if(BLOCKFALL_SANITIZE)
      target_compile_options(${target} PRIVATE -fsanitize=address,undefined -fno-omit-frame-pointer)
      target_link_options(${target} PRIVATE -fsanitize=address,undefined)
    endif()
  endif()
endforeach()

enable_testing()
add_test(NAME blockfall_tests COMMAND blockfall_tests)

