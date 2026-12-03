// forcefeedback.h - the Immersion iFeel surface ForceFeedback.obj links
// against, and the two force-feedback objects that compiland defines.

// COMPILAND NAME IS RETAIL RTTI, NOT A GUESS. The two throw records in
// this block publish their type descriptors: 0x6778c0 reads
// `.?AVt_initialize_failure@t_initializer@?%C:\Dev\Heroes 3 Exp 2\Game\
// ForceFeedback.cpp210603558@@` and 0x65f2b0 reads
// `.?AVt_create_failure@t_enclosure@force_feedback@@`. So the source file
// is ForceFeedback.cpp, `t_initializer` lives in an unnamed namespace
// (that is what the `?%<path><number>` scope spells) and the enclosure
// wrapper is `force_feedback::t_enclosure`. Everything else here is
// role-derived and provisional - the Dreamcast build carries no Immersion
// layer, so no CodeView row attests any of it.

// The Immersion classes themselves are NOT ours: IFC20.dll exports them
// and the import table publishes their decorated names verbatim (IAT
// 0x63a03c..0x63a0a0). The active vendor IFC.h carries the 2.0.3 declarations
// and layouts proved by those manglings and by retail's two client-side
// vtables at 0x63e618 (CImmMouse) and 0x63e640 (CImmEnclosure).
#ifndef HOMM3_FORCEFEEDBACK_H
#define HOMM3_FORCEFEEDBACK_H

#include "va.h"

#include <IFC.h>
#include <map>
#include <memory>
#include <stdexcept>
#include <string>
#include "platform.h"

// IFC20.dll 2.0.3 and the client vtables prove these active vendor layouts.
SIZE(CImmDevice, 0x24);
SIZE(CImmMouse, 0x2c);
SIZE(CImmEffect, 0xa4);
SIZE(CImmEnclosure, 0xe0);
SIZE(CImmProject, 0x10);

// --- ForceFeedback.obj's own objects ---

// The window origin the enclosure rectangles are kept relative to, and
// the enclosure->rectangle map ImmMouseWindowMoved walks. Retail loads
// the map's `_Head` at 0x696d64; VC6's Dinkumware map places that field
// at object +4, which fixes the object base at 0x696d60.
DATA(0x00696d60)
extern std::map<CImmEnclosure*, RECT> g_immEffectEntries;
// Retail 0x4b6260 passes 0x696d70 to ClientToScreen, which owns both
// LONG coordinates. 0x4b6950 and 0x4b6a50 consume its x/y at +0/+4.
DATA(0x00696d70) extern POINT g_immWindowOrigin;
DATA(0x00696d7c) extern HWND g_immWindow;

// The three singletons the initializer publishes: the mouse (handed out
// as the device everywhere), the loaded project, and the effect currently
// playing. playImmEffect destroys the previous effect before creating the
// next, so the last is a single slot rather than a set.
DATA(0x00696d80) extern CImmDevice* g_immDevice;
DATA(0x00696d84) extern CImmProject* g_immProject;
DATA(0x00696d88) extern CImmCompoundEffect* g_immEffect;

// The class is declared here, not in ForceFeedback.cpp alone: the adventure
// map window's Open (0x401400) catches `const t_enclosure::t_create_failure&`
// (its handler record at 0x647df0 has adjectives 9 and the type descriptor
// 0x65f2b0, which lies in that object's own .data), so the nested exception
// class was visible to it.
namespace force_feedback {

// One tracked enclosure. Eight bytes - a `std::auto_ptr<CImmEnclosure>`,
// whose `{ bool _Owns; _Ty* _Ptr; }` layout is exactly what the
// constructor at 0x4b6a50 writes (`test eax,eax / setne cl / mov [esi],cl
// / mov [esi+4],eax` is auto_ptr's `_Owns(_P != 0), _Ptr(_P)` verbatim)
// and what the out-of-line auto_ptr destructor at 0x4b7020 reads back.
class t_enclosure {
public:
    // `.?AVt_create_failure@t_enclosure@force_feedback@@` (0x65f2b0), a
    // 28-byte runtime_error with no members of its own: its CatchableType
    // array 0x64ce08 lists exactly {itself, runtime_error, exception} at
    // sizes 28/28/12, and the throw at 0x4b6b8c hands the base a
    // DEFAULT-constructed string.
    class t_create_failure : public std::runtime_error {
    public:
        t_create_failure() : std::runtime_error(std::string()) {}
    };

    t_enclosure(const RECT* rect, long wallStiffness, unsigned long wallWidth,
                unsigned long wallSaturation, unsigned char innerWalls,
                unsigned char outerWalls);
    ~t_enclosure();

    std::auto_ptr<CImmEnclosure> m_enclosure;
};

}  // namespace force_feedback

unsigned char playImmEffect(const char* effectName, int count);  // 0x4b69f0

#endif  /* HOMM3_FORCEFEEDBACK_H */
