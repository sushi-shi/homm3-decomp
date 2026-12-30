#include "platform.h"

#include "presenter.h"

#include "hdoptions.h"
#include "kbwin.h"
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
    // The OpenGL modes are shown in the GDI window of the same depth for
    // now.
    case GRAPHICS_MODE_OPENGL:
        gpPresenter = NewGdiPresenter(GRAPHICS_MODE_GDI_RESIZABLE);
        break;
    case GRAPHICS_MODE_OPENGL_32:
        gpPresenter = NewGdiPresenter(GRAPHICS_MODE_GDI_32_RESIZABLE);
        break;
    default:
        gpPresenter = NewDirectDrawPresenter();
        break;
    }
}
