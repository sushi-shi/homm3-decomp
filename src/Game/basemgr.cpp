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
    status = 0;
    strcpy(cMgrName, "Unknown");
}
