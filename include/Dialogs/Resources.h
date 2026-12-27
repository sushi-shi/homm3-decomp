// What an editor's dialogs, menus, toolbars and shortcuts are made of: tables
// of plain rows. src/Editor/Resources and src/CampaignEditor/Resources hold
// the two editors' tables.
#ifndef HOMM3_DIALOGS_RESOURCES_H
#define HOMM3_DIALOGS_RESOURCES_H

#include "Dialogs/Key.h"
#include "fixed_ints.h"

namespace dialogs {

// A rectangle in dialog units in the tables, in pixels everywhere else.
struct Rect {
    i32 x = 0;
    i32 y = 0;
    i32 width = 0;
    i32 height = 0;

    i32 right() const { return x + width; }
    i32 bottom() const { return y + height; }
};

inline bool operator==(const Rect& left, const Rect& right)
{
    return left.x == right.x && left.y == right.y && left.width == right.width && left.height == right.height;
}

// Whether two rectangles share a pixel.
inline bool overlap(const Rect& left, const Rect& right)
{
    return left.x < right.right() && right.x < left.right() && left.y < right.bottom() && right.y < left.bottom();
}

inline bool contains(const Rect& outer, const Rect& inner)
{
    return inner.x >= outer.x && inner.y >= outer.y && inner.right() <= outer.right()
           && inner.bottom() <= outer.bottom();
}

// Dialog units are a quarter of the font's mean width and an eighth of its
// height. The original's font, MS Sans Serif in 8 points, has 6 by 13 pixels
// at 96 dots an inch. Here a letter's cell is always 8 by 16 pixels, so a
// unit is 2 pixels both ways and the largest dialog, 311 by 271 units, is
// 622 by 542 pixels. The painter scales the finished picture for a display of
// a higher density.
enum { kCellWidth = 8, kCellHeight = 16 };

inline Rect toPixels(const Rect& units)
{
    return { units.x * kCellWidth / 4, units.y * kCellHeight / 8, units.width * kCellWidth / 4,
             units.height * kCellHeight / 8 };
}

enum class Kind : u8 {
    Text,        // begins a group of radio buttons' neighbours by itself
    Line,        // a separator, one unit wide or high
    Picture,
    Group,       // a frame with a caption
    PushButton,
    CheckBox,
    RadioButton,
    Edit,
    Combo,       // its height is that with the list open
    List,
    CheckList,
    Spin,        // two arrows, for the control before it
    Tree,
    TabStrip,
    Table,       // rows of several columns under headings
    Slider,
    Progress,
    // The kinds below are in no table.
    Panel,       // a dialog, also one inside another
    Toolbar,
    Canvas,      // drawn by the program (Dialogs/Canvas.h)
    Symbol,      // the sign of a message box
};

// What a control or a dialog has besides its kind. Edits, combos, lists and
// push buttons are stops of the Tab key unless kNoTabStop; the others only
// with kTabStop. Of a group of radio buttons the checked one is the stop.
enum Style : u32 {
    kHidden = 1 << 0,
    kGroupStart = 1 << 1,
    kTabStop = 1 << 2,
    kNoTabStop = 1 << 3,
    kFrame = 1 << 4,        // a sunken frame around it
    kNoFrame = 1 << 5,      // an edit without one
    kCentered = 1 << 6,
    kRightAligned = 1 << 7,
    kClickable = 1 << 8,    // a text that tells of clicks
    kDefault = 1 << 9,      // the button of the Enter key
    kThreeStates = 1 << 10, // a check box that its dialog checks, with a state between
    kDigits = 1 << 11,
    kLines = 1 << 12,       // an edit of several lines
    kReadOnly = 1 << 13,
    kEnterIsText = 1 << 14, // Enter begins a line; without it only Ctrl+Enter does
    kTyped = 1 << 15,       // a combo with an edit
    kSorted = 1 << 16,
    kColumns = 1 << 17,     // a list that runs down and then to the right
    kInsideEdit = 1 << 18,  // a spin at the right end of its edit, and in step with its number
    kTicks = 1 << 19,       // a slider with a mark for every value
    // Of a dialog.
    kInside = 1 << 20,      // a panel of another dialog
    kNoClose = 1 << 21,     // no close box in the title
    kNoTitle = 1 << 22,     // no title either, as a picture that shows while a program starts
    // Of a canvas.
    kScrollsAcross = 1 << 23,
    kScrollsDown = 1 << 24,
};

struct ControlTemplate {
    Kind kind;
    i32 id;
    Rect units;
    u32 style;
    const char* text;
};

// Rows of a table.
template <class T>
struct Rows {
    const T* first = nullptr;
    i32 count = 0;

    constexpr Rows() = default;
    template <size_t size>
    constexpr Rows(const T (&rows)[size]) : first(rows), count(static_cast<i32>(size)) {}
    constexpr Rows(const T* rows, i32 size) : first(rows), count(size) {}

    const T* begin() const { return first; }
    const T* end() const { return first + count; }
};

struct DialogTemplate {
    i32 id;
    const char* name;
    i32 width; // in dialog units, without the title
    i32 height;
    u32 style;
    const char* text;
    Rows<ControlTemplate> controls;
};

enum class MenuItemKind : u8 { Command, Separator, Submenu };

// A menu item. The items of a submenu follow it, one level deeper.
struct MenuItemTemplate {
    i32 level;
    MenuItemKind kind;
    i32 command;
};

struct MenuTemplate {
    i32 id;
    const char* name;
    Rows<MenuItemTemplate> items;
};

struct ShortcutTemplate {
    KeyPress press;
    i32 command;
};

struct ShortcutsTemplate {
    i32 id;
    const char* name;
    Rows<ShortcutTemplate> shortcuts;
};

// A toolbar's commands, 0 for a gap, and the size of its pictures.
struct ToolbarTemplate {
    i32 id;
    const char* name;
    i32 pictureWidth;
    i32 pictureHeight;
    Rows<i32> commands;
};

struct StringTemplate {
    i32 id;
    const char* text;
};

struct Resources {
    Rows<DialogTemplate> dialogs;
    Rows<MenuTemplate> menus;
    Rows<ShortcutsTemplate> shortcuts;
    Rows<ToolbarTemplate> toolbars;
    Rows<StringTemplate> strings;

    // The row with an id. They throw std::out_of_range if there is none.
    const DialogTemplate& dialog(i32 id) const;
    const MenuTemplate& menu(i32 id) const;
    const ShortcutsTemplate& shortcutsOf(i32 id) const;
    const ToolbarTemplate& toolbar(i32 id) const;
    const char* string(i32 id) const;
};

}

#endif
