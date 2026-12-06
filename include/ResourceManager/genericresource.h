// genericresource.h - TGenericResource, a resource holding a copy of a DATA
// archive item.
#ifndef HOMM3_GENERICRESOURCE_H
#define HOMM3_GENERICRESOURCE_H

#include "resrce.h"

class TGenericResource : public resource {
public:
    TGenericResource(const char* name, int s, const void* d);
    virtual ~TGenericResource();

    int get_Size() const;

    // Complete's resource declares getSize pure (slot 2); a concrete
    // resource needs it on Windows.
    virtual unsigned int getSize() const;
    const void* get_Data() const;

private:
    TGenericResource& operator=(const TGenericResource&);

    void* Data;
    int Size;
};

#endif
