// What is on the screen: the main window, the dialogs over it and the open
// context menu, and the Painter that shows them.
//
//     handlers: Dialog, Page, MainWindow and what derives from them
//         ^ | run()
//         | v
//     Desktop::frame() ---> Painter::paint() --> a picture
//         ^                      |
//         +------ Actions <------+   what the player did meanwhile
//
// The actions run between two frames. So a handler can open another dialog
// and wait for its answer: run() just goes on with frames until it has one.
#ifndef HOMM3_DIALOGS_DESKTOP_H
#define HOMM3_DIALOGS_DESKTOP_H

#include "Platform/Utf8.h"

#include "Dialogs/Canvas.h"
#include "Dialogs/Dialog.h"
#include "Dialogs/FileDialog.h"

namespace dialogs {

class MainWindow;
class Menu;
class Desktop;

// Something the player did in a dialog, or in the main window for nullptr.
struct Action {
    Dialog* window;
    std::function<void()> run;
};

class Painter {
public:
    virtual ~Painter() = default;

    // Shows the desktop as it is now and returns what the player did, in
    // order. With wait it takes its time when nothing happens. While a
    // context menu is open the player can only choose from it.
    virtual std::vector<Action> paint(Desktop& desktop, bool wait) = 0;
    // The width in pixels of a piece of text on one line.
    virtual i32 textWidth(const utf8::Text& text) = 0;
    // Shows the system's dialog for a file (Dialogs/FileDialog.h). The answer
    // is among the actions of a later picture. False if there is no such
    // dialog.
    virtual bool showFileDialog(const FileQuestion&, std::function<void(const FileAnswer&)>) { return false; }
    // Whether the window is in a page of a browser. The program's files are the
    // browser's there, and those of the player's computer are outside.
    virtual bool isInPage() const { return false; }
    // In a page: lets the player choose a file of the computer. A copy of it
    // arrives like a file let go over the window.
    virtual void askComputer(const utf8::Text&) {}
    // In a page: gives a file to the computer, as a download.
    virtual void sendToComputer(const utf8::Text&) {}
    // The text on the system's clipboard, or on one of the painter's own.
    virtual void setClipboard(const utf8::Text& text) { m_clipboard = text; }
    virtual const utf8::Text& clipboard() { return m_clipboard; }

protected:
    utf8::Text m_clipboard;
};

class Desktop {
public:
    enum { kLongestPause = 100 };

    // One program's dialogs. Until it goes, current() is this one.
    Desktop(Painter& painter, const Resources& resources);
    ~Desktop();
    Desktop(const Desktop&) = delete;
    Desktop& operator=(const Desktop&) = delete;
    static Desktop& current();

    Painter& painter() { return m_painter; }
    const Resources& resources() const { return m_resources; }
    // The words on the buttons of sheets and message boxes.
    struct Words {
        utf8::Text ok = "OK";
        utf8::Text cancel = "Cancel";
        utf8::Text yes = "&Yes";
        utf8::Text no = "&No";
        // Of the dialog for files, with "%s" for the name.
        utf8::Text replace = "%s already exists.\nDo you want to replace it?";
        utf8::Text notThere = "%s cannot be found.";
        // In a page, to open a file and to save one.
        utf8::Text fromComputer = "&From this computer...";
        utf8::Text toComputer = "&Save and download";
    };
    const Words& words() const { return m_words; }
    void setWords(const Words& words) { m_words = words; }

    // One picture, and then what the player did.
    void frame();
    // Only a picture, for a long piece of work that shows how far it is.
    void refresh() { m_painter.paint(*this, false); }

    MainWindow* mainWindow() const { return m_mainWindow; }
    // From the lowest to the one in front.
    const std::vector<Dialog*>& dialogs() const { return m_dialogs; }
    // Whether the player can use a dialog, or the main window for nullptr:
    // nothing over it waits for an answer.
    bool isUsable(const Dialog* window) const;
    // Whether the dialog waits for an answer in run().
    bool isWaiting(const Dialog& dialog) const;
    // The dialog, or nullptr for the main window, that gets the keys.
    Dialog* front() const;
    // The context menu that is open, or nullptr.
    Menu* contextMenu() const { return m_contextMenu; }
    // The canvas that has the pointer to itself, or nullptr.
    Canvas* captured() const { return m_captured; }
    // How many milliseconds a picture stands at most when nothing happens
    // (MainWindow::onIdle).
    i32 pause() const { return m_pause; }

    // The player's.
    void pressKey(KeyPress press);
    // The end of the program is wanted, by the window's close box.
    void quit();
    // A command of the open context menu, or 0 to close it.
    void chooseFromContextMenu(i32 command);
    // A file let go over the window, for the dialog that waits or else for the
    // main window.
    void dropFile(const utf8::Text& path);

    // The file that the player wants on the computer too, once it is written
    // (askForFile and fileWritten).
    const utf8::Text& fileToSend() const { return m_fileToSend; }
    void setFileToSend(const utf8::Text& path) { m_fileToSend = path; }
    // The file in whose place one from the computer came (ownFile and wasReplaced).
    const utf8::Text& replacedFile() const { return m_replacedFile; }
    void setReplacedFile(const utf8::Text& path) { m_replacedFile = path; }

private:
    friend class Canvas;
    friend class Dialog;
    friend class MainWindow;
    friend i32 runContextMenu(Menu& menu);

    void add(Dialog& dialog, bool waits);
    // Takes it off the screen, if it is on it.
    static void drop(const Dialog& dialog);
    static void drop(const Canvas& canvas);
    // Tells the one that had the pointer.
    void setCaptured(Canvas* canvas);

    Painter& m_painter;
    const Resources& m_resources;
    Desktop* m_previous;
    Words m_words;
    MainWindow* m_mainWindow = nullptr;
    std::vector<Dialog*> m_dialogs;
    std::vector<const Dialog*> m_waiting;
    Menu* m_contextMenu = nullptr;
    i32 m_chosen = 0;
    Canvas* m_captured = nullptr;
    i32 m_pause = kLongestPause;
    utf8::Text m_fileToSend;
    utf8::Text m_replacedFile;
};

}

#endif
