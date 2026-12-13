// 1 function in link order.
#include "va.h"

#include <string.h>
#include <string>

#include "basemgr.h"

VA(0x0044d530, 0x45)
DC_ADDRESS(0x050a28, 0x54)
MAC_ADDRESS(0x05bc04, 0x5c)
OD_ADDRESS(0x48f260, 0x65)
DC_LOC(24, 6)
baseManager::baseManager()
    : nextManager(NULL),
      prevManager(NULL)
{
    priority = -1;
    id = -1;
    status = 0;
    strcpy(cMgrName, "Unknown");
}
