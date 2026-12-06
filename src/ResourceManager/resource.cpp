#include <string.h>

#include "resource.h"

resource::resource(const char* newName, EResourceType newType)
{
    if (newName) {
        strncpy(Name, newName, sizeof(Name) - 1);
        Name[sizeof(Name) - 1] = 0;
        resType = newType;
        ReferenceCount = 0;
    } else {
        Name[0] = 0;
        resType = RType_null;
        ReferenceCount = -1;
    }
}

resource::~resource()
{
}
