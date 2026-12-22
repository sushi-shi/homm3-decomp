// Included ahead of zlib's gzio.c in the POSIX build. That file defines
// its own errno, which the single-threaded Windows runtime declares as a
// plain variable, apart from the game runtime's per-thread one
// (vendor/README.md). The host's errno is a macro for its per-thread
// value, so give gzio's variable a name of its own, as on Windows.
#include <errno.h>

#undef errno
#define errno zlib_errno
