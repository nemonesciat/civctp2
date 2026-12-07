/* config.h for the Android build (what configure writes on Linux). */
#ifndef CTP2_ANDROID_CONFIG_H
#define CTP2_ANDROID_CONFIG_H

#define LINUX 1
#define USE_SDL 1
#define USE_COM_REPLACEMENT 1
#define HAVE_PRAGMA_ONCE 1
#define HAVE_LIMITS_H 1
#define HAVE_SYS_PARAM_H 1
#define HAVE_UNISTD_H 1
#define _TIFF_DATA_TYPEDEFS_ 1
#define _BFR_ 1
#define CTP2_ENABLE_SLICDEBUG 1
#define AUTOMAKE_INVOKES_YACC 1
#define YYDEBUG 9

#define FILE_SEP "/"
#define FILE_SEPC '/'
#define PATH_SEP ":"
#define PATH_SEPC ':'

#define HAVE_DLFCN_H 1
#define HAVE_INTTYPES_H 1
#define HAVE_MEMORY_H 1
#define HAVE_STDINT_H 1
#define HAVE_STDLIB_H 1
#define HAVE_STRINGS_H 1
#define HAVE_STRING_H 1
#define HAVE_SYS_STAT_H 1
#define HAVE_SYS_TYPES_H 1
#define STDC_HEADERS 1

#define PACKAGE "ctp2"
#define PACKAGE_NAME "ctp2"
#define PACKAGE_STRING "ctp2 1.2"
#define PACKAGE_TARNAME "ctp2"
#define PACKAGE_VERSION "1.2"
#define PACKAGE_BUGREPORT ""
#define VERSION "1.2"

/* Where civpaths.txt is looked for; the game's data is copied to the app's
   external files folder (adb push, see android/README.md). */
#define PACKAGE_DATADIR "/sdcard/Android/data/org.ctp2.overhaul/files"
#define PACKAGE_SYSCONFDIR "/sdcard/Android/data/org.ctp2.overhaul/files"

#endif
