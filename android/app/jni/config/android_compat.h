/* Forced into every game source of the Android build: glibc functions the
   Linux code uses that Android's C library (bionic) does not have. */
#ifndef CTP2_ANDROID_COMPAT_H
#define CTP2_ANDROID_COMPAT_H

#if defined(__ANDROID__)
#include <stdio.h>
#include <stdlib.h>

/* glibc: the absolute path, malloc'ed. */
static inline char *canonicalize_file_name(const char *path) { return realpath(path, NULL); }

/* glibc: close every open stream; the game calls it only right before exit(). */
static inline int fcloseall(void) { return 0; }

/* <execinfo.h> has backtrace() only from Android 13 (API 33); the game
   uses it for crash reports only. */
#if __ANDROID_API__ < 33
static inline int backtrace(void **frames, int size) { (void)frames; (void)size; return 0; }
static inline void backtrace_symbols_fd(void *const *frames, int size, int fd) { (void)frames; (void)size; (void)fd; }
#endif
#endif

#endif
