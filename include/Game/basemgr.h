#ifndef HOMM3_BASEMGR_H
#define HOMM3_BASEMGR_H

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
