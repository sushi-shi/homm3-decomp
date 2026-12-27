// The free space of a volume, as POSIX tells it (../../Posix.cpp).
#ifndef HOMM3_WINDOWSSDL3_STATVFS_H
#define HOMM3_WINDOWSSDL3_STATVFS_H

struct statvfs {
    unsigned long long f_frsize;
    unsigned long long f_bavail;
    unsigned long long f_blocks;
};

int statvfs(const char* path, struct statvfs* status);

#endif
