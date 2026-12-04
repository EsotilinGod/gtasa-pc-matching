/*
 * bionic's backtrace()/backtrace_symbols_fd() are Android 13 (API 33) and
 * later; minSdk is 24, so the Linux port's hang watchdog and crash handler
 * get empty backtraces instead of a link failure. The game state and signal
 * number are still written to logcat by osw_linux.cpp's handler.
 */

#include <stddef.h>

int backtrace(void **buffer, int size)
{
    (void)buffer;
    (void)size;
    return 0;
}

void backtrace_symbols_fd(void *const *buffer, int size, int fd)
{
    (void)buffer;
    (void)size;
    (void)fd;
}
