// The painter that shows the dialogs in a window of the system.
#ifndef HOMM3_DIALOGS_WINDOWPAINTER_H
#define HOMM3_DIALOGS_WINDOWPAINTER_H

#include "Dialogs/Desktop.h"

namespace dialogs {

class WindowPainter : public Painter {
public:
    // Writes the last picture into a PNG file: all of it, or the part that a
    // dialog's window takes. False if it cannot.
    virtual bool savePicture(const std::string& path, const Dialog* dialog = nullptr) = 0;
    // Where a control was in the last picture, counted from the window's
    // corner as SDL counts the pointer's place.
    // Of a view it is the whole picture's place, as it is scrolled.
    virtual Rect placeOf(const Control& control) const = 0;
    // The picture of the window in the system's bars.
    virtual void setIcon(const Image& icon) = 0;
};

// Opens the window, its size in pixels at 96 dots an inch. Throws
// std::runtime_error if the system gives none.
std::unique_ptr<WindowPainter> openWindow(const std::string& title, i32 width, i32 height);

}

#endif
