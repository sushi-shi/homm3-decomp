// The controls of the dialogs: what they hold, what the dialog's logic asks
// of them, and what a player does to them. They know neither a window nor how
// they look; a Painter (Dialogs/Desktop.h) draws them and turns the player's
// input into the calls that each class lists last.
//
// Text is bytes in the code page of the current language.
#ifndef HOMM3_DIALOGS_CONTROL_H
#define HOMM3_DIALOGS_CONTROL_H

#include "Dialogs/Key.h"
#include "Dialogs/Resources.h"

#include <functional>
#include <memory>
#include <string>
#include <utility>
#include <vector>

namespace dialogs {

class Dialog;

// What a control tells the dialog it is in.
enum class Event : u8 {
    Click,
    DoubleClick,
    Change,      // the text of an edit or of a combo with an edit
    Select,      // another item, or none
    Check,       // the box of a check list's item
    Focus,
    FocusLost,
    Step,        // a spin is about to move: its position and the step
    ColumnClick, // the heading of a table: its column
    Key,         // a key in the control: the key and its modifiers
};

class Control {
public:
    explicit Control(const ControlTemplate& shape);
    virtual ~Control();
    Control(const Control&) = delete;
    Control& operator=(const Control&) = delete;

    Kind kind() const { return m_kind; }
    i32 id() const { return m_id; }
    bool has(Style style) const { return (m_style & style) != 0; }
    // A number no other control has had.
    u32 serial() const { return m_serial; }

    virtual std::string text() const { return m_text; }
    virtual void setText(const std::string& text) { m_text = text; }

    // Whether the control itself is enabled and visible.
    bool isEnabled() const { return m_enabled; }
    bool isVisible() const { return m_visible; }
    void enable(bool enabled = true);
    void show(bool visible = true) { m_visible = visible; }
    // Whether the player can use it now: it and everything it lies in is.
    bool isUsable() const;

    // The place in the dialog, in pixels.
    const Rect& rect() const { return m_rect; }
    void setRect(const Rect& rect) { m_rect = rect; }

    Dialog* parent() const { return m_parent; }
    // The control after this one in the order of the Tab key.
    Control* next() const;
    // Moves it behind another control of the same dialog in that order.
    void placeAfter(const Control& other);
    // Takes it out of its dialog for good. The object stays until the dialog
    // goes, so that references to it hold.
    void remove();
    bool isRemoved() const { return m_removed; }

    void focus();
    bool hasFocus() const;

    // Whether the control can have the focus at all.
    virtual bool takesFocus() const { return false; }
    // Whether the Tab key stops at it.
    virtual bool isTabStop() const { return takesFocus() && has(kTabStop); }
    // A key while it has the focus. False leaves it to the dialog.
    virtual bool press(KeyPress) { return false; }

protected:
    // Tells the dialog; the answer of its handler, false without one.
    bool tell(Event event, i32 first = 0, i32 second = 0);
    virtual void onEnable(bool) {}

private:
    friend class Dialog;
    friend class Sheet;

    Kind m_kind;
    i32 m_id;
    u32 m_style;
    u32 m_serial;
    Rect m_rect;
    std::string m_text;
    Dialog* m_parent = nullptr;
    bool m_enabled = true;
    bool m_visible;
    bool m_removed = false;
};

// A push button, a check box or a radio button.
class Button : public Control {
public:
    using Control::Control;

    // 0 is off, 1 on and 2 the state between of a check box with three.
    i32 check() const { return m_check; }
    void setCheck(i32 state) { m_check = state; }

    // The radio buttons of its group, itself among them, in order.
    std::vector<Button*> group() const;

    bool takesFocus() const override { return true; }
    bool isTabStop() const override;
    bool press(KeyPress press) override;

    // The player's.
    void click();
    void doubleClick();

private:
    i32 m_check = 0;
};

// A text that the player cannot change, over as many lines as fit.
class Text : public Control {
public:
    using Control::Control;

    // Marks it like a control that has the focus.
    void showFocus(bool shown) { m_focusShown = shown; }
    bool isFocusShown() const { return m_focusShown; }

    // The player's, if it is kClickable.
    void click();

private:
    bool m_focusShown = false;
};

// A picture of 32-bit pixels, red in the lowest byte and the opacity in the
// highest.
struct Image {
    i32 width = 0;
    i32 height = 0;
    std::vector<u32> pixels;
};

// From the editors' 15-bit pixels, five bits each of red, green and blue, the
// blue in the lowest; a row is pitch pixels long.
Image imageFrom15Bit(const u16* pixels, i32 width, i32 height, i32 pitch);

class Picture : public Control {
public:
    using Control::Control;

    const Image& image() const { return m_image; }
    void setImage(Image image);
    // Changes with the picture.
    u32 version() const { return m_version; }

private:
    Image m_image;
    u32 m_version = 0;
};

// A picture in its own size that the program draws and the player points at, as
// in the middle of the main window. Where there is less room it scrolls:
//
//     +-----------------+-+
//     | the part of the |^|     The player's come with the pixel of the
//     | picture that is | |     picture under the pointer, wherever it is
//     | in sight        |v|     scrolled.
//     +-----------------+-+
//     |<               >| |
//     +-----------------+-+
class View : public Control {
public:
    View();

    const Image& image() const { return m_image; }
    // Changes with the picture.
    u32 version() const { return m_version; }

    // What the pointer says over a pixel, "" for nothing.
    virtual std::string tip(i32, i32) const { return {}; }

    // The player's: the left button goes down, the second time soon after the
    // first, and a click with the right button.
    virtual void onPress(i32, i32) {}
    virtual void onDoublePress(i32, i32) {}
    virtual void onRightClick(i32, i32) {}

protected:
    void setImage(Image image);

private:
    Image m_image;
    u32 m_version = 0;
};

class Edit : public Control {
public:
    explicit Edit(const ControlTemplate& shape);

    // Tells of a change also when the program makes it, unless the edit has
    // several lines: the editors rely on both.
    void setText(const std::string& text) override;
    // The most bytes that the player can type.
    void setLimit(i32 limit) { m_limit = limit; }
    i32 limit() const { return m_limit; }
    void setReadOnly(bool readOnly) { m_readOnly = readOnly; }
    bool isReadOnly() const { return m_readOnly; }

    bool takesFocus() const override { return true; }
    bool isTabStop() const override { return !has(kNoTabStop); }
    bool press(KeyPress press) override;

    // The player's: the whole text after a change.
    void type(const std::string& text);

private:
    friend class Dialog;

    i32 m_limit = 30000;
    bool m_readOnly;
    class Spin* m_spin = nullptr;
};

// Two arrows that step a number. With kInsideEdit the number is the text of
// the edit before it; without, only its own position, and the dialog follows
// it with Event::Step.
class Spin : public Control {
public:
    using Control::Control;

    void setRange(i32 lowest, i32 highest);
    void setPosition(i32 position);
    // The number in the edit if it is one within the range, or else the last
    // position.
    i32 position() const;
    // The longest step of an arrow that is held, 20 at first.
    void setLongestStep(i32 step) { m_longestStep = step; }
    // The step of an arrow that is held for so many seconds: 1, 5 after two
    // seconds and 20 after five.
    i32 stepAfter(double seconds) const;

    // The player's: a step up (1) or down (-1), or a longer one while the
    // arrow is held.
    void step(i32 step);

private:
    friend class Dialog;

    Edit* m_edit = nullptr;
    i32 m_lowest = 0;
    i32 m_highest = 100;
    i32 m_position = 0;
    i32 m_longestStep = 20;
};

// What a combo, a list and a check list have in common: items of a text and a
// number, one of them selected or none (-1). With kSorted a new item goes to
// its place in the alphabet.
class ItemControl : public Control {
public:
    using Control::Control;

    i32 count() const { return static_cast<i32>(m_items.size()); }
    // Both return the place of the new item.
    i32 add(const std::string& text);
    i32 insert(i32 index, const std::string& text);
    void removeItem(i32 index);
    void clear();
    const std::string& itemText(i32 index) const;
    // -1 for the item -1, so that the number of the selected item can be
    // asked for when none is. Any other index without an item is an error,
    // std::out_of_range.
    intptr_t itemData(i32 index) const;
    void setItemData(i32 index, intptr_t data);
    i32 selected() const { return m_selected; }
    // The number of the selected item, or another one while none is: so a value
    // that the list does not offer stays until the player chooses.
    intptr_t selectedData(intptr_t otherwise) const { return m_selected == -1 ? otherwise : itemData(m_selected); }
    // The first item with a number, -1 for none.
    i32 itemWith(intptr_t data) const;
    // Does not tell the dialog, as the player's choose() does.
    virtual void select(i32 index);

    bool takesFocus() const override { return true; }
    bool isTabStop() const override { return !has(kNoTabStop); }

    // The player's.
    void choose(i32 index);

protected:
    struct Item {
        std::string text;
        intptr_t data = 0;
        i32 check = 0;
        bool enabled = true;
    };

    Item& at(i32 index);
    const Item& at(i32 index) const;
    // The next item after the selected one that begins with the character.
    bool chooseByLetter(KeyPress press);

    std::vector<Item> m_items;
    i32 m_selected = -1;
};

// A closed list that drops down; with kTyped its text can be any.
class Combo : public ItemControl {
public:
    explicit Combo(const ControlTemplate& shape);

    std::string text() const override;
    // Only a combo with an edit takes a text of its own.
    void setText(const std::string& text) override;
    void select(i32 index) override;
    void setLimit(i32 limit) { m_limit = limit; }
    i32 limit() const { return m_limit; }
    // Lets only digits be typed.
    void setDigitsOnly(bool digits) { m_digits = digits; }
    bool isDigitsOnly() const { return m_digits; }
    // The height of the open list.
    i32 listHeight() const { return m_listHeight; }

    bool press(KeyPress press) override;

    // The player's.
    void type(const std::string& text);

private:
    std::string m_typed;
    i32 m_limit = 30000;
    i32 m_listHeight;
    bool m_digits = false;
};

class List : public ItemControl {
public:
    using ItemControl::ItemControl;

    void select(i32 index) override;
    // Scrolls so that the item is the first in sight.
    void setTop(i32 index);
    i32 top() const { return m_top; }
    // Changes with every wish to scroll.
    u32 scrolls() const { return m_scrolls; }
    // Where a text goes on after each tab character, in dialog units.
    void setTabStops(std::vector<i32> units) { m_tabStops = std::move(units); }
    const std::vector<i32>& tabStops() const { return m_tabStops; }
    // Of a list with kColumns, in pixels.
    void setColumnWidth(i32 width) { m_columnWidth = width; }
    // The width inside the frame, which the columns share.
    i32 innerWidth() const { return rect().width - 2; }
    i32 columnWidth() const { return m_columnWidth; }
    // How many items are in sight above one another.
    i32 rowsInSight() const;

    bool press(KeyPress press) override;

    // The player's.
    void doubleClick();

private:
    i32 m_top = 0;
    u32 m_scrolls = 0;
    std::vector<i32> m_tabStops;
    i32 m_columnWidth = 200;
};

// A list with a check box before each item.
class CheckList : public List {
public:
    using List::List;

    i32 check(i32 index) const { return at(index).check; }
    void setCheck(i32 index, i32 state) { at(index).check = state; }
    bool isItemEnabled(i32 index) const { return at(index).enabled; }
    void enableItem(i32 index, bool enabled) { at(index).enabled = enabled; }

    bool press(KeyPress press) override;

    // The player's: a click on the box, which selects the item too.
    void toggle(i32 index);
};

class Tree : public Control {
public:
    struct Item {
        std::string text;
        intptr_t data = 0;
        bool bold = false;
        bool open = false;
        Item* parent = nullptr;
        std::vector<std::unique_ptr<Item>> children;
    };

    using Control::Control;

    // As the last child of parent, or at the top for nullptr.
    Item* add(Item* parent, const std::string& text, intptr_t data = 0);
    // The first item below another, or at the top for nullptr.
    Item* firstChild(const Item* parent) const;
    Item* nextSibling(const Item* item) const;
    void clear();
    Item* selected() const { return m_selected; }
    // Opens what the item lies in and scrolls to it. Tells the dialog, also
    // when the program selects.
    void select(Item* item);
    void expand(Item* item, bool open) { item->open = open; }
    void scrollTo(Item* item);
    const Item* scrollTarget() const { return m_scrollTarget; }
    u32 scrolls() const { return m_scrolls; }
    // The items whose parents are all open, from the top.
    std::vector<Item*> itemsInSight() const;

    bool takesFocus() const override { return true; }
    bool press(KeyPress press) override;

private:
    const std::vector<std::unique_ptr<Item>>& childrenOf(const Item* parent) const;

    Item m_root;
    Item* m_selected = nullptr;
    const Item* m_scrollTarget = nullptr;
    u32 m_scrolls = 0;
};

// Tabs over a page, in as many rows as they need.
class TabStrip : public Control {
public:
    using Control::Control;

    i32 add(const std::string& text, intptr_t data = 0);
    i32 count() const { return static_cast<i32>(m_tabs.size()); }
    const std::string& tabText(i32 index) const { return m_tabs.at(static_cast<size_t>(index)).text; }
    intptr_t tabData(i32 index) const { return m_tabs.at(static_cast<size_t>(index)).data; }
    void clear();
    i32 selected() const { return m_selected; }
    // Does not tell the dialog, as the player's choose() does.
    void select(i32 index) { m_selected = index; }
    // Where the tabs are, in pixels from the strip's corner.
    std::vector<Rect> places() const;
    // The height of the rows of tabs.
    i32 tabsHeight() const;

    bool takesFocus() const override { return true; }
    bool isTabStop() const override { return true; }
    bool press(KeyPress press) override;

    // The player's.
    void choose(i32 index);

private:
    struct Tab {
        std::string text;
        intptr_t data;
    };
    std::vector<Tab> m_tabs;
    i32 m_selected = -1;
};

// Rows of several columns, one row selected or none (-1).
class Table : public Control {
public:
    struct Column {
        std::string title;
        i32 width; // in pixels
    };

    using Control::Control;

    void addColumn(const std::string& title, i32 width);
    const std::vector<Column>& columns() const { return m_columns; }
    // The width that the columns can share, beside the scroll bar.
    i32 innerWidth() const;
    i32 count() const { return static_cast<i32>(m_rows.size()); }
    // A row with a text for its first column; returns its place.
    i32 insert(i32 index, const std::string& text, intptr_t data = 0);
    void setCell(i32 row, i32 column, const std::string& text);
    const std::string& cell(i32 row, i32 column) const;
    void removeRow(i32 index);
    intptr_t rowData(i32 index) const { return m_rows.at(static_cast<size_t>(index)).data; }
    // Orders the rows by the numbers they carry; the selected row stays so.
    void sort(const std::function<bool(intptr_t left, intptr_t right)>& before);
    i32 selected() const { return m_selected; }
    // Tells the dialog, also when the program selects.
    void select(i32 index);
    u32 scrolls() const { return m_scrolls; }

    bool takesFocus() const override { return true; }
    bool press(KeyPress press) override;

    // The player's.
    void clickColumn(i32 column);
    void doubleClick();

private:
    struct Row {
        std::vector<std::string> cells;
        intptr_t data;
    };
    std::vector<Column> m_columns;
    std::vector<Row> m_rows;
    i32 m_selected = -1;
    u32 m_scrolls = 0;
};

// A slider or a progress bar.
class Gauge : public Control {
public:
    using Control::Control;

    void setRange(i32 lowest, i32 highest);
    i32 lowest() const { return m_lowest; }
    i32 highest() const { return m_highest; }
    void setPosition(i32 position);
    i32 position() const { return m_position; }

    bool takesFocus() const override { return kind() == Kind::Slider; }
    bool press(KeyPress press) override;

    // The player's, on a slider.
    void slide(i32 position);

private:
    i32 m_lowest = 0;
    i32 m_highest = 100;
    i32 m_position = 0;
};

// The control for a row of a table.
std::unique_ptr<Control> makeControl(const ControlTemplate& shape);

}

#endif
