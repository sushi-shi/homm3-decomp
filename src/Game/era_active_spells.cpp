#include "includes.h"
#include "army.h"
#include "font.h"
#include "game.h"
#include "global.h"
#include "kb.h"
#include "misc.h"
#include "spell_type.h"
#include "textwdgt.h"
#include "era.h"
#include "era_rounds.h"
#include "era_frame.h"
#include "era_battle_panel.h"

#include <math.h>

namespace Era {

// "Interface_EnhancedCreatureInformation.era" (0x10007CA0). S or a left click opens the
// list beside its button. A right click puts the list at the mouse.
//
//   +-----------------+
//   | [~~] [~~] [~~]  |
//   |  x3   x2  x50   |
//   | [~~] [~~]       |
//   |  x1             |    no number for spells without an end
//   +-----------------+
class ActiveSpellsWindow : public FrameWindow {
    enum { Margin = 20, Gap = 5, Border = 35, NumberTop = 25, NumberHeight = 14, FirstNumber = 1100,
           RightRoom = 200, BottomRoom = 48 };

public:
    ActiveSpellsWindow(const army& stack, const StackSpells& active, int columns, int rows, int mouseX, int mouseY)
        : FrameWindow(place(mouseX, gScreen.width - extent(columns, ACTIVE_SPELL_ICON_WIDTH) - RightRoom),
                      place(mouseY, gScreen.height - extent(rows, ACTIVE_SPELL_ICON_HEIGHT) - BottomRoom),
                      extent(columns, ACTIVE_SPELL_ICON_WIDTH), extent(rows, ACTIVE_SPELL_ICON_HEIGHT))
    {
        frame(giCurPlayer, false);
        for (int i = 0; i < active.count; ++i) {
            const int left = Margin + i % columns * (ACTIVE_SPELL_ICON_WIDTH + Gap);
            const int top = Margin + i / columns * (ACTIVE_SPELL_ICON_HEIGHT + Gap);
            const SpellID spell = active.spells[i];
            widget* icon = new iconWidget(left, top, ACTIVE_SPELL_ICON_WIDTH, ACTIVE_SPELL_ICON_HEIGHT, NO_WIDGET_ID,
                                          "spellint.def", spell + ACTIVE_SPELL_FIRST_FRAME);
            const std::string rounds = describeSpell(*icon, stack, spell);
            append(icon);
            if (!rounds.empty())
                append(new textWidget(left, top + NumberTop, ACTIVE_SPELL_ICON_WIDTH, NumberHeight, rounds.c_str(),
                                      "tiny.fnt", font::WHITE, FirstNumber + i,
                                      font::RIGHT_JUSTIFIED | font::VERT_CENTER_JUSTIFIED));
        }
    }

private:
    static int extent(int count, int size) { return count * (size + Gap) + Border; }
    static int place(int wanted, int highest) { return max(0, min(wanted, highest)); }
};

bool activeSpells(const army& stack, const widget* beside)
{
    if (!plugins())
        return false;
    const StackSpells active(stack, StackSpells::Window);
    const int count = active.count;
    if (!count)
        return false;
    // As square as possible: 1x1, 2x1, 2x2, 3x2, 3x3 ...
    int columns = static_cast<int>(sqrt(double(count)));
    int rows = (count - 1 + columns) / columns;
    if (rows > columns) {
        ++columns;
        --rows;
    }
    int x;
    int y;
    gpMouseManager->MouseCoords(x, y);
    if (beside) {
        x = beside->parentWindow->x + beside->x;
        y = beside->parentWindow->y + beside->y;
    }
    ActiveSpellsWindow window(stack, active, columns, rows, x, y);
    gpWindowManager->DoQuickView(&window);
    return true;
}
}
