#include "platform.h"

#include "hdwindow.h"

#include "advmgr.h"
#include "button.h"
#include "remote.h"
#include "exec.h"
#include "hdoptions.h"
#include "kb.h"
#include "prefs.h"
#include "Platform/Window.h"

// Ctrl+Enter's choice (CLIP_CURSOR_TOGGLED), and the keys that are held as
// the rules below have seen them.
static bool g_confinementToggled = false;
static bool g_ctrlHeld = false;
static bool g_enterHeld = false;

// The pointer stays in the window in full screen while the game is in
// front, unless the map does not scroll at the screen edge. In a window
// it is free, unless Ctrl+Enter confined it. Holding Ctrl confines it
// (CLIP_CURSOR_WHILE_CTRL) or turns Ctrl+Enter's choice round
// (CLIP_CURSOR_TOGGLED).
void UpdatePointerConfinement()
{
    if (!gHDOptions.active)
        return;
    bool confine = false;
    if (gbForegroundApp) {
        if (gConfig.wc.bFullScreen)
            confine = gHDOptions.dragMap != DRAG_MAP_NO_EDGE_SCROLL;
        else
            confine = gHDOptions.clipCursor == CLIP_CURSOR_TOGGLED && g_confinementToggled;
        if (g_ctrlHeld) {
            if (gHDOptions.clipCursor == CLIP_CURSOR_WHILE_CTRL)
                confine = true;
            else if (gHDOptions.clipCursor == CLIP_CURSOR_TOGGLED)
                confine = !g_confinementToggled;
        }
    }
    platform::confinePointer(confine);
}

bool HandleWindowRules(const platform::InputEvent& event)
{
    if (!gHDOptions.active)
        return false;
    switch (event.kind) {
    case platform::inputKeyDown:
        if (event.key == platform::keyEscape && platform::isModifierDown(platform::modifierShift)
            && gConfig.wc.bFullScreen && !gHDOptions.fullscreenMinimize) {
            // Shift+Esc leaves a full-screen game for the desktop.
            button::PlayClickSound();
            platform::minimizeWindow();
            return true;
        }
        if (event.key == platform::keyEnter && platform::isModifierDown(platform::modifierControl)
            && gHDOptions.clipCursor == CLIP_CURSOR_TOGGLED) {
            if (!g_enterHeld) {
                g_enterHeld = true;
                g_confinementToggled = !g_confinementToggled;
                UpdatePointerConfinement();
            }
            return true;
        }
        // The next or previous filter of the picture, named in the chat lines
        // of the adventure screen.
        if ((event.key == platform::keyKeypadPlus || event.key == platform::keyKeypadMinus)
            && platform::isModifierDown(platform::modifierControl)
            && gHDOptions.ChoosesScaling()) {
            const char* name = gHDOptions.StepScaling(
                event.key == platform::keyKeypadPlus ? 1 : -1);
            if (gpAdvManager)
                chatMan.AddChat("\x17%s}", name);
            return true;
        }
        if (event.key == platform::keyControl && !g_ctrlHeld) {
            g_ctrlHeld = true;
            UpdatePointerConfinement();
        }
        break;
    case platform::inputKeyUp:
        if (event.key == platform::keyEnter && g_enterHeld) {
            g_enterHeld = false;
            return true;
        }
        if (event.key == platform::keyControl) {
            g_ctrlHeld = false;
            UpdatePointerConfinement();
        }
        break;
    // A full-screen window that loses the focus minimises with
    // Graphics.Fullscreen.Minimize.
    case platform::inputFocusLost:
        g_ctrlHeld = false;
        if (gConfig.wc.bFullScreen && gHDOptions.fullscreenMinimize)
            platform::minimizeWindow();
        break;
    default:
        break;
    }
    return false;
}
