// Where texts go in the controls, for the painter and for the check that
// they fit.
#ifndef HOMM3_DIALOGS_LAYOUT_H
#define HOMM3_DIALOGS_LAYOUT_H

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
    std::string text;
    i32 underlined = -1;
};
Caption captionOf(const std::string& text);
// The caption that shows a text as it is, with each "&" in it.
std::string captionShowing(const std::string& text);
// The letter as an upper case one, or 0.
i32 mnemonicOf(const std::string& text);

// The lines of a text broken at its line ends and, for a width in pixels, at
// spaces.
std::vector<std::string> breakLines(const std::string& text, i32 width);

// A caption that needs more room than its control has.
struct Misfit {
    const Control* control;
    std::string text;
    i32 needed; // pixels: the width, or the height of a text of several lines
    i32 room;
};
// Those of a dialog and its panels, the hidden ones too.
std::vector<Misfit> misfits(const Dialog& dialog);

// The width and the height that every dialog of the tables fits into. A page
// counts with the sheet around it.
Rect roomForDialogs(const Resources& resources);

// Text in the code page's alphabet, without regard to case.
bool comesBefore(const std::string& left, const std::string& right, i32 codePage);
i32 upperCase(i32 character, i32 codePage);

}

#endif
