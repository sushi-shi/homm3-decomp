// The pictures of an editor's program that both editors show in the same way:
// the splash picture while it starts, and the icon in the about box.
#ifndef HOMM3_EDITOR_SPLASHWND_H
#define HOMM3_EDITOR_SPLASHWND_H

#include <vector>

#include "Dialogs/Dialog.h"

// Shows itself at once if there is a picture, and stays until it is closed.
class TSplashWnd : public dialogs::Dialog {
public:
    explicit TSplashWnd(const dialogs::Image& picture);
};

// The icon in 32 by 32 pixels, in its own size at the place of a picture. It
// may have no picture at all.
void showIcon(dialogs::Picture& picture, const std::vector<dialogs::Image>& icon);

#endif
