#include "va.h"

#include <string.h>
#include <string>

#include "basemgr.h"

baseManager::baseManager()
    : nextManager(NULL),
      prevManager(NULL)
{
    priority = -1;
    id = -1;
    status = STATUS_INACTIVE;
    strcpy(cMgrName, "Unknown");
}
