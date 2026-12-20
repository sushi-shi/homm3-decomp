#ifndef HOMM3_BASEMGR_H
#define HOMM3_BASEMGR_H

#include "va.h"

struct message;

class baseManager {
public:
    // CallManager suspends the adventure manager while another manager
    // runs. The suspended window keeps its place in the list.
    enum { STATUS_INACTIVE = 0, STATUS_ACTIVE = 1, STATUS_SUSPENDED = 2 };

    baseManager* nextManager;
    baseManager* prevManager;
    int id;
    int priority;
    char cMgrName[32];
    int status;

    baseManager();
    virtual int Open(int) = 0;         // slot 0
    virtual void Close() = 0;          // slot 1
    virtual int Main(message& msg) = 0;  // slot 2

    DC_ADDRESS(0x15efd0, 0x4)
    DC_LOC(41, 1)  // DC stub
    void SetStatus(short newStatus) { status = newStatus; }
};
SIZE(baseManager, 56);

#endif  /* HOMM3_BASEMGR_H */
