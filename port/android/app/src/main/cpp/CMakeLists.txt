cmake_minimum_required(VERSION 3.22)

project(gtasa_android C)

set(CMAKE_C_STANDARD 11)
set(CMAKE_C_STANDARD_REQUIRED ON)

# android_native_app_glue ships with the NDK; build it into libmain.so so the
# APK needs no extra shared object.
add_library(native_app_glue STATIC
    ${ANDROID_NDK}/sources/android/native_app_glue/android_native_app_glue.c)
target_include_directories(native_app_glue PUBLIC
    ${ANDROID_NDK}/sources/android/native_app_glue)
target_link_libraries(native_app_glue android log)

# android.app.NativeActivity loads "libmain.so" (android.app.lib_name).
add_library(main SHARED main.c)

target_compile_options(main PRIVATE -Wall -Wextra -O2)

target_link_libraries(main
    native_app_glue
    android
    log
    EGL
    GLESv2)
