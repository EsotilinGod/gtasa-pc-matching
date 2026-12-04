cmake_minimum_required(VERSION 3.22)

project(gtasa_android C)

set(CMAKE_C_STANDARD 11)
set(CMAKE_C_STANDARD_REQUIRED ON)

# android.app.NativeActivity looks up ANativeActivity_onCreate with dlsym, so
# that object must be linked in explicitly. Compiling android_native_app_glue.c
# into libmain.so directly keeps it (a static library member would be dropped
# as unreferenced, and the app would crash before android_main runs).
add_library(main SHARED
    main.c
    ${ANDROID_NDK}/sources/android/native_app_glue/android_native_app_glue.c)

target_include_directories(main PRIVATE
    ${ANDROID_NDK}/sources/android/native_app_glue)

target_compile_options(main PRIVATE -Wall -Wextra -O2)

target_link_libraries(main
    android
    log
    EGL
    GLESv2
    m)
