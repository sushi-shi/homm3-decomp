// Included ahead of zlib's gzio.c everywhere but on Windows. On Windows that file
// has an errno of its own, a plain variable apart from the game runtime's
// per-thread one (vendor/README.md). The host's errno is a macro for its
// per-thread value, and gzio.c defines no variable where errno is a macro.
// So give it one here under another name.
#include <errno.h>

static int zlib_errno = 0;

#undef errno
#define errno zlib_errno
