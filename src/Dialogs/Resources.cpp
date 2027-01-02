#include "Dialogs/Resources.h"

#include <stdexcept>
#include <string>

namespace dialogs {
namespace {

template <class Row>
const Row& find(const Rows<Row>& rows, i32 id, utf8::View what)
{
    for (const Row& row : rows)
        if (row.id == id)
            return row;
    throw std::out_of_range(("there is no " + what + " " + utf8::Text::number(id)).bytes());
}

}

const DialogTemplate& Resources::dialog(i32 id) const
{
    return find(dialogs, id, "dialog");
}

const MenuTemplate& Resources::menu(i32 id) const
{
    return find(menus, id, "menu");
}

const ShortcutsTemplate& Resources::shortcutsOf(i32 id) const
{
    return find(shortcuts, id, "table of shortcuts");
}

const ToolbarTemplate& Resources::toolbar(i32 id) const
{
    return find(toolbars, id, "toolbar");
}

utf8::View Resources::string(i32 id) const
{
    return find(strings, id, "string").text;
}

}
