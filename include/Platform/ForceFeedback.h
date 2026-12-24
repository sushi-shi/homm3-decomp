#ifndef HOMM3_PLATFORM_FORCEFEEDBACK_H
#define HOMM3_PLATFORM_FORCEFEEDBACK_H

#include <vector>

#include "fixed_ints.h"
#include "PlatformTypes.h"
#include "Platform/Program.h"
#include "Platform/Window.h"

// A mouse that pushes back: Immersion's iFeel and its like, which were made
// for Windows alone. The game plays short effects by name, and an enclosure,
// four walls that resist the pointer, holds it at the edge of the map.
// Without such a mouse nothing opens and the game plays on.
namespace platform {

// False if there is no such mouse. If there is one, readProject gives the
// contents of the Immersion project file (.ifr) with the effects; it returns
// false if there is no file.
bool PLATFORM_CALL openForceFeedback(ProgramHandle program, WindowHandle window,
                                     bool (PLATFORM_CALL* readProject)(std::vector<char>*));

// False if there is no mouse or no effect of that name.
bool PLATFORM_CALL startForceEffect(const char* name, i32 count);

struct EnclosureState;
typedef EnclosureState* Enclosure;

struct EnclosureWalls {
    i32 stiffness;
    u32 width;
    u32 saturation;
    // Which side of a wall resists.
    bool inner;
    bool outer;
};

// The area is a part of the window and moves with it. Null if there is no
// mouse to enclose.
Enclosure PLATFORM_CALL createEnclosure(const RECT& area, const EnclosureWalls& walls);
void PLATFORM_CALL releaseEnclosure(Enclosure enclosure);
bool PLATFORM_CALL startEnclosure(Enclosure enclosure);
void PLATFORM_CALL stopEnclosure(Enclosure enclosure);

}

#endif
