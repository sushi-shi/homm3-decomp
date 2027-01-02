// The painter that shows the dialogs in a window of the system.
#ifndef HOMM3_DIALOGS_WINDOWPAINTER_H
#define HOMM3_DIALOGS_WINDOWPAINTER_H

#include "Platform/Utf8.h"

#include "Dialogs/Canvas.h"
#include "Dialogs/Desktop.h"

#include <optional>

namespace dialogs {

// In pixels at 96 dots an inch. A maximized window has the size and the place
// that it goes back to.
struct WindowSize {
    i32 width;
    i32 height;
    bool maximized = false;
    // The corner inside its frame, as the system counts. Without one the window
    // opens in the middle of the screen.
    std::optional<Point> place = std::nullopt;
};

class WindowPainter : public Painter {
public:
    // How the player has the window now.
    virtual WindowSize size() const = 0;
    // The window's icon in several sizes, the system's own if there is none.
    virtual void setIcon(const std::vector<Image>& sizes) = 0;
    // Writes the last picture into a PNG file: all of it, or the part that a
    // dialog's window takes. False if it cannot.
    virtual bool savePicture(const utf8::Text& path, const Dialog* dialog = nullptr) = 0;
    // Where a control was in the last picture, counted from the window's
    // corner as SDL counts the pointer's place.
    virtual Rect placeOf(const Control& control) const = 0;
};

// Opens the window, all of it on one screen. The player cannot make it so
// small that a dialog of the size of room is cut (roomForDialogs in Layout.h),
// unless the screen is that small. Throws std::runtime_error if the system
// gives none.
std::unique_ptr<WindowPainter> openWindow(const utf8::Text& title, const WindowSize& size, const Rect& room = {});

}

#endif
