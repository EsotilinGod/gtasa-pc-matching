/*
 * bionic's backtrace()/backtrace_symbols_fd() are Android 13 (API 33) and
 * later; minSdk is 24. This shim stands in for <execinfo.h> on Android so the
 * Linux port's hang watchdog and crash handler compile and link: the
 * backtraces come back empty, while the game state and signal number are
 * still written to logcat (port/android/platform/android_compat.c has the
 * definitions).
 */
#ifndef GTASA_ANDROID_EXECINFO_H
#define GTASA_ANDROID_EXECINFO_H

#ifdef __cplusplus
extern "C" {
#endif

int backtrace(void **buffer, int size);
void backtrace_symbols_fd(void *const *buffer, int size, int fd);

#ifdef __cplusplus
}
#endif

#endif
