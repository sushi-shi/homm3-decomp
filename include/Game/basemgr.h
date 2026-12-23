#ifndef HOMM3_BASEMGR_H
#define HOMM3_BASEMGR_H

#include "fixed_ints.h"

// Concrete managers are destroyed through their own types. Keep the
// three virtual operations in baseManager and seal these classes on C++11+.
#if __cplusplus >= 201103L
#define HOMM3_FINAL final
#else
#define HOMM3_FINAL
#endif

struct message;

class baseManager {
public:
    // CallManager suspends the adventure manager while another manager
    // runs. The suspended window keeps its place in the list.
    enum { STATUS_INACTIVE = 0, STATUS_ACTIVE = 1, STATUS_SUSPENDED = 2 };

    baseManager* nextManager;
    baseManager* prevManager;
    i32 id;
    i32 priority;
    char cMgrName[32];
    i32 status;

    baseManager();
    virtual i32 Open(i32) = 0;
    virtual void Close() = 0;
    virtual i32 Main(message& msg) = 0;

    void SetStatus(i16 newStatus) { status = newStatus; }
};

#endif
