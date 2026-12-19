#include "va.h"

#include <string.h>

#include "resource.h"

// A null name disables reference counting. Even an empty string counts
// as a supplied name and starts with zero references.
VA(0x00558720, 0x4E)
DC_ADDRESS(0x120934, 0x68)
MAC_ADDRESS(0x151400, 0x7c)
OD_ADDRESS(0x63def0, 0x73)
DC_LOC(25, 20)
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

VA_COMPGEN(0x00558770, 0x23, SCALAR_DELETING_DTOR, resource)

VA(0x005587a0, 0x7)
DC_ADDRESS(0x12099c, 0x24)
MAC_ADDRESS(0x15147c, 0x48)
OD_ADDRESS(0x63dfd0, 0x1c)
DC_LOC(47, 2)
resource::~resource()
{
}
