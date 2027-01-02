// The main window of an editor around what it edits: the menu bar, the
// toolbars and the status bar, and the commands they give.
//
//     +-------------------------------+
//     | File  Edit  View              |   Menu
//     | [ ][ ][ ] | [ ][ ]            |   Toolbar, one row each
//     | +---------------------------+ |
//     | | contents(), a panel       | |
//     | +---------------------------+ |
//     | the command under the pointer |   StatusBar
//     +-------------------------------+
#ifndef HOMM3_DIALOGS_MAINWINDOW_H
#define HOMM3_DIALOGS_MAINWINDOW_H

#include "Platform/Utf8.h"

#include "Dialogs/Desktop.h"

namespace dialogs {

// How a command looks in the menu and on a toolbar. A handler of
// CommandTarget::onState sets it for the moment.
struct CommandState {
    bool enabled = false;
    bool checked = false;
    // The mark is a dot, one of several that exclude each other.
    bool isChoice = false;
    // Instead of the menu item's text, if not empty.
    utf8::Text text;
    // Leaves the item out of the menu for now.
    bool hidden = false;
};

// Something that carries out commands: the view, the document, the program.
class CommandTarget {
public:
    virtual ~CommandTarget() = default;

    template <class Self>
    void onCommand(i32 command, void (Self::*handler)())
    {
        m_commands[command] = [self = static_cast<Self*>(this), handler] { (self->*handler)(); };
    }
    // One handler for the commands from first to last, which it is told.
    template <class Self>
    void onCommands(i32 first, i32 last, void (Self::*handler)(i32 command))
    {
        for (i32 command = first; command <= last; ++command)
            m_commands[command] = [self = static_cast<Self*>(this), handler, command] { (self->*handler)(command); };
    }
    template <class Self>
    void onState(i32 command, void (Self::*handler)(CommandState& state))
    {
        m_states[command] = [self = static_cast<Self*>(this), handler](CommandState& state) {
            (self->*handler)(state);
        };
    }
    void onCommand(i32 command, std::function<void()> handler) { m_commands[command] = std::move(handler); }
    // One of several that exclude each other, for tables of such commands.
    void onChoice(i32 command, std::function<void()> choose, std::function<bool()> isChosen)
    {
        m_commands[command] = std::move(choose);
        m_states[command] = [isChosen = std::move(isChosen)](CommandState& state) {
            state.isChoice = true;
            state.checked = isChosen();
        };
    }
    template <class Self>
    void onStates(i32 first, i32 last, void (Self::*handler)(i32 command, CommandState& state))
    {
        for (i32 command = first; command <= last; ++command)
            m_states[command] = [self = static_cast<Self*>(this), handler, command](CommandState& state) {
                (self->*handler)(command, state);
            };
    }

private:
    friend class MainWindow;

    std::map<i32, std::function<void()>> m_commands;
    std::map<i32, std::function<void(CommandState&)>> m_states;
};

struct MenuItem {
    MenuItemKind kind = MenuItemKind::Command;
    i32 command = 0;
    // As in the text files: "&Save\tCtrl+S".
    utf8::Text text;
    std::unique_ptr<Menu> submenu;
};

class Menu {
public:
    explicit Menu(const MenuTemplate& shape);
    explicit Menu(Rows<MenuItemTemplate> rows);

    std::vector<MenuItem>& items() { return m_items; }
    // The menu of the submenu item at a place, as the text files count them.
    Menu& submenu(i32 index);
    // Gives the items their texts from the first on, past the separators.
    void setTexts(const std::vector<utf8::Text>& texts);

private:
    std::vector<MenuItem> m_items;
};

// Opens a menu at the pointer and waits. The main window carries out the
// command, whose number it returns, 0 for none.
i32 runContextMenu(Menu& menu);

// A row of buttons for commands, in a main window or on a panel. Their
// pictures are side by side in one image, without room for the gaps; a
// button without a picture shows the command's tip.
class Toolbar : public Control {
public:
    explicit Toolbar(const ToolbarTemplate& shape);

    const std::vector<i32>& commands() const { return m_commands; }
    i32 pictureWidth() const { return m_pictureWidth; }
    i32 pictureHeight() const { return m_pictureHeight; }
    const Image& pictures() const { return m_pictures; }
    void setPictures(Image pictures);
    u32 version() const { return m_version; }
    // The words of a button without a picture.
    utf8::Text label(i32 command) const;

    // Where the buttons are when the toolbar can be so wide, from its corner:
    //
    //     +----+----+   +----+
    //     | [] | [] | | | [] |   a gap has a place too
    //     +----+----+   +----+
    //     | [] |                 the next row; a gap between two rows has no
    //     +----+                 width
    //
    // One for each command.
    std::vector<Rect> places(i32 width) const;
    i32 heightFor(i32 width) const;

    // The player's.
    void click(i32 command);

private:
    std::vector<i32> m_commands;
    i32 m_pictureWidth;
    i32 m_pictureHeight;
    Image m_pictures;
    u32 m_version = 0;
};

// The line at the bottom: the first pane takes the room that the others
// leave.
class StatusBar {
public:
    struct Pane {
        utf8::Text text;
        i32 width = 0; // in pixels; 0 hides it
    };

    StatusBar() : m_panes(1) {}

    std::vector<Pane>& panes() { return m_panes; }
    // A pane at the right end; returns its place.
    i32 addPane(i32 width);
    void setText(i32 pane, const utf8::Text& text) { m_panes.at(static_cast<size_t>(pane)).text = text; }
    void show(bool visible = true) { m_visible = visible; }
    bool isVisible() const { return m_visible; }

private:
    std::vector<Pane> m_panes;
    bool m_visible = true;
};

class MainWindow : public CommandTarget {
public:
    MainWindow(const utf8::Text& title, i32 menuId, i32 shortcutsId);
    ~MainWindow() override;
    MainWindow(const MainWindow&) = delete;
    MainWindow& operator=(const MainWindow&) = delete;

    // Shows it until it is closed.
    void run();
    void close() { m_open = false; }

    // Shown as it is at the moment.
    virtual utf8::Text title() const { return m_title; }
    void setTitle(const utf8::Text& title) { m_title = title; }
    Menu& menu() { return m_menu; }
    Toolbar& addToolbar(i32 id);
    const std::vector<std::unique_ptr<Toolbar>>& toolbars() const { return m_toolbars; }
    StatusBar& statusBar() { return m_statusBar; }
    // What fills the middle between the bars, if anything. The panel stays its
    // owner's.
    void setContents(Dialog& panel) { m_contents = &panel; }
    Dialog* contents() const { return m_contents; }
    // The middle has another place or size, in pixels: the painter's, or a
    // test's.
    void placeContents(const Rect& middle);

    // Who carries out the commands, asked in this order, the main window
    // itself last.
    void addTarget(CommandTarget& target) { m_targets.push_back(&target); }
    void removeTarget(CommandTarget& target);
    // False if nobody does, or not now.
    bool command(i32 id);
    CommandState state(i32 id) const;

    // The line of the status bar and the tip for a command.
    virtual utf8::Text prompt(i32) const { return {}; }
    virtual utf8::Text tip(i32) const { return {}; }
    // Whether the window may close: a chance to save.
    virtual bool onClose() { return true; }
    // Whether there is something that onClose would offer to save. A page asks
    // before the player closes it.
    virtual bool hasChanges() const { return false; }
    // The program's own work after each picture, also while a dialog waits.
    // Returns after how many milliseconds it wants to go on even if nothing
    // happens, Desktop::kLongestPause at most.
    virtual i32 onIdle() { return Desktop::kLongestPause; }
    // The player's: a file let go over the window, by its path (Dialogs/FileDialog.h).
    virtual void onFileDropped(const utf8::Text&) {}

    // The player's: a shortcut of the program.
    void pressKey(KeyPress press);

private:
    std::vector<const CommandTarget*> targets() const;

    utf8::Text m_title;
    Menu m_menu;
    const ShortcutsTemplate& m_shortcuts;
    std::vector<std::unique_ptr<Toolbar>> m_toolbars;
    StatusBar m_statusBar;
    std::vector<CommandTarget*> m_targets;
    Dialog* m_contents = nullptr;
    bool m_open = false;
};

}

#endif
