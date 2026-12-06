// basemgr.h - baseManager, the root of NWC's manager framework
// (basewin lineage; the homm2 sibling's baseManager is the template).
#ifndef HOMM3_BASEMGR_H
#define HOMM3_BASEMGR_H

class message;

class baseManager {
public:
    // STATUS_SUSPENDED is executive::CallManager's own suspend mode: the
    // arm that keeps the adventure manager on the stack writes 2 and
    // sleeps its widgets, and both restore arms write 1 back.
    // advManager::Main reads it on entry and answers a suspended manager
    // with the CONTINUE verdict - the only COMPARE against the value
    // anywhere in the tree.
    enum { STATUS_ACTIVE = 1, STATUS_SUSPENDED = 2 };

    baseManager* nextManager;
    baseManager* prevManager;
    int id;
    int priority;
    char cMgrName[32];
    int status;

    baseManager();
    virtual int Open(int) = 0;
    virtual void Close() = 0;
    virtual int Main(message& msg) = 0;

    void SetStatus(short newStatus) { status = newStatus; }
};

#endif
