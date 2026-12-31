#ifndef HOMM3_ERA_LAYOUT_H
#define HOMM3_ERA_LAYOUT_H
#include "textresource.h"

#include <stdlib.h>

class widget;

namespace Era {
// A window that a mod laid out is one block of rows in a tab separated sheet:
//
//   note  #       id  x  y  w  h  items  color/hint  back.pcx  hint item
//   note  Pcx     id  x  y  w  h  file  style                          hint
//   note  Def     id  x  y  w  h  file  frame  style                   hint
//   note  Button  id  x  y  w  h  file  hot key                        hint
//   note  Text    id  x  y  w  h  text  font  color  back  align style hint
//   note  Scroll  id  x  y  w  h  text  font  color  bar               hint
//   note  Edit    id  x  y  w  h  text  font                           hint
//
// Only the first letter of the kind counts. A block ends at the next #.
class SheetRow {
    const TSpreadsheetResource* m_sheet;
    int m_row;

public:
    enum Column {
        Kind = 1, Id, Left, Top, Width, Height, Content,   // the file or the text
        WindowColor = Content + 1, WindowPicture, WindowHintItem,
        PictureStyle = Content + 1, PictureHint,
        IconFrame = Content + 1, IconStyle, IconHint,
        ButtonKey = Content + 1, ButtonHint,
        TextFont = Content + 1, TextColor, TextBack, TextAlign, TextStyle, TextHint,
        ScrollFont = Content + 1, ScrollColor, ScrollBar, ScrollHint,
        EntryFont = Content + 1, EntryHint
    };
    SheetRow(const TSpreadsheetResource* sheet, int row) : m_sheet(sheet), m_row(row) {}
    const char* text(int column) const
    {
        const char* cell = column < m_sheet->GetNumberOfColumns(m_row) ? m_sheet->GetSpreadsheet(m_row, column) : NULL;
        return cell ? cell : "";
    }
    int number(int column) const { return atoi(text(column)); }
    char kind() const { return *text(Kind); }
};

// The row where the window with this number begins, -1 without one.
int layoutRow(const TSpreadsheetResource* sheet, int window);
// The widget of a row, NULL for an unknown kind and when its picture is
// missing. `file` names the sheet in the log.
widget* layoutWidget(const char* file, const SheetRow& row, int id);
// The hint after the last column of the row.
const char* layoutHint(const SheetRow& row);
}
#endif
