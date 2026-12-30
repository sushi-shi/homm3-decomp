#include "platform.h"
#include "includes.h"
#include "army.h"
#include "bitmap16.h"
#include "bitmap816.h"
#include "border.h"
#include "cmbtmgr.h"
#include "csprite.h"
#include "font.h"
#include "game.h"
#include "global.h"
#include "hero.h"
#include "misc.h"
#include "resourcemanager.h"
#include "spell_type.h"
#include "spelldefs.h"
#include "text.h"
#include "textresource.h"
#include "textwdgt.h"
#include "wingraph.h"
#include "winmgr.h"
#include "era.h"
#include "era_battle_panel.h"
#include "era_repairs.h"
#include "era_language.h"
#include "era_pixels.h"
#include "era_settings.h"

#include <stdio.h>
#include <string.h>

namespace Era {

// "Interface_EnhancedCreatureInformation.era", MonPreview (0x10003620 to 0x10004910).
//
//          the game's panel          with numbers, 73 higher and 13 lower      without numbers
//    0   +------------------+      0   +------------------+              0   +------------------+
//        | [portrait]  12   |          |  as before       |              7   | [~~]x3   [~~]x2  |  12 spells
//   75   | attack ... health|    131   | HP left, Dead    |                  | [~~]x1           |
//  131   | morale, luck     |    156   |..................| CCrPop.pcx       |        ...       |
//  169   | [  spell 1  ]    |    160   | Stat ... Casts   | from row 70  126 +------------------+
//        | [  spell 2  ]    |    217   | morale, luck     |
//        | [  spell 3  ]    |    254   | [~~]x3   [~~]x2  | 12 spells
//  288   +------------------+    374   +------------------+
enum {
    Higher = 73,
    Taller = 86,
    LowerTop = 156,
    LowerFirstRow = 70,

    LabelLeft = 9,
    LabelWidth = 34,
    ValueWidth = 60,
    LineHeight = 12,
    MoraleTop = 217,
    LuckTop = MoraleTop + LineHeight,

    SpellCount = StackSpells::PanelSlots,
    LineCount = PanelNumbers::LineCount,
    SpellLeft = 5,
    SpellTop = 254,
    SpellTopAlone = 7,
    ColumnWidth = 34,
    RowHeight = 19,

    // The game's own numbers for the parts of the panel.
    MoraleLabel = 0x8A2,
    LuckIcon = 0x8A5,
    OldSpells = 0x8A7,
    NoSpells = 0x8AA,
    LowerPicture = 0xFFA,
    FirstLine = 0xFA0,
    FirstSpell = 0x1004
};

static const struct {
    const char* label;
    int top;
} g_lines[LineCount] = {
    { "eci.combat_dialog.stats.4", 131 },   // HP left:
    { "eci.combat_dialog.stats.5", 143 },   // Dead:
    { "eci.combat_dialog.stats.0", 160 },   // Stat:
    { "eci.combat_dialog.stats.1", 172 },   // Retals:
    { "eci.combat_dialog.stats.2", 184 },   // Shots:
    { "eci.combat_dialog.stats.3", 196 }    // Casts:
};

// The pictures of spellint.def at half their size, as long as a panel needs them.
class SmallSpells {
    std::vector<Bitmap16Bit*> m_pictures;
    int m_panels;

public:
    SmallSpells() : m_panels(0) {}
    void acquire();
    void release();
    // The first picture is the empty one.
    const Bitmap16Bit* get(int frame) const
    {
        return frame >= 0 && frame < static_cast<int>(m_pictures.size()) ? m_pictures[frame] : NULL;
    }
};

static SmallSpells s_smallSpells;

void SmallSpells::acquire()
{
    if (m_panels++)
        return;
    CSprite* sprite = ResourceManager::GetSprite("spellint.def");
    for (int frame = 0; frame < sprite->GetNumFrames(); ++frame)
        m_pictures.push_back(smallFrame(*sprite, frame, sprite->GetWidth() / 2, sprite->GetHeight() / 2));
    ResourceManager::Dispose(sprite);
}

void SmallSpells::release()
{
    if (--m_panels)
        return;
    for (int i = 0; i < m_pictures.size(); ++i)
        delete m_pictures[i];
    m_pictures.clear();
}

class SmallSpell : public border {
public:
    int frame;
    SmallSpell(int x, int y, int id)
        : border(x, y, ACTIVE_SPELL_ICON_WIDTH / 2, ACTIVE_SPELL_ICON_HEIGHT / 2, id, widget::BITMAP_BORDER),
          frame(ACTIVE_SPELL_EMPTY_FRAME) {}
    virtual void Draw() const
    {
        if (const Bitmap16Bit* picture = s_smallSpells.get(frame))
            picture->Draw(0, 0, width, height, gpWindowManager->screenBitmap, parentWindow->x + x,
                          parentWindow->y + y, false);
    }
};

// The lower part of CCrPop.pcx once more, in colors of its own.
class LowerPanel : public border {
    Bitmap816* m_source;
    Bitmap816 m_picture;

public:
    LowerPanel(Bitmap816* source)
        : border(0, LowerTop, source->GetWidth(), source->GetHeight() - LowerFirstRow, LowerPicture,
                 widget::BITMAP_BORDER),
          m_source(source), m_picture(source->GetWidth(), source->GetHeight() - LowerFirstRow)
    {
        for (int row = 0; row < m_picture.GetHeight(); ++row)
            memcpy(m_picture.GetMap(0, row), source->GetMap(0, row + LowerFirstRow), m_picture.GetWidth());
    }
    virtual ~LowerPanel() { ResourceManager::Dispose(m_source); }
    void color(int player)
    {
        m_picture.GetPalette() = m_source->GetPalette();
        m_picture.GetPalette24() = m_source->GetPalette24();
        if (unsigned(player) < kNumPlayers) {
            ::SetPlayerPaletteColors(m_picture.GetPalette().Palette, player);
            ::SetPlayerPaletteColors(m_picture.GetPalette24(), player);
        }
    }
    virtual void Draw() const
    {
        m_picture.Draw(0, 0, width, height, gpWindowManager->screenBitmap, parentWindow->x + x,
                       parentWindow->y + y, true);
    }
};

struct PanelParts {
    LowerPanel* lower;
    textWidget* values[LineCount];
    SmallSpell* spells[SpellCount];
    textWidget* rounds[SpellCount];
    // The game's three pictures and its line "No spells" are not shown.
    std::vector<widget*> replaced;
};

static bool panelExtended()
{
    return plugins() && settings().battlePanel;
}

int panelTop(int y, bool numbers)
{
    return numbers && panelExtended() ? max(0, y - Higher) : y;
}

int panelHeight(int height, bool numbers)
{
    return numbers && panelExtended() ? height + Taller : height;
}

static textWidget* smallText(int x, int y, int w, const char* text, int id, unsigned justify)
{
    return new textWidget(x, y, w, LineHeight, text, "tiny.fnt", font::WHITE, id, justify | font::VERT_CENTER_JUSTIFIED);
}

PanelParts* extendPanel(std::vector<widget*>& widgets, bool numbers)
{
    if (!panelExtended())
        return NULL;
    PanelParts* parts = new PanelParts;
    memset(parts->values, 0, sizeof(parts->values));
    parts->lower = NULL;
    int i;
    for (i = 0; i < widgets.size(); ++i) {
        widget* one = widgets[i];
        if (one->id >= OldSpells && one->id <= NoSpells)
            parts->replaced.push_back(one);
        else if (numbers && one->id >= MoraleLabel && one->id <= LuckIcon)
            one->y = one->id < MoraleLabel + 2 ? MoraleTop : LuckTop;
    }
    if (numbers) {
        parts->lower = new LowerPanel(ResourceManager::GetBitmap816("CCrPop.pcx"));
        widgets.insert(widgets.begin() + 1, parts->lower);
        for (i = 0; i < LineCount; ++i) {
            widgets.push_back(smallText(LabelLeft, g_lines[i].top, LabelWidth, modText(g_lines[i].label), FirstLine + 2 * i,
                                        font::LEFT_JUSTIFIED));
            parts->values[i] = smallText(LabelLeft, g_lines[i].top, ValueWidth, "", FirstLine + 2 * i + 1,
                                         font::RIGHT_JUSTIFIED);
            widgets.push_back(parts->values[i]);
        }
    }
    s_smallSpells.acquire();
    for (i = 0; i < SpellCount; ++i) {
        const int left = i % 2 * ColumnWidth;
        const int top = (numbers ? SpellTop : SpellTopAlone) + i / 2 * RowHeight;
        parts->spells[i] = new SmallSpell(left + SpellLeft, top, FirstSpell + 2 * i);
        parts->rounds[i] = smallText(left + 15, top + 8, 24, "", FirstSpell + 2 * i + 1, font::RIGHT_JUSTIFIED);
        widgets.push_back(parts->spells[i]);
        widgets.push_back(parts->rounds[i]);
    }
    return parts;
}

void releasePanel(PanelParts* parts)
{
    if (!parts)
        return;
    s_smallSpells.release();
    delete parts;
}

static std::string number(int value)
{
    char text[16];
    sprintf(text, "%d", value);
    return text;
}

static const char* stateText(const army& stack)
{
    if (stack.Is(creatureWaiting))
        return modText("eci.combat_dialog.wait");
    if (stack.Is(creatureDefending))
        return modText("eci.combat_dialog.def");
    return modText(stack.Is(creatureDone) ? "eci.combat_dialog.done" : "eci.combat_dialog.active");
}

static void fillNumbers(PanelParts& parts, const army& stack, const hero* owner)
{
    int player = owner ? owner->playerOwner : NO_PLAYER;
    if (unsigned(player) >= kNumPlayers && gpCombatManager && unsigned(stack.group) < combatManager::NUM_SIDES)
        player = gpCombatManager->iPlayer[stack.group];
    if (unsigned(player) >= kNumPlayers && gpGame)
        player = gpGame->GetLocalPlayerGamePos();
    parts.lower->color(player);

    const PanelNumbers lines(stack);
    for (int i = 0; i < LineCount; ++i)
        parts.values[i]->SetText(lines.text[i].c_str());
}

// MonPreview::UpdateExtendedPanel (0x10004380). Retaliations over 200 read "99+".
PanelNumbers::PanelNumbers(const army& stack)
{
    text[HealthLeft] = number(stack.numTroops < 1 ? 0 : max(0, stack.sMonInfo.hitPoints - stack.residualDamage));
    text[Dead] = number(max(0, stack.origNumTroops - stack.numTroops));
    text[State] = stateText(stack);
    text[Retaliations] = stack.retaliationCount > 200 ? "99+" : number(stack.retaliationCount);
    text[Shots] = stack.Is(creatureShootingArmy) ? number(stack.sMonInfo.numShots) : "-";
    text[Casts] = number(stack.sMonInfo.m_numSpells);
}

// UpdateSpellSlots (0x100045C0) wants positive durations. AddSpellEffects
// (0x10005E80) and the full list (0x10007CA0) take any nonzero value.
StackSpells::StackSpells(const army& stack, View view) : count(0)
{
    if (view == Panel) {
        for (int i = kNumSpellsAndCreatureEffects - 1; i >= 0 && count < PanelSlots; --i)
            if (stack.get_spell_time(SpellID(i)) > 0)
                spells[count++] = SpellID(i);
    } else {
        for (int i = 0; i < kNumSpellsAndCreatureEffects; ++i)
            if (stack.get_spell_time(SpellID(i)))
                spells[count++] = SpellID(i);
    }
}

// The spells that last until something happens have no number of rounds.
static const char* endOf(int spell)
{
    switch (spell) {
    case eSpellDisruptiveRay:
        return (*GameText)[GENERAL_TEXT_ARMY_SPELL_DISRUPTING_RAY];
    case eSpellBerserk:
        return (*GameText)[GENERAL_TEXT_ARMY_SPELL_BERSERK];
    case eSpellBind:
        return (*GameText)[GENERAL_TEXT_ARMY_SPELL_BIND];
    }
    return NULL;
}

std::string describeSpell(widget& item, const army& stack, int spell)
{
    const TSpellTraits& traits = akSpellTraits[spell];
    const int left = stack.get_spell_time(SpellID(spell));
    std::string hint;
    std::string rounds;
    if (const char* end = endOf(spell)) {
        hint = format_string((*GameText)[GENERAL_TEXT_ARMY_SPELL_UNTIL_FORMAT], traits.m_name, end);
    } else {
        hint = format_string((*GameText)[GENERAL_TEXT_ARMY_SPELL_ROUNDS_FORMAT], traits.m_name, left);
        rounds = format_string("x%d", left);
    }
    // Original bug: the right button describes the spell as a hero without its
    // skill casts it, whatever mastery it was cast with.
    const int mastery = originalRepairs()
        ? max(int(eMasteryNone), min(int(kNumMasteries), int(stack.get_spell_level(SpellID(spell)))))
        : int(eMasteryNone);
    const char* text = traits.m_description[mastery];
    item.set_help_text(hint.c_str(), text && *text ? text : traits.m_name, true);
    return rounds;
}

// MonPreview::UpdateSpellSlots (0x10004677, 0x10004894) changes both status
// bits when a timed spell replaces an empty or indefinite slot and vice versa.
void setSpellRounds(textWidget& label, const widget& icon, const std::string& rounds)
{
    label.SetText(rounds.c_str());
    if (rounds.empty()) {
        label.hide();
    } else {
        label.set_help_text(icon.get_help_text(), icon.get_rclick_text(), true);
        label.show();
    }
}

static void fillSpell(SmallSpell& picture, textWidget& rounds, const army& stack, int spell)
{
    if (spell < 0 || !s_smallSpells.get(spell + ACTIVE_SPELL_FIRST_FRAME)) {
        picture.frame = ACTIVE_SPELL_EMPTY_FRAME;
        picture.set_help_text("", "", true);
        setSpellRounds(rounds, picture, "");
        return;
    }
    picture.frame = spell + ACTIVE_SPELL_FIRST_FRAME;
    setSpellRounds(rounds, picture, describeSpell(picture, stack, spell));
}

// The spells with the highest numbers come first. There is no place for a thirteenth.
static void fillSpells(PanelParts& parts, const army& stack)
{
    const StackSpells chosen(stack, StackSpells::Panel);
    for (int slot = 0; slot < SpellCount; ++slot)
        fillSpell(*parts.spells[slot], *parts.rounds[slot], stack,
                  slot < chosen.count ? chosen.spells[slot] : eSpellNone);
}

void fillPanel(PanelParts* parts, const army& stack, const hero* owner)
{
    if (!parts)
        return;
    if (parts->lower)
        fillNumbers(*parts, stack, owner);
    fillSpells(*parts, stack);
}

void showPanel(PanelParts* parts)
{
    if (!parts)
        return;
    for (int i = 0; i < parts->replaced.size(); ++i)
        parts->replaced[i]->status &= ~(widget::WIDGET_ACTIVE | widget::WIDGET_DRAWN);
}

}
