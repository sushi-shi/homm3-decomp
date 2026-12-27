// The controls with items: combos, lists, trees, tabs and tables.
#include "Dialogs/Control.h"

#include "Dialogs/Desktop.h"
#include "Dialogs/Layout.h"

#include <algorithm>

namespace dialogs {
namespace {

// Where the selection goes for a key in a row of count items, or -1 if the
// key does not move it.
i32 moved(Key key, i32 selected, i32 count, i32 page)
{
    if (count == 0)
        return -1;
    switch (key) {
    case Key::Up:
        return std::max(0, selected - 1);
    case Key::Down:
        return std::min(count - 1, selected + 1);
    case Key::PageUp:
        return std::max(0, selected - page);
    case Key::PageDown:
        return std::min(count - 1, selected + page);
    case Key::Home:
        return 0;
    case Key::End:
        return count - 1;
    default:
        return -1;
    }
}

// The next of count texts after the selected one that begins with the letter
// of the press, and after the last the first again. -1 if there is none.
template <class TextOf>
i32 nextWithLetter(KeyPress press, i32 selected, i32 count, const TextOf& textOf)
{
    if (press.modifiers & (kControl | kAlt) || !isCharacter(press.key))
        return -1;
    const i32 codePage = Desktop::current().codePage();
    const i32 letter = upperCase(static_cast<i32>(press.key), codePage);
    for (i32 step = 1; step <= count; ++step) {
        const i32 index = (selected + step) % count;
        const std::string& text = textOf(index);
        if (!text.empty() && upperCase(static_cast<u8>(text[0]), codePage) == letter)
            return index;
    }
    return -1;
}

}

// --- ItemControl --------------------------------------------------------------

ItemControl::Item& ItemControl::at(i32 index)
{
    return m_items.at(static_cast<size_t>(index));
}

const ItemControl::Item& ItemControl::at(i32 index) const
{
    return m_items.at(static_cast<size_t>(index));
}

i32 ItemControl::add(const std::string& text)
{
    if (!has(kSorted))
        return insert(count(), text);
    const i32 codePage = Desktop::current().codePage();
    const auto place = std::upper_bound(m_items.begin(), m_items.end(), text,
                                        [codePage](const std::string& left, const Item& right) {
                                            return comesBefore(left, right.text, codePage);
                                        });
    return insert(static_cast<i32>(place - m_items.begin()), text);
}

i32 ItemControl::insert(i32 index, const std::string& text)
{
    Item item;
    item.text = text;
    m_items.insert(m_items.begin() + index, std::move(item));
    if (m_selected >= index)
        ++m_selected;
    return index;
}

void ItemControl::removeItem(i32 index)
{
    m_items.erase(m_items.begin() + index);
    if (m_selected == index)
        m_selected = -1;
    else if (m_selected > index)
        --m_selected;
}

void ItemControl::clear()
{
    m_items.clear();
    m_selected = -1;
}

const std::string& ItemControl::itemText(i32 index) const
{
    return at(index).text;
}

intptr_t ItemControl::itemData(i32 index) const
{
    return index == -1 ? -1 : at(index).data;
}

void ItemControl::setItemData(i32 index, intptr_t data)
{
    at(index).data = data;
}

i32 ItemControl::itemWith(intptr_t data) const
{
    const auto found = std::find_if(m_items.begin(), m_items.end(), [data](const Item& item) { return item.data == data; });
    return found == m_items.end() ? -1 : static_cast<i32>(found - m_items.begin());
}

void ItemControl::select(i32 index)
{
    m_selected = index >= 0 && index < count() ? index : -1;
}

void ItemControl::choose(i32 index)
{
    if (!isUsable())
        return;
    focus();
    select(index);
    tell(Event::Select);
}

bool ItemControl::chooseByLetter(KeyPress press)
{
    const i32 index = nextWithLetter(press, m_selected, count(),
                                     [this](i32 place) -> const std::string& { return itemText(place); });
    if (index == -1)
        return false;
    choose(index);
    return true;
}

// --- Combo ----------------------------------------------------------------------

Combo::Combo(const ControlTemplate& shape) : ItemControl(shape), m_listHeight(rect().height - kComboHeight)
{
    setRect({ rect().x, rect().y, rect().width, kComboHeight });
}

std::string Combo::text() const
{
    if (has(kTyped))
        return m_typed;
    return selected() == -1 ? std::string() : itemText(selected());
}

void Combo::setText(const std::string& text)
{
    if (!has(kTyped))
        return;
    m_typed = text;
    ItemControl::select(-1);
}

void Combo::select(i32 index)
{
    ItemControl::select(index);
    if (has(kTyped))
        m_typed = selected() == -1 ? std::string() : itemText(selected());
}

bool Combo::press(KeyPress press)
{
    // In the text of a combo with an edit only the arrows leave it.
    if (has(kTyped) && press.key != Key::Up && press.key != Key::Down)
        return false;
    const i32 index = moved(press.key, selected(), count(), std::max(1, m_listHeight / kRowHeight));
    if (index == -1)
        return chooseByLetter(press);
    if (index != selected())
        choose(index);
    return true;
}

void Combo::type(const std::string& text)
{
    if (!isUsable())
        return;
    focus();
    setText(text);
    tell(Event::Change);
}

// --- List -------------------------------------------------------------------------

i32 List::rowsInSight() const
{
    const i32 bar = has(kColumns) ? static_cast<i32>(kScrollBar) : 0;
    return std::max(1, (rect().height - 2 - bar) / kRowHeight);
}

void List::select(i32 index)
{
    ItemControl::select(index);
    setTop(-1);
}

void List::setTop(i32 index)
{
    m_top = index;
    ++m_scrolls;
}

bool List::press(KeyPress press)
{
    // A list with columns runs down and then to the right:
    //     0 3 6
    //     1 4 7
    //     2 5
    if (has(kColumns) && (press.key == Key::Left || press.key == Key::Right)) {
        const i32 index = selected() + (press.key == Key::Left ? -rowsInSight() : rowsInSight());
        if (index >= 0 && index < count())
            choose(index);
        return true;
    }
    const i32 index = moved(press.key, selected(), count(), rowsInSight());
    if (index == -1)
        return chooseByLetter(press);
    if (index != selected())
        choose(index);
    return true;
}

void List::doubleClick()
{
    if (isUsable())
        tell(Event::DoubleClick);
}

bool CheckList::press(KeyPress press)
{
    if (press.key != Key::Space)
        return List::press(press);
    if (selected() != -1)
        toggle(selected());
    return true;
}

void CheckList::click(i32 index)
{
    if (isItemEnabled(index))
        choose(index);
    else if (isUsable())
        focus();
}

void CheckList::toggle(i32 index)
{
    if (!isUsable())
        return;
    if (index != selected())
        click(index);
    else
        focus();
    if (!isItemEnabled(index))
        return;
    setCheck(index, !check(index));
    tell(Event::Check);
}

// --- Tree --------------------------------------------------------------------------

const std::vector<std::unique_ptr<Tree::Item>>& Tree::childrenOf(const Item* parent) const
{
    return parent ? parent->children : m_root.children;
}

Tree::Item* Tree::add(Item* parent, const std::string& text, intptr_t data)
{
    auto item = std::make_unique<Item>();
    item->text = text;
    item->data = data;
    item->parent = parent;
    std::vector<std::unique_ptr<Item>>& siblings = parent ? parent->children : m_root.children;
    siblings.push_back(std::move(item));
    return siblings.back().get();
}

Tree::Item* Tree::firstChild(const Item* parent) const
{
    const auto& children = childrenOf(parent);
    return children.empty() ? nullptr : children.front().get();
}

Tree::Item* Tree::nextSibling(const Item* item) const
{
    const auto& siblings = childrenOf(item->parent);
    const auto self = std::find_if(siblings.begin(), siblings.end(),
                                   [item](const std::unique_ptr<Item>& other) { return other.get() == item; });
    return self + 1 == siblings.end() ? nullptr : self[1].get();
}

void Tree::clear()
{
    m_root.children.clear();
    m_selected = nullptr;
    m_scrollTarget = nullptr;
}

void Tree::select(Item* item)
{
    if (item == m_selected)
        return;
    m_selected = item;
    if (item)
        scrollTo(item);
    tell(Event::Select);
}

void Tree::expand(Item* item, bool open)
{
    item->open = open;
    if (open)
        return;
    for (const Item* inside = m_selected; inside; inside = inside->parent)
        if (inside->parent == item) {
            select(item);
            return;
        }
}

void Tree::scrollTo(Item* item)
{
    for (Item* parent = item ? item->parent : nullptr; parent; parent = parent->parent)
        parent->open = true;
    m_scrollTarget = item;
    ++m_scrolls;
}

std::vector<Tree::Item*> Tree::itemsInSight() const
{
    std::vector<Item*> items;
    const std::function<void(const Item*)> list = [&](const Item* parent) {
        for (const std::unique_ptr<Item>& item : childrenOf(parent)) {
            items.push_back(item.get());
            if (item->open)
                list(item.get());
        }
    };
    list(nullptr);
    return items;
}

bool Tree::press(KeyPress press)
{
    const std::vector<Item*> items = itemsInSight();
    if (items.empty())
        return false;
    if (m_selected && press.key == Key::Left) {
        if (m_selected->open && !m_selected->children.empty())
            m_selected->open = false;
        else if (m_selected->parent)
            select(m_selected->parent);
        return true;
    }
    if (m_selected && press.key == Key::Right) {
        if (!m_selected->open)
            m_selected->open = true;
        else if (!m_selected->children.empty())
            select(m_selected->children.front().get());
        return true;
    }
    const i32 count = static_cast<i32>(items.size());
    const auto found = std::find(items.begin(), items.end(), m_selected);
    const i32 selected = found == items.end() ? -1 : static_cast<i32>(found - items.begin());
    i32 index = moved(press.key, selected, count, rect().height / kRowHeight);
    if (index == -1)
        index = nextWithLetter(press, selected, count, [&items](i32 place) -> const std::string& {
            return items[static_cast<size_t>(place)]->text;
        });
    if (index == -1)
        return false;
    select(items[static_cast<size_t>(index)]);
    return true;
}

// --- TabStrip -----------------------------------------------------------------------

i32 TabStrip::add(const std::string& text, intptr_t data)
{
    m_tabs.push_back({ text, data });
    if (m_selected == -1)
        m_selected = 0;
    return count() - 1;
}

void TabStrip::clear()
{
    m_tabs.clear();
    m_selected = -1;
}

std::vector<Rect> TabStrip::places() const
{
    std::vector<Rect> places;
    i32 x = 0;
    i32 y = 0;
    for (const Tab& tab : m_tabs) {
        const i32 width = Desktop::current().painter().textWidth(captionOf(tab.text).text) + 4 * kPadding;
        if (x > 0 && x + width > rect().width) {
            x = 0;
            y += kTabHeight;
        }
        places.push_back({ x, y, width, kTabHeight });
        x += width;
    }
    return places;
}

i32 TabStrip::tabsHeight() const
{
    return m_tabs.empty() ? static_cast<i32>(kTabHeight) : places().back().bottom();
}

bool TabStrip::press(KeyPress press)
{
    if (press.key != Key::Left && press.key != Key::Right)
        return false;
    const i32 index = m_selected + (press.key == Key::Left ? -1 : 1);
    if (index >= 0 && index < count())
        choose(index);
    return true;
}

// The page that goes hands over its values before an edit on it hears that it
// lost the focus. A tab takes the focus only from a control that went with the
// page, or with a second click.
void TabStrip::choose(i32 index)
{
    if (!isUsable())
        return;
    if (index != m_selected) {
        m_selected = index;
        tell(Event::Select);
        const Control* focused = parent()->root().focused();
        if (focused && focused->isUsable())
            return;
    }
    focus();
}

// --- Table ---------------------------------------------------------------------------

void Table::addColumn(const std::string& title, i32 width)
{
    m_columns.push_back({ title, width });
}

i32 Table::innerWidth() const
{
    return rect().width - 2 - kScrollBar;
}

i32 Table::insert(i32 index, const std::string& text, intptr_t data)
{
    Row row{ std::vector<std::string>(m_columns.size()), data };
    row.cells.at(0) = text;
    m_rows.insert(m_rows.begin() + index, std::move(row));
    if (m_selected >= index)
        ++m_selected;
    return index;
}

void Table::setCell(i32 row, i32 column, const std::string& text)
{
    m_rows.at(static_cast<size_t>(row)).cells.at(static_cast<size_t>(column)) = text;
}

const std::string& Table::cell(i32 row, i32 column) const
{
    return m_rows.at(static_cast<size_t>(row)).cells.at(static_cast<size_t>(column));
}

void Table::removeRow(i32 index)
{
    m_rows.erase(m_rows.begin() + index);
    if (m_selected == index) {
        m_selected = -1;
        tell(Event::Select);
    } else if (m_selected > index) {
        --m_selected;
    }
}

void Table::sort(const std::function<bool(intptr_t left, intptr_t right)>& before)
{
    std::vector<std::pair<Row, bool>> rows;
    for (i32 index = 0; index < count(); ++index)
        rows.emplace_back(std::move(m_rows[static_cast<size_t>(index)]), index == m_selected);
    std::stable_sort(rows.begin(), rows.end(), [&before](const auto& left, const auto& right) {
        return before(left.first.data, right.first.data);
    });
    for (i32 index = 0; index < count(); ++index) {
        m_rows[static_cast<size_t>(index)] = std::move(rows[static_cast<size_t>(index)].first);
        if (rows[static_cast<size_t>(index)].second)
            m_selected = index;
    }
}

void Table::select(i32 index)
{
    if (index == m_selected)
        return;
    m_selected = index;
    ++m_scrolls;
    tell(Event::Select);
}

bool Table::press(KeyPress press)
{
    i32 index = moved(press.key, m_selected, count(), std::max(1, rect().height / kRowHeight - 2));
    if (index == -1)
        index = nextWithLetter(press, m_selected, count(),
                               [this](i32 row) -> const std::string& { return cell(row, 0); });
    if (index == -1)
        return false;
    select(index);
    return true;
}

void Table::clickColumn(i32 column)
{
    if (isUsable())
        tell(Event::ColumnClick, column);
}

void Table::doubleClick()
{
    if (isUsable())
        tell(Event::DoubleClick);
}

}
