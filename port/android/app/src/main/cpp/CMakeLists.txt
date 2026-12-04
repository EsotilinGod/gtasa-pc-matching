cmake_minimum_required(VERSION 3.22)

project(gtasa_android C CXX)

set(CMAKE_C_STANDARD 11)
set(CMAKE_CXX_STANDARD 17)

get_filename_component(REPO_ROOT "${CMAKE_CURRENT_LIST_DIR}/../../../../../.." ABSOLUTE)
set(SDL2_DIR "${REPO_ROOT}/port/android/third_party/SDL2")

if(NOT EXISTS "${SDL2_DIR}/CMakeLists.txt")
    message(FATAL_ERROR
        "SDL2 not found at ${SDL2_DIR}. Run port/android/tools/fetch-sdl2.sh first.")
endif()

# Build SDL2 itself for Android; its Android backend (SDLActivity + JNI) is
# what the engine's window/input/audio layer expects.
set(SDL_SHARED ON CACHE BOOL "" FORCE)
set(SDL_STATIC OFF CACHE BOOL "" FORCE)
set(SDL_TEST OFF CACHE BOOL "" FORCE)
set(SDL_TESTS OFF CACHE BOOL "" FORCE)
set(SDL_INSTALL OFF CACHE BOOL "" FORCE)
add_subdirectory("${SDL2_DIR}" "${CMAKE_BINARY_DIR}/SDL2" EXCLUDE_FROM_ALL)

# android.app.lib_name is "main": SDLActivity loads libSDL2.so then libmain.so
# and calls SDL_main, which is what SDL_main.h renames main() to on Android.
add_library(main SHARED main.c)

target_compile_options(main PRIVATE -Wall -Wextra -O2)

target_link_libraries(main
    SDL2::SDL2
    android
    log
    EGL
    GLESv2
    m)
