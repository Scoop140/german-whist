cmake_minimum_required(VERSION 3.16)
project(GermanWhist VERSION 1.0.0 LANGUAGES C)

# German Whist 1.0 build.
# Windows (MinGW-w64): cmake -G "MinGW Makefiles" -DSDL2_ROOT=<unpacked SDL2-devel-2.x-mingw> ..
# Linux: install libsdl2-dev, then cmake .. && make

set(CMAKE_C_STANDARD 99)
set(CMAKE_C_STANDARD_REQUIRED ON)
if(NOT CMAKE_BUILD_TYPE)
  set(CMAKE_BUILD_TYPE Release)
endif()

if(CMAKE_C_COMPILER_ID MATCHES "GNU|Clang")
  add_compile_options(-Wall -Wextra -Wno-unused-parameter -Wno-missing-field-initializers)
endif()

set(ENGINE_SOURCES
  src/cards.c src/rules.c src/scoring.c src/ai.c src/ai_search.c
  src/game.c src/savegame.c src/config.c src/statistics.c)

set(UI_SOURCES
  src/main.c src/graphics.c src/font.c src/font_data.c src/cardart.c src/input.c
  src/animation.c src/sound.c src/menus.c src/help.c src/history.c src/tutorial.c src/play.c)

# The rules engine is a separate library so it can be tested without a window.
add_library(gwengine STATIC ${ENGINE_SOURCES})
if(NOT WIN32)
  target_compile_definitions(gwengine PUBLIC _POSIX_C_SOURCE=200809L)
  target_link_libraries(gwengine PUBLIC m)
endif()

add_executable(gw_tests tests/test_main.c)
target_link_libraries(gw_tests PRIVATE gwengine)
if(WIN32 AND MINGW)
  target_link_options(gw_tests PRIVATE -static)
endif()

enable_testing()
add_test(NAME rules_engine COMMAND gw_tests 1000 20 0 WORKING_DIRECTORY ${CMAKE_BINARY_DIR})

if(WIN32)
  # The CMake files inside the SDL2 2.30.x MinGW package contain hard-coded
  # build paths, so SDL2 is imported directly from SDL2_ROOT (the unpacked
  # SDL2-devel-2.x-mingw package) and linked statically.
  set(SDL2_ROOT "" CACHE PATH "Unpacked SDL2-devel-2.x-mingw package")
  if(NOT EXISTS "${SDL2_ROOT}/x86_64-w64-mingw32/lib/libSDL2.a")
    message(FATAL_ERROR "Set SDL2_ROOT to the unpacked SDL2 MinGW development package")
  endif()
  set(SDL2_ARCH "${SDL2_ROOT}/x86_64-w64-mingw32")
  add_library(SDL2_static STATIC IMPORTED)
  set_target_properties(SDL2_static PROPERTIES
    IMPORTED_LOCATION "${SDL2_ARCH}/lib/libSDL2.a"
    INTERFACE_INCLUDE_DIRECTORIES "${SDL2_ARCH}/include/SDL2")
  add_library(SDL2_main STATIC IMPORTED)
  set_target_properties(SDL2_main PROPERTIES IMPORTED_LOCATION "${SDL2_ARCH}/lib/libSDL2main.a")
  add_executable(GermanWhist WIN32 ${UI_SOURCES} assets/GermanWhist.rc)
  target_link_libraries(GermanWhist PRIVATE gwengine mingw32 SDL2_main SDL2_static
    m dinput8 dxguid dxerr8 user32 gdi32 winmm imm32 ole32 oleaut32 shell32 setupapi version uuid hid)
  target_link_options(GermanWhist PRIVATE -static -mwindows)
else()
  find_package(SDL2 REQUIRED CONFIG)
  add_executable(GermanWhist ${UI_SOURCES})
  target_link_libraries(GermanWhist PRIVATE gwengine SDL2::SDL2)
endif()
