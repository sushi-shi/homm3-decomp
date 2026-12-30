#include "platform.h"
#include "abstractfile.h"
#include "era.h"
#include "bridge.h"
#include "era_rule_host.h"

namespace Era {
namespace Rules {

bool writeMark(TAbstractFile* out)
{
    unsigned mark[2];
    active()->mark(active()->session, mark);
    return out->write(mark, sizeof(mark)) == sizeof(mark);
}

bool readMark(TAbstractFile* in)
{
    unsigned mark[2], saved[2];
    if (!active() || in->read(saved, sizeof(saved)) != sizeof(saved))
        return false;
    active()->mark(active()->session, mark);
    if (mark[0] == saved[0] && mark[1] == saved[1])
        return true;
    report("The saved rules require a different pack or selection.");
    return false;
}
}
}
