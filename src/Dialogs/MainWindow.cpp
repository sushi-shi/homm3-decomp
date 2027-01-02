#include "Dialogs/MainWindow.h"

#include <algorithm>

namespace dialogs {
namespace {

// The items of one level from first on, those of a submenu into its menu.
Rows<MenuItemTemplate> below(const MenuItemTemplate* item, const MenuItemTemplate* end)
{
    const MenuItemTemplate* last = item + 1;
    while (last != end && last->level > item->level)
        ++last;
    return { item + 1, static_cast<i32>(last - item - 1) };
}

}

// --- Menu ------------------------------------------------------------------------

Menu::Menu(const MenuTemplate& shape) : Menu(shape.items) {}

Menu::Menu(Rows<MenuItemTemplate> rows)
{
    for (const MenuItemTemplate* row = rows.begin(); row != rows.end();) {
        MenuItem item;
        item.kind = row->kind;
        item.command = row->command;
        const Rows<MenuItemTemplate> inside = below(row, rows.end());
        if (row->kind == MenuItemKind::Submenu)
            item.submenu = std::make_unique<Menu>(inside);
        m_items.push_back(std::move(item));
        row = inside.end();
    }
}

Menu& Menu::submenu(i32 index)
{
    for (MenuItem& item : m_items)
        if (item.submenu && index-- == 0)
            return *item.submenu;
    throw std::out_of_range("there is no such submenu");
}

void Menu::setTexts(const std::vector<utf8::Text>& texts)
{
    auto text = texts.begin();
    for (MenuItem& item : m_items) {
        if (text == texts.end())
            return;
        if (item.kind != MenuItemKind::Separator)
            item.text = *text++;
    }
}

// --- Toolbar and StatusBar ----------------------------------------------------------

Toolbar::Toolbar(const ToolbarTemplate& shape)
    : Control({ Kind::Toolbar, shape.id, {}, 0, "" }),
      m_commands(shape.commands.begin(), shape.commands.end()),
      m_pictureWidth(shape.pictureWidth),
      m_pictureHeight(shape.pictureHeight)
{
}

void Toolbar::setPictures(Image pictures)
{
    m_pictures = std::move(pictures);
    ++m_version;
}

utf8::Text Toolbar::label(i32 command) const
{
    const utf8::Text tip = Desktop::current().mainWindow()->tip(command);
    return tip.empty() ? utf8::Text::number(command) : tip;
}

// A picture stands in its button twice as large as it is.
std::vector<Rect> Toolbar::places(i32 width) const
{
    enum { kSpace = 4 };
    const i32 height = 2 * m_pictureHeight + 2 * kSpace;
    std::vector<Rect> places;
    i32 x = 0;
    i32 y = 0;
    for (const i32 command : m_commands) {
        if (command == 0) {
            places.push_back({ x, y, 2 * kSpace, height });
            x += 2 * kSpace;
            continue;
        }
        const i32 inner = m_pictures.pixels.empty() ? Desktop::current().painter().textWidth(label(command))
                                                    : 2 * m_pictureWidth;
        const i32 button = inner + 2 * kSpace;
        if (x > 0 && x + button > width) {
            if (m_commands[places.size() - 1] == 0)
                places.back().width = 0;
            x = 0;
            y += height;
        }
        places.push_back({ x, y, button, height });
        x += button;
    }
    return places;
}

i32 Toolbar::heightFor(i32 width) const
{
    return places(width).back().bottom();
}

void Toolbar::click(i32 command)
{
    Desktop::current().mainWindow()->command(command);
}

i32 StatusBar::addPane(i32 width)
{
    m_panes.push_back({ {}, width });
    return static_cast<i32>(m_panes.size()) - 1;
}

// --- MainWindow ------------------------------------------------------------------------

MainWindow::MainWindow(const utf8::Text& title, i32 menuId, i32 shortcutsId)
    : m_title(title),
      m_menu(Desktop::current().resources().menu(menuId)),
      m_shortcuts(Desktop::current().resources().shortcutsOf(shortcutsId))
{
    Desktop::current().m_mainWindow = this;
}

MainWindow::~MainWindow()
{
    Desktop::current().m_mainWindow = nullptr;
}

void MainWindow::run()
{
    m_open = true;
    while (m_open)
        Desktop::current().frame();
}

void MainWindow::placeContents(const Rect& middle)
{
    m_contents->setRect(middle);
    m_contents->onSize();
}

Toolbar& MainWindow::addToolbar(i32 id)
{
    m_toolbars.push_back(std::make_unique<Toolbar>(Desktop::current().resources().toolbar(id)));
    return *m_toolbars.back();
}

void MainWindow::removeTarget(CommandTarget& target)
{
    m_targets.erase(std::remove(m_targets.begin(), m_targets.end(), &target), m_targets.end());
}

std::vector<const CommandTarget*> MainWindow::targets() const
{
    std::vector<const CommandTarget*> all(m_targets.begin(), m_targets.end());
    all.push_back(this);
    return all;
}

CommandState MainWindow::state(i32 id) const
{
    CommandState state;
    for (const CommandTarget* target : targets()) {
        state.enabled = state.enabled || target->m_commands.count(id) != 0;
        const auto handler = target->m_states.find(id);
        if (handler != target->m_states.end()) {
            handler->second(state);
            break;
        }
    }
    return state;
}

bool MainWindow::command(i32 id)
{
    if (!state(id).enabled)
        return false;
    for (const CommandTarget* target : targets()) {
        const auto handler = target->m_commands.find(id);
        if (handler != target->m_commands.end()) {
            handler->second();
            return true;
        }
    }
    return false;
}

void MainWindow::pressKey(KeyPress press)
{
    for (const ShortcutTemplate& shortcut : m_shortcuts.shortcuts)
        if (shortcut.press == press) {
            command(shortcut.command);
            return;
        }
}

}
