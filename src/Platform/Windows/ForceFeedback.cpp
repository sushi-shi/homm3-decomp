#include <IFC.h>

#include "Platform/ForceFeedback.h"

#include <list>
#include <memory>

#include "ForceMouse.h"
#include "Handles.h"
#include "Platform/Rect.h"

namespace platform {

// Immersion's library takes screen coordinates, and the game gives a part
// of its window:
//
//   desktop (0,0)
//       +---- window's origin (ox,oy)
//       |      +---- enclosure (x+ox,y+oy)
//       |      |                    |
//       |      +--------------------+
struct EnclosureState {
    CImmEnclosure effect;
    RECT onScreen;
};

namespace {

WindowHandle s_window;
ScreenPoint s_origin;
CImmMouse* s_mouse;
CImmProject* s_project;
// The project makes and destroys it.
CImmCompoundEffect* s_effect;
std::list<Enclosure> s_enclosures;

// Closes the project and the mouse when the program ends.
struct Closing {
    ~Closing()
    {
        s_project->Close();
        delete s_project;
        delete s_mouse;
    }
};

}

bool PLATFORM_CALL openForceFeedback(ProgramHandle program, WindowHandle window,
                                     bool (PLATFORM_CALL* readProject)(std::vector<char>*))
{
    s_window = window;
    s_origin = windowOrigin(window);
    IFC_SET_ERROR_HANDLING(IFC_OUTPUT_ERR_TO_DEBUG);

    std::auto_ptr<CImmMouse> mouse(new CImmMouse);
    if (!mouse->Initialize(native(program), native(window), IMM_COOPLEVEL_FOREGROUND))
        return false;
    std::vector<char> effects;
    if (!readProject(&effects))
        return false;
    std::auto_ptr<CImmProject> project(new CImmProject);
    if (!project->LoadProjectFromMemory(&effects[0], mouse.get()))
        return false;
    s_mouse = mouse.release();
    s_project = project.release();
    static Closing closing;
    return true;
}

bool PLATFORM_CALL startForceEffect(const char* name, i32 count)
{
    if (!s_project)
        return false;
    if (s_effect)
        s_project->DestroyEffect(s_effect);
    s_effect = s_project->CreateEffect(name, NULL, 0);
    return s_effect && s_effect->Start(count, 0) != 0;
}

// The horizontal and vertical walls have the same stiffness, width and
// saturation.
Enclosure PLATFORM_CALL createEnclosure(const RECT& area, const EnclosureWalls& walls)
{
    if (!s_mouse)
        return NULL;
    std::auto_ptr<EnclosureState> enclosure(new EnclosureState);
    enclosure->onScreen = area;
    offsetRect(&enclosure->onScreen, s_origin.x, s_origin.y);
    if (!enclosure->effect.Initialize(s_mouse, &enclosure->onScreen,
                                      walls.stiffness, walls.stiffness,
                                      walls.width, walls.width,
                                      walls.saturation, walls.saturation,
                                      (walls.inner ? FEELIT_FSTIFF_INNERANYWALL : 0)
                                      | (walls.outer ? FEELIT_FSTIFF_OUTERANYWALL : 0),
                                      FEELIT_FCLIP_NONE, NULL, 0, 0))
        return NULL;
    s_enclosures.push_back(enclosure.get());
    return enclosure.release();
}

void PLATFORM_CALL releaseEnclosure(Enclosure enclosure)
{
    s_enclosures.remove(enclosure);
    delete enclosure;
}

bool PLATFORM_CALL startEnclosure(Enclosure enclosure)
{
    return enclosure->effect.Start(0) != 0;
}

void PLATFORM_CALL stopEnclosure(Enclosure enclosure)
{
    enclosure->effect.Stop();
}

void moveEnclosures()
{
    const ScreenPoint origin = windowOrigin(s_window);
    const i32 dx = origin.x - s_origin.x;
    const i32 dy = origin.y - s_origin.y;
    if (dx == 0 && dy == 0)
        return;
    s_origin = origin;
    for (std::list<Enclosure>::iterator it = s_enclosures.begin(); it != s_enclosures.end(); ++it) {
        offsetRect(&(*it)->onScreen, dx, dy);
        (*it)->effect.SetRect(&(*it)->onScreen);
    }
}

}
