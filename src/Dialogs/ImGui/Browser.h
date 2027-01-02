// The page of a browser around the window. The computer of the player is outside
// of it: its files, its clipboard and the tab that can be closed at any time.
//
//     Painter ---> Browser ---> the browser     downloads, the question for a file
//        ^                      |
//        +---- SDL's events <---+            a file that was chosen
//
// The build takes WebBrowser.cpp for the browser and NoBrowser.cpp for all else.
#ifndef HOMM3_DIALOGS_IMGUI_BROWSER_H
#define HOMM3_DIALOGS_IMGUI_BROWSER_H

#include "Platform/Utf8.h"

#include "Dialogs/MainWindow.h"

namespace dialogs {

class Browser {
public:
    virtual ~Browser() = default;

    // The one around SDL's window, or nullptr if there is none.
    static std::unique_ptr<Browser> around();

    // The window that is shown now, or nullptr. The page asks it for changes
    // before the player closes the tab.
    virtual void show(MainWindow* window) = 0;
    // A copy of the file that the player chooses comes as SDL's event of a
    // dropped file.
    virtual void askForFile(const utf8::Text& extension) = 0;
    virtual void download(const utf8::Text& path) = 0;
    // Gives the text of SDL's clipboard, which is the page's own, to the
    // computer's.
    virtual void copyClipboard() = 0;
};

}

#endif
