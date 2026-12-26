// The installed game in the browser: the folder /game of web/library.js,
// whose files come from the player's own copy a piece at a time, from the
// folder the player chose or from the server. Emscripten's file system
// reads synchronously, so a read of an installed file waits here, before
// the read itself, until the pieces it covers have arrived; the file
// system then copies them from memory. Every read of the program goes
// through these two calls (the link wraps them): the C library's FILE
// and POSIX reads, zlib's and FFmpeg's.
//
//     game          fread / read / pread
//     C library     __wasi_fd_read / __wasi_fd_pread   <- wrapped here
//     library.js    homm3_data_missing: are the pieces there?
//                   homm3_data_fetch: wait for them (Asyncify)
//     file system   H3DATA's read: a copy out of the pieces
#include "fixed_ints.h"

#include <wasi/api.h>

#include <cstddef>

extern "C" {

// 1 when the descriptor is an installed file and part of length bytes at
// position (-1: the file's own position) has not arrived yet.
i32 homm3_data_missing(i32 descriptor, double position, double length);
// Waits until those bytes have arrived. Asynchronous: the program's call
// stack is set aside meanwhile, and the browser goes on.
void homm3_data_fetch(i32 descriptor, double position, double length);

__wasi_errno_t __real___wasi_fd_read(__wasi_fd_t descriptor, const __wasi_iovec_t* pieces,
                                     std::size_t count, __wasi_size_t* read);
__wasi_errno_t __real___wasi_fd_pread(__wasi_fd_t descriptor, const __wasi_iovec_t* pieces,
                                      std::size_t count, __wasi_filesize_t offset,
                                      __wasi_size_t* read);

}

namespace {

double totalLength(const __wasi_iovec_t* pieces, std::size_t count)
{
    double total = 0;
    for (std::size_t i = 0; i < count; ++i)
        total += static_cast<double>(pieces[i].buf_len);
    return total;
}

void arrive(i32 descriptor, double position, double length)
{
    if (length > 0 && homm3_data_missing(descriptor, position, length))
        homm3_data_fetch(descriptor, position, length);
}

}

extern "C" __wasi_errno_t __wrap___wasi_fd_read(__wasi_fd_t descriptor,
                                                const __wasi_iovec_t* pieces, std::size_t count,
                                                __wasi_size_t* read)
{
    arrive(static_cast<i32>(descriptor), -1, totalLength(pieces, count));
    return __real___wasi_fd_read(descriptor, pieces, count, read);
}

extern "C" __wasi_errno_t __wrap___wasi_fd_pread(__wasi_fd_t descriptor,
                                                 const __wasi_iovec_t* pieces, std::size_t count,
                                                 __wasi_filesize_t offset, __wasi_size_t* read)
{
    arrive(static_cast<i32>(descriptor), static_cast<double>(offset), totalLength(pieces, count));
    return __real___wasi_fd_pread(descriptor, pieces, count, offset, read);
}
