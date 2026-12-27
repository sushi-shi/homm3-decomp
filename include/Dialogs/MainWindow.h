// The main window of an editor around what it edits: the menu bar, the
// toolbars and the status bar, and the commands they give.
//
//     +-------------------------------+
//     | File  Edit  View              |   Menu
//     | [ ][ ][ ] | [ ][ ]            |   Toolbar, one row each
//     | +---------------------------+ |
//     | | View                      | |
//     | +---------------------------+ |
//     | the command under the pointer |   StatusBar
//     +-------------------------------+
#ifndef HOMM3_DIALOGS_MAINWINDOW_H
#define HOMM3_DIALOGS_MAINWINDOW_H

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
    std::string text;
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
    std::string text;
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
    void setTexts(const std::vector<std::string>& texts);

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
        std::string text;
        i32 width = 0; // in pixels; 0 hides it
    };

    StatusBar() : m_panes(1) {}

    std::vector<Pane>& panes() { return m_panes; }
    // A pane at the right end; returns its place.
    i32 addPane(i32 width);
    void setText(i32 pane, const std::string& text) { m_panes.at(static_cast<size_t>(pane)).text = text; }

private:
    std::vector<Pane> m_panes;
};

class MainWindow : public CommandTarget {
public:
    MainWindow(const std::string& title, i32 menuId, i32 shortcutsId);
    ~MainWindow() override;
    MainWindow(const MainWindow&) = delete;
    MainWindow& operator=(const MainWindow&) = delete;

    // Shows it until it is closed.
    void run();
    void close() { m_open = false; }

    // Shown as it is at the moment.
    virtual std::string title() const { return m_title; }
    void setTitle(const std::string& title) { m_title = title; }
    Menu& menu() { return m_menu; }
    Toolbar& addToolbar(i32 id);
    const std::vector<std::unique_ptr<Toolbar>>& toolbars() const { return m_toolbars; }
    StatusBar& statusBar() { return m_statusBar; }
    // What the window shows between its bars. The view stays its owner's.
    void setView(View& view) { m_view = &view; }
    View* view() const { return m_view; }

    // Who carries out the commands, asked in this order, the main window
    // itself last.
    void addTarget(CommandTarget& target) { m_targets.push_back(&target); }
    void removeTarget(CommandTarget& target);
    // False if nobody does, or not now.
    bool command(i32 id);
    CommandState state(i32 id) const;

    // The line of the status bar and the tip for a command.
    virtual std::string prompt(i32) const { return {}; }
    virtual std::string tip(i32) const { return {}; }
    // Whether the window may close: a chance to save.
    virtual bool onClose() { return true; }
    // The player's: a file let go over the window, by its path (Dialogs/FileDialog.h).
    virtual void onFileDropped(const std::string&) {}

    // The player's: a shortcut of the program.
    void pressKey(KeyPress press);

private:
    std::vector<const CommandTarget*> targets() const;

    std::string m_title;
    Menu m_menu;
    const ShortcutsTemplate& m_shortcuts;
    std::vector<std::unique_ptr<Toolbar>> m_toolbars;
    StatusBar m_statusBar;
    View* m_view = nullptr;
    std::vector<CommandTarget*> m_targets;
    bool m_open = false;
};

}

#endif
