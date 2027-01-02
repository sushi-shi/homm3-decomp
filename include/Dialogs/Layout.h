// Where texts go in the controls, for the painter and for the check that
// they fit.
#ifndef HOMM3_DIALOGS_LAYOUT_H
#define HOMM3_DIALOGS_LAYOUT_H

#include "Platform/Utf8.h"

#include "Dialogs/Desktop.h"

namespace dialogs {

enum {
    kLineHeight = kCellHeight, // from one line of a text to the next
    kRowHeight = 18,           // an item of a list, a tree or a table
    kComboHeight = 26,         // a closed combo
    kBoxSize = 14,             // the square of a check box
    kBoxGap = 5,               // between it and its text
    kPadding = 4,              // between the edge of a control and its text
    kIndent = 18,              // a level of a tree
    kScrollBar = 14,
    kTabHeight = 24,
};

// A caption as it is shown: "&Add" is "Add" with a line under the letter
// that works with the Alt key, "&&" is one "&".
struct Caption {
    utf8::Text text;
    i32 underlined = -1;
};
Caption captionOf(const utf8::Text& text);
// The caption that shows a text as it is, with each "&" in it.
utf8::Text captionShowing(const utf8::Text& text);
// The letter as an upper case one, or 0.
i32 mnemonicOf(const utf8::Text& text);

// The lines of a text broken at its line ends and, for a width in pixels, at
// spaces.
std::vector<utf8::Text> breakLines(const utf8::Text& text, i32 width);

// A caption that needs more room than its control has.
struct Misfit {
    const Control* control;
    utf8::Text text;
    i32 needed; // pixels: the width, or the height of a text of several lines
    i32 room;
};
// Those of a dialog and its panels, the hidden ones too.
std::vector<Misfit> misfits(const Dialog& dialog);

// The width and the height that every dialog of the tables fits into. A page
// counts with the sheet around it.
Rect roomForDialogs(const Resources& resources);

// Order by Unicode letters without regard to case.
bool comesBefore(const utf8::Text& left, const utf8::Text& right);
i32 upperCase(i32 character);

}

#endif
