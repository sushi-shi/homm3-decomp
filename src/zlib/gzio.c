/* The /ML zlib uses one global errno even when its client links LIBCMT.
 * gzio is the only member that refers to it. Keep the definition with
 * those calls, leaving the upstream source unmodified. */
#include "../../vendor/zlib-1.1.3/gzio.c"

int errno = 0;
