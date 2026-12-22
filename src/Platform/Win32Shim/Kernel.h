// Temporary: what the shim's units share about kernel objects. Every
// HANDLE the shim returns points to a KernelObject.
#ifndef HOMM3_PLATFORM_WIN32SHIM_KERNEL_H
#define HOMM3_PLATFORM_WIN32SHIM_KERNEL_H

#include "../Files.h"
#include "../Host.h"

#include <cstddef>
#include <vector>

namespace shim {

struct KernelObject {
    virtual ~KernelObject();
};

// The host descriptor of a file handle, or -1.
int fileDescriptor(void* handle);

// The listing behind a FindFirstFile handle, or null.
std::vector<platform::files::Entry>* findEntries(void* handle, std::size_t** next);
void* newFind(std::vector<platform::files::Entry> entries);

struct CriticalSection {
    platform::host::TaskId owner = 0;
    int depth = 0;
};

}

#endif
