// Owned copy of an archive item with no format-specific decoder.
#ifndef HOMM3_GENERICRESOURCE_H
#define HOMM3_GENERICRESOURCE_H

#include "resrce.h"

class TGenericResource : public resource {
public:
    TGenericResource(const char* name, int s, const void* d);
    virtual ~TGenericResource();

    int get_Size() const { return Size; }

    virtual int get_memory_usage() const;
    const void* get_Data() const { return Data; }

private:
    TGenericResource& operator=(const TGenericResource&);

    char* Data;
    int Size;
};

#endif
