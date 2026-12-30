#include "platform.h"

#include "presenter.h"

#include "hdoptions.h"
#include "hdwindow.h"
#include "kbwin.h"
#include "prefs.h"
#include "truecolor.h"

TPresenter* gpPresenter = NULL;

TPresenter::~TPresenter()
{
}

RECT TPresenter::PictureRect() const
{
    RECT rect;
    GetClientRect(hwndApp, &rect);
    return rect;
}

void CreatePresenter()
{
    // Modes 4 to 6 draw 32-bit pixels; the format is chosen before the
    // first screen bitmap is made.
    const i32 mode = gHDOptions.presentationMode;
    SetTrueColorScreen(mode == GRAPHICS_MODE_DIRECTDRAW_32
                       || mode == GRAPHICS_MODE_GDI_32_RESIZABLE
                       || mode == GRAPHICS_MODE_OPENGL_32);

    switch (gHDOptions.presentationMode) {
    case GRAPHICS_MODE_GDI:
    case GRAPHICS_MODE_GDI_RESIZABLE:
    case GRAPHICS_MODE_GDI_32_RESIZABLE:
        gpPresenter = NewGdiPresenter(
            static_cast<EGraphicsMode>(gHDOptions.presentationMode));
        break;
    case GRAPHICS_MODE_OPENGL:
    case GRAPHICS_MODE_OPENGL_32:
        gpPresenter = NewOpenGlPresenter();
        break;
    default:
        gpPresenter = NewDirectDrawPresenter();
        break;
    }
}

void OpenPresenter()
{
    if (gpPresenter->Open())
        return;
    delete gpPresenter;
    gpPresenter = NewGdiPresenter(TrueColorScreen() ? GRAPHICS_MODE_GDI_32_RESIZABLE
                                                    : GRAPHICS_MODE_GDI_RESIZABLE);
    // Its full-screen window has not quite the same size.
    if (gConfig.wc.bFullScreen)
        SwitchGameWindow(true);
    gpPresenter->Open();
}
