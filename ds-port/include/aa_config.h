/* Nintendo DS(i) build configuration, derived from a Linux configure run.
   Drops SDL/GL/libxml2/png/curl/threads; extend as subsystems get ported. */
/* aa_config.h.  Generated from aa_config.h.in by configure.  */
/* aa_config.h.in.  Generated from configure.ac by autoheader.  */

/* AIX */
/* #undef AIX */

/* BeOS */
/* #undef BEOS */

/* Include pthread support for binary relocation? */

/* Define if your system deos not like the pointer tricks in eWall.h. */
/* #undef CAUTION_WALL */

/* Define if you wish to compile a dedicated server */
/* #undef DEDICATED */

/* Define if you dont want to use a custom memory manager. */
#define DONTUSEMEMMANAGER 1

/* Use binary relocation? */

/* enables zonesv1 */
/* #undef ENABLE_ZONESV1 */

/* enables zonesv2 */
#define ENABLE_ZONESV2 /**/

/* Define to 1 if you have the 'atan2f' function. */
#define HAVE_ATAN2F 1

/* define if the Boost library is available */
#define HAVE_BOOST /**/

/* define if the Boost::System library is available */

/* define if the Boost::Thread library is available */

/* Define to 1 if you have the 'clearenv' function. */

/* Define to 1 if you have the 'cosf' function. */
#define HAVE_COSF 1

/* Define if memory defines the std::align function. */
#define HAVE_CXX_ALIGN 1

/* Define to 1 if you have the 'exp10' function. */

/* Define to 1 if you have the 'exp10f' function. */

/* Define to 1 if you have the 'expf' function. */
#define HAVE_EXPF 1

/* Define to 1 if you have the 'fabsf' function. */
#define HAVE_FABSF 1

/* Define to 1 if you have the 'floorf' function. */
#define HAVE_FLOORF 1


/* Define to 1 if you have the <ftgl.h> header file. */

/* Define to 1 if you have the <GL/glew.h> header file. */

/* Define to 1 if you have the <google/protobuf/message.h> header file. */
#define HAVE_GOOGLE_PROTOBUF_MESSAGE_H 1

/* Define to 1 if you have the <inttypes.h> header file. */
#define HAVE_INTTYPES_H 1

/* libxml2 2.13 for ARM9 (ds-port/tools/build_deps.sh) */
#define HAVE_LIBXML2 1

/* a stand-in, src/render/rNDSSDL_mixer.h */
#define HAVE_LIBSDL_MIXER 1


/* Define to 1 if you have the 'protobuf' library (-lprotobuf). */
/* #undef HAVE_LIBPROTOBUF */

/* Define to 1 if you have the 'pthread' library (-lpthread). */

/* Define to 1 if you have the 'rt' library (-lrt). */





/* Define to 1 if you have the 'wsock32' library (-lwsock32). */
/* #undef HAVE_LIBWSOCK32 */


/* Define if you have the libxml2 library */

/* Define to 1 if you have the 'logf' function. */
#define HAVE_LOGF 1

/* Define to 1 if you have the 'pow10' function. */
/* #undef HAVE_POW10 */

/* Define to 1 if you have the 'pow10f' function. */
/* #undef HAVE_POW10F */

/* Define if you have POSIX threads libraries and header files. */





/* Define to 1 if you have the 'select' function. */
#define HAVE_SELECT 1

/* Define to 1 if you have the 'sinf' function. */
#define HAVE_SINF 1

/* Define if you have the type socklen_t. */
#define HAVE_SOCKLEN_T 1

/* Define to 1 if you have the 'sqrtf' function. */
#define HAVE_SQRTF 1

/* Define to 1 if you have the <stdint.h> header file. */
#define HAVE_STDINT_H 1

/* Define to 1 if you have the <stdio.h> header file. */
#define HAVE_STDIO_H 1

/* Define to 1 if you have the <stdlib.h> header file. */
#define HAVE_STDLIB_H 1

/* Define to 1 if you have the <strings.h> header file. */
#define HAVE_STRINGS_H 1

/* Define to 1 if you have the <string.h> header file. */
#define HAVE_STRING_H 1

/* Define to 1 if you have the <sys/stat.h> header file. */
#define HAVE_SYS_STAT_H 1

/* Define to 1 if you have the <sys/types.h> header file. */
#define HAVE_SYS_TYPES_H 1

/* Define to 1 if you have the 'tanf' function. */
#define HAVE_TANF 1

/* Define to 1 if you have the <time.h> header file. */
#define HAVE_TIME_H 1

/* Define to 1 if you have the <unistd.h> header file. */
#define HAVE_UNISTD_H 1

/* Define to 1 if you have the 'wmemset' function. */
#define HAVE_WMEMSET 1

/* enables krawall */
/* #undef KRAWALL */

/* enables krawall server */
#define KRAWALL_SERVER /**/

/* Define if you have libcurl and it supports http */

/* GNU/Linux */
#define LINUX 1

/* Mac OS X */
/* #undef MACOSX */

/* Define if compiling using the OS X toolkit. */
/* #undef MACOSX_XCODE */

/* maximal number of clients */
/* #undef MAXCLIENTS */

/* Define if you don't want joystick support. */
/* #undef NOJOYSTICK */

/* Name of package */
#define PACKAGE "armagetronad"

/* Define to the address where bug reports for this package should be sent. */
#define PACKAGE_BUGREPORT ""

/* Define to the full name of this package. */
#define PACKAGE_NAME "armagetronad"

/* Define to the full name and version of this package. */
#define PACKAGE_STRING "armagetronad 0.4.0_alpha_z624"

/* Define to the one symbol short name of this package. */
#define PACKAGE_TARNAME "armagetronad"

/* Define to the home page for this package. */
#define PACKAGE_URL ""

/* Define to the version of this package. */
#define PACKAGE_VERSION "0.4.0_alpha_z624"

/* Define to the compiled in prefix where most game directories will be
   children of */
#define PREFIX "/usr/local"

/* Define to the suffix of all installation folders */
#define PROGDIR_SUFFIX ""

/* Define the short progam name (with possible -dedicated suffix) */
#define PROGNAME "armagetronad"

/* Define the short progam name */
#define PROGNAMEBASE "armagetronad"

/* Define the fully captialized project tile (witout possible " Server"
   suffix) */
#define PROGTITLE "Armagetron Advanced"

/* Define to necessary symbol if this constant uses a non-standard name on
   your system. */

/* enables hacky support for deathmatch mode */
/* #undef RESPAWN_HACK */

/* TODO document */
/* #undef SCREENSHOT_DIR */

/* Solaris */
/* #undef SOLARIS */

/* Define to 1 if all of the C89 standard headers exist (not just the ones
   required in a freestanding environment). This macro is provided for
   backward compatibility; new code need not use it. */
#define STDC_HEADERS 1

/* Define the top source directory */
#define TOP_SOURCE_DIR ".."

/* enables particle system */
/* #undef USEPARTICLES */

/* TODO document */
/* game data and configuration live in the ROM (NitroFS, see
   ds-port/tools/stage_data.sh); user files on the SD card (DSi slot, or a DLDI card on a DS) */
#define DATA_DIR "nitro:/data"
#define CONFIG_DIR "nitro:/config"
#ifdef __cplusplus
extern "C"
#endif
const char * nds_UserDir( void ); /* sd:/data/armagetronad on the DSi, fat:/... on a DS */
#define USER_DATA_DIR nds_UserDir()
// downloaded maps: resource/automatic in there (the default is for desktop systems)
#define AUTORESOURCE_DIR ""
#define USER_CONFIG_DIR nds_UserDir()
#define LEGACY_USER_DATA_DIR USER_DATA_DIR

/* Version number of package */
#define VERSION "0.4.0_alpha_z624"

/* Windows 9x/NT/2k/XP */
/* #undef WIN32 */

/* Define to 1 if the X Window System is missing or not being used. */
/* #undef X_DISPLAY_MISSING */

/* Define to empty if 'const' does not conform to ANSI C. */
/* #undef const */
