#include "Dialogs/Desktop.h"

#include "Dialogs/MainWindow.h"

#include <algorithm>

namespace dialogs {
namespace {

Desktop* g_current = nullptr;

}

Desktop::Desktop(Painter& painter, const Resources& resources)
    : m_painter(painter), m_resources(resources), m_previous(g_current)
{
    g_current = this;
}

Desktop::~Desktop()
{
    g_current = m_previous;
}

Desktop& Desktop::current()
{
    if (!g_current)
        throw std::logic_error("there is no desktop for the dialogs");
    return *g_current;
}

void Desktop::add(Dialog& dialog, bool waits)
{
    m_dialogs.push_back(&dialog);
    if (waits)
        m_waiting.push_back(&dialog);
}

void Desktop::drop(const Dialog& dialog)
{
    if (!g_current)
        return;
    std::vector<Dialog*>& all = g_current->m_dialogs;
    all.erase(std::remove(all.begin(), all.end(), &dialog), all.end());
    std::vector<const Dialog*>& waiting = g_current->m_waiting;
    waiting.erase(std::remove(waiting.begin(), waiting.end(), &dialog), waiting.end());
}

bool Desktop::isWaiting(const Dialog& dialog) const
{
    return std::find(m_waiting.begin(), m_waiting.end(), &dialog) != m_waiting.end();
}

//     main window < dialog < dialog that waits < dialog
//                            ^ usable from here on
bool Desktop::isUsable(const Dialog* window) const
{
    if (m_waiting.empty())
        return window == nullptr || std::find(m_dialogs.begin(), m_dialogs.end(), window) != m_dialogs.end();
    const auto last = std::find(m_dialogs.begin(), m_dialogs.end(), m_waiting.back());
    return std::find(last, m_dialogs.end(), window) != m_dialogs.end();
}

Dialog* Desktop::front() const
{
    return m_dialogs.empty() ? nullptr : m_dialogs.back();
}

void Desktop::frame()
{
    // An earlier action may have closed the dialog of a later one.
    for (const Action& action : m_painter.paint(*this, true))
        if (m_contextMenu || isUsable(action.window))
            action.run();
}

void Desktop::pressKey(KeyPress press)
{
    if (Dialog* dialog = front())
        dialog->pressKey(press);
    else if (m_mainWindow)
        m_mainWindow->pressKey(press);
}

void Desktop::quit()
{
    if (Dialog* dialog = front())
        dialog->cancel();
    else if (m_mainWindow && m_mainWindow->onClose())
        m_mainWindow->close();
}

void Desktop::chooseFromContextMenu(i32 command)
{
    m_contextMenu = nullptr;
    m_chosen = command;
}

i32 runContextMenu(Menu& menu)
{
    Desktop& desktop = Desktop::current();
    desktop.m_contextMenu = &menu;
    desktop.m_chosen = 0;
    while (desktop.m_contextMenu)
        desktop.frame();
    const i32 command = desktop.m_chosen;
    if (command != 0 && desktop.mainWindow())
        desktop.mainWindow()->command(command);
    return command;
}

}
