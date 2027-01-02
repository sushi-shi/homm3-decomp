#include <string.h>

#include "resource.h"

// A null name disables reference counting. Even an empty string counts
// as a supplied name and starts with zero references.
resource::resource(utf8::View newName, EResourceType newType)
{
    if (newName) {
        Name = newName;
        resType = newType;
        ReferenceCount = 0;
    } else {
        Name.clear();
        resType = RType_null;
        ReferenceCount = -1;
    }
}

resource::~resource()
{
}
