#include "va.h"

#include <algorithm>
#include <string.h>
#include <vector>

#include "spellbookwindow.h"

#include "armygrp.h"
#include "border.h"
#include "game.h"
#include "hero.h"
#include "iconwdgt.h"
#include "inputmgr.h"
#include "kb.h"
#include "mousemgr.h"
#include "prefs.h"
#include "resourcemanager.h"
#include "smackmgr.h"
#include "soundmgr.h"
#include "terrain.h"
#include "text.h"
#include "textresource.h"
#include "textwdgt.h"
#include "widget.h"
#include "winmgr.h"

// Source-private active-window slot. Retail's constructor stores `this` at
// 0x59be77 and the destructor clears the same address before widget teardown.
// Name fits retail's .bss order; no native spelling.
DATA(0x006a34ec) static TSpellbookWindow* g_spellbook;

// Complete retains the DC static member and initializes it to the same
// sentinel used for every empty SpellMap slot.
DATA(0x00684b40) int TSpellbookWindow::LastPage = -1;
DATA(0x00684b44) TSpellbookWindow::TSpellContext
    TSpellbookWindow::LastContext = TSpellbookWindow::eContextInvalid;
// The hero of the last spellbook instance: the constructor resets the
// remembered view when the spellbook changes heroes. Defined here, between
// LastContext and the hover cache, in retail's .data order.
DATA(0x00684b48) THeroID TSpellbookWindow::LastHero = eHeroNone;

// Complete places the current school in zero-fill storage immediately
// before get_level_string's five-pointer table.  The handler and constructor
// both retain it across spellbook instances. Defined with a zero: retail lays
// it out behind the walk-ordered .bss, ahead of get_level_string's table
// (docs/vc6/data-layout.md); Dreamcast keeps it in .data.
DATA(0x006a34f4) TSpellSchool TSpellbookWindow::LastSchool = const_invalid_school;

VA(0x0059ba80, 0x1D)
DC_ADDRESS(0x14bc58, 0x28)
MAC_ADDRESS(0x18ad78, 0x2c)
OD_ADDRESS(0x694ce0, 0x38)
DC_LOC(69, 5)
void TSpellbookWindow::Reset()
{
    LastPage = -1;
    LastSchool = const_invalid_school;
    LastContext = eContextInvalid;
    LastHero = eHeroNone;
}

DC_ADDRESS(0x14d3a4, 0x28)
DC_LOC(82, 12)
inline int TSpellbookWindow::GetPositionFromSchool(unsigned school_mask)
{
    if (school_mask == eSchoolAll)
        return kNumSpellSchools;
    for (int position = 0; position < kNumSpellSchools; ++position) {
        if ((1 << position) & school_mask)
            return position;
    }
    return 0;
}

// Dreamcast retains both calls from DisplayNewSchool.
DC_ADDRESS(0x14d3cc, 0x12)
DC_LOC(103, 3)
inline TSpellSchool TSpellbookWindow::GetSchoolFromPosition(int j)
{
    return j < kNumSpellSchools ? (TSpellSchool)(1 << j)
                                 : eSchoolAll;
}

// Dreamcast retains this source-private helper out of line, as does Mac;
// inlined in get_spell_description.
DC_ADDRESS(0x14bc80, 0x74)
MAC_ADDRESS(0x18ada4, 0xec)
DC_LOC(115, 5)
static const char* get_level_string(SpellID spell)
{
    // Retail: construction guard 0x6a34dc and the five label pointers at
    // 0x6a34f8 (stored by the inlined copies in get_spell_description and
    // GotoPage, indexed by get_spell_description).
    DATA_COMPGEN_GUARD(0x006a34dc, levelStringsGuard, level_strings)
    DATA(0x006a34f8)
    static const char* level_strings[] = {
        (*GameText)[GENERAL_TEXT_SPELL_LEVEL_ONE_LABEL],
        (*GameText)[GENERAL_TEXT_SPELL_LEVEL_TWO_LABEL],
        (*GameText)[GENERAL_TEXT_SPELL_LEVEL_THREE_LABEL],
        (*GameText)[GENERAL_TEXT_SPELL_LEVEL_FOUR_LABEL],
        (*GameText)[GENERAL_TEXT_SPELL_LEVEL_FIVE_LABEL]
    };
    // DC117 initializes the five labels; DC119 reads the level, subtracts
    // one and indexes this table.
    return level_strings[akSpellTraits[spell].m_level - 1];
}

// The ordinary get_level_string helper takes the bound lookup index.
VA(0x0059baa0, 0x341)
DC_ADDRESS(0x14bcf4, 0x194)
MAC_ADDRESS(0x18ae90, 0x21c)  // retail widens DC's magic-plains byte to the Complete magic-terrain field at +0x6c;
OD_ADDRESS(0x694d30, 0x1ec)
DC_LOC(128, 41)
std::string TSpellbookWindow::get_spell_description(
    int spell, const hero* current_hero, bool rollover)
{
    const TSpellTraits* traits = &akSpellTraits[spell];
    std::string result;
    int mastery = 0;
    if (current_hero)
        mastery = current_hero->get_spell_level(
            SpellID(spell), m_magicTerrain);
    result = traits->m_description[mastery];

    if (rollover) {
        for (unsigned int i = 0; i < result.size(); ++i) {
            if (result[i] == '\n') {
                result = result.substr(0, i);
                break;
            }
        }
        result += " (";
        result += get_level_string(SpellID(spell));
        result += ")";
    } else if (current_hero && (traits->m_flags & SPELL_FLAG_DAMAGE)) {
        int power = current_hero->GetPrimarySkill(ePriSkillPower);
        int damage = traits->m_power_factor * power + traits->m_mastery_bonus[mastery];
        damage = const_cast<hero*>(current_hero)->modify_spell_damage(
            SpellID(spell), damage, NULL);
        sprintf(gText, (*GameText)[GENERAL_TEXT_SPELL_DAMAGE_DESCRIPTION_FORMAT], damage);
        result += gText;
    }
    return result;
}

VA(0x0059bdf0, 0xAC9)
DC_ADDRESS(0x14be88, 0x9dc)
MAC_ADDRESS(0x18b0ac, 0x1424)  // anchor-bracket: immediately precedes scalar-del-dtor 0x59c8c0; EH, ret 0x10 = 4 args; spelback.pcx setup;
DC_LOC(180, 286)
TSpellbookWindow::TSpellbookWindow(const hero& h, const armyGroup* g, TSpellbookWindow::TSpellContext context, int magicTerrain)
    : CAdvPopup(90, 2, 620, 595,
                SAVEBACK | DROP_SHADOW),
      AllowedContext(context),
      Hero(h),
      EnemyGroup(g),
      m_magicTerrain(magicTerrain)
{
    if (Hero.id != LastHero) {
        LastPage = -1;
        LastSchool = const_invalid_school;
        LastContext = eContextInvalid;
        LastHero = Hero.id;
    }
    g_spellbook = this;

    Widgets.reserve(51);

    bitmapBorder* const background = new bitmapBorder(
        0, 0, 620, 595, BACKGROUND_ID,
        DATA_COMPGEN(0x00684bcc, spellbookBackground, "Spelback.pcx"),
        0x800);
    if (h.playerOwner >= 0)
        background->SetPlayerPaletteColors(h.playerOwner);
    else
        background->SetPlayerPaletteColors(gpGame->GetLocalPlayerGamePos());
    Widgets.push_back(background);

    // Each block of the page grid sets the cell box, the spacing and the
    // row and column counts, as SoD 3.1 /Od (0x695080) does before every
    // pair of loops.
    int row;
    int id;
    int numRows;
    int numColumns;
    int xSpacing;
    int ySpacing;
    int left;
    int top;
    int cellWidth;
    int cellHeight;

    int spell_level_widgets_index = Widgets.size();
    left = 117;
    top = 89;
    cellWidth = 78;
    cellHeight = 65;
    xSpacing = 86;
    ySpacing = 96;
    numRows = 3;
    numColumns = 2;
    id = SPELL_LEVEL_0_ID;
    for (row = 0; row < numRows; ++row) {
        for (int column = 0; column < numColumns; ++column) {
            Widgets.push_back(new iconWidget(
                    left + column * xSpacing, top + row * ySpacing,
                    cellWidth, cellHeight, id++, NULL,
                    0, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));
        }
    }
    left = 333;
    top = 89;
    cellWidth = 78;
    cellHeight = 65;
    xSpacing = 86;
    ySpacing = 96;
    numRows = 3;
    numColumns = 2;
    id = SPELL_LEVEL_6_ID;
    for (row = 0; row < numRows; ++row) {
        for (int column = 0; column < numColumns; ++column) {
            Widgets.push_back(new iconWidget(
                    left + column * xSpacing, top + row * ySpacing,
                    cellWidth, cellHeight, id++, NULL,
                    0, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));
        }
    }

    int spell_icon_widgets_index = Widgets.size();
    left = 117;
    top = 89;
    cellWidth = 78;
    cellHeight = 65;
    xSpacing = 86;
    ySpacing = 96;
    numRows = 3;
    numColumns = 2;
    id = SPELL_0_ID;
    for (row = 0; row < numRows; ++row) {
        for (int column = 0; column < numColumns; ++column) {
            Widgets.push_back(new iconWidget(
                    left + column * xSpacing, top + row * ySpacing,
                    cellWidth, cellHeight, id++, DATA_COMPGEN(0x00660208, m_spellIcons, "spells.def"),
                    0, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));
        }
    }
    left = 333;
    top = 89;
    cellWidth = 78;
    cellHeight = 65;
    xSpacing = 86;
    ySpacing = 96;
    numRows = 3;
    numColumns = 2;
    id = SPELL_6_ID;
    for (row = 0; row < numRows; ++row) {
        for (int column = 0; column < numColumns; ++column) {
            Widgets.push_back(new iconWidget(
                    left + column * xSpacing, top + row * ySpacing,
                    cellWidth, cellHeight, id++, DATA_COMPGEN(0x00660208, m_spellIcons, "spells.def"),
                    0, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));
        }
    }

    left = 113;
    top = 154;
    cellWidth = 86;
    cellHeight = 36;
    xSpacing = 86;
    ySpacing = 96;
    numRows = 3;
    numColumns = 2;
    int spell_name_widgets_index = Widgets.size();
    id = SPELL_0_NAME_ID;
    for (row = 0; row < numRows; ++row) {
        for (int column = 0; column < numColumns; ++column) {
            Widgets.push_back(new textWidget(
                    left + column * xSpacing, top + row * ySpacing,
                    cellWidth, cellHeight, NULL,
                    DATA_COMPGEN(0x00660cb4, spellbookTinyFont, "tiny.fnt"),
                    font::PRIMARY, id++, font::CENTER_JUSTIFIED, 0, 8));
        }
    }
    left = 329;
    top = 154;
    cellWidth = 86;
    cellHeight = 36;
    xSpacing = 86;
    ySpacing = 96;
    numRows = 3;
    numColumns = 2;
    id = SPELL_6_NAME_ID;
    for (row = 0; row < numRows; ++row) {
        for (int column = 0; column < numColumns; ++column) {
            Widgets.push_back(new textWidget(
                    left + column * xSpacing, top + row * ySpacing,
                    cellWidth, cellHeight, NULL,
                    DATA_COMPGEN(0x00660cb4, spellbookTinyFont, "tiny.fnt"),
                    font::PRIMARY, id++, font::CENTER_JUSTIFIED, 0, 8));
        }
    }

    HeadingWidget = new iconWidget(
        117, 74, 160, 96, SCHOOL_HEADING_ID,
        DATA_COMPGEN(0x00684bc0, spellbookSchools, "schools.def"),
        0, 0, false, 0,
        iconWidget::ICON_STYLE_PLAIN);
    Widgets.push_back(HeadingWidget);

    SchoolTabsWidget = new iconWidget(
        524, 88, 83, 294, SCHOOL_TABS_ID,
        DATA_COMPGEN(0x00684bb4, spellbookTabs, "SpelTab.def"),
        0, 0, false, 0,
        iconWidget::ICON_STYLE_PLAIN);
    Widgets.push_back(SchoolTabsWidget);

    Widgets.push_back(new border(523, 87, 83, 43, AIR_SCHOOL_ID, 1));
    Widgets.push_back(new border(523, 205, 83, 43, FIRE_SCHOOL_ID, 1));
    Widgets.push_back(new border(523, 268, 83, 43, WATER_SCHOOL_ID, 1));
    Widgets.push_back(new border(523, 145, 83, 43, EARTH_SCHOOL_ID, 1));
    Widgets.push_back(new border(523, 329, 83, 43, ALL_SCHOOL_ID, 1));

    PreviousPageWidget = new bitmapBorder(
        97, 77, 33, 39, PREVIOUS_PAGE_ID,
        DATA_COMPGEN(0x00684ba4, spellbookPreviousPage, "SpelTrnL.pcx"),
        0x800);
    Widgets.push_back(PreviousPageWidget);

    NextPageWidget = new bitmapBorder(
        487, 74, 29, 32, NEXT_PAGE_ID,
        DATA_COMPGEN(0x00684b94, spellbookNextPage, "SpelTrnR.pcx"),
        0x800);
    Widgets.push_back(NextPageWidget);

    Widgets.push_back(new border(
        219, 404, 37, 47, COMBAT_SPELLS_ID, 1));
    Widgets.push_back(new border(
        353, 405, 35, 41, ADVENTURE_SPELLS_ID, 1));

    sprintf(gText,
        DATA_COMPGEN(0x00660a1c, spellbookDecimalFormat, "%d"),
        Hero.mana);
    Widgets.push_back(new textWidget(
        417, 405, 36, 45, gText,
        DATA_COMPGEN(0x0065f2f8, spellbookSmallFont, "smalfont.fnt"),
        font::HEADING,
        SPELL_POINTS_ID,
        font::CENTER_JUSTIFIED | font::VERT_CENTER_JUSTIFIED, 0, 8));

    Widgets.push_back(new border(
        478, 407, 35, 42, DIALOG_RETURN_CANCEL, 1));

    RolloverWidget = new bitmapBackedTextWidget(
        8, 569, 605, 19,
        NULL,
        DATA_COMPGEN(0x0065f2f8, spellbookSmallFont, "smalfont.fnt"),
        DATA_COMPGEN(0x00684b84, spellbookRollover, "spelroll.pcx"),
        font::PRIMARY, ROLLOVER_ID, font::CENTER_JUSTIFIED, 8);
    Widgets.push_back(RolloverWidget);

    SpellLevelWidgets = static_cast<iconWidget**>(static_cast<void*>(
        &Widgets[spell_level_widgets_index]));
    SpellIconWidgets = static_cast<iconWidget**>(static_cast<void*>(
        &Widgets[spell_icon_widgets_index]));
    SpellNameWidgets = static_cast<textWidget**>(static_cast<void*>(
        &Widgets[spell_name_widgets_index]));

    for (widget** it = Widgets.begin(); it != Widgets.end(); ++it) {
        if (*it)
            AddWidget(*it, -1);
        else
            MemError();
    }

    if (context == eContextNeither) {
        if (LastContext != eContextInvalid) {
            SetContext(LastContext);
            SetSchool(LastSchool);
            SchoolTabsWidget->SetIconFrame(
                GetPositionFromSchool(LastSchool));
            GotoPage(LastPage);
        } else {
            SetContext(eContextAdventure);
            SetSchool(eSchoolAll);
            SchoolTabsWidget->SetIconFrame(
                GetPositionFromSchool(eSchoolAll));
            GotoPage(0);
        }
    } else if (LastContext == context) {
        SetContext(context);
        SetSchool(LastSchool);
        SchoolTabsWidget->SetIconFrame(
            GetPositionFromSchool(LastSchool));
        GotoPage(LastPage);
    } else {
        SetContext(context);
        SetSchool(eSchoolAll);
        SchoolTabsWidget->SetIconFrame(
            GetPositionFromSchool(eSchoolAll));
        GotoPage(0);
    }
}

VA_COMPGEN(0x0059c8c0, 0x21, SCALAR_DELETING_DTOR, TSpellbookWindow)

// Dinkumware's _Insertion_sort_1 over TSpellbookEntry, the tail of the sort
// that orders the open page's entries.
VA_COMPGEN(0x0059def0, 0x170, INSERTION_SORT_1, TSpellbookEntry)

VA(0x0059c8f0, 0x75)
DC_ADDRESS(0x14c864, 0x6e)
MAC_ADDRESS(0x18c4d0, 0xb4)
OD_ADDRESS(0x696870, 0xb2)
DC_LOC(474, 8)
TSpellbookWindow::~TSpellbookWindow()
{
    g_spellbook = NULL;
    for (widget** it = Widgets.begin(); it != Widgets.end(); ++it) {
        delete *it;
    }
}

VA(0x0059c970, 0x1B)
DC_ADDRESS(0x14c8d4, 0x1a)
MAC_ADDRESS(0x18c584, 0x34)
OD_ADDRESS(0x696950, 0x32)
DC_LOC(490, 6)
int TSpellbookWindow::Open(int newPriority, bool update)
{
    if (heroWindow::Open(newPriority, update))
        return 3;
    return 0;
}

VA(0x0059c990, 0x10)
DC_ADDRESS(0x14c8f0, 0x12)
MAC_ADDRESS(0x18c5b8, 0x20)
DC_LOC(510, 9)
void TSpellbookWindow::Close(bool update)
{
    heroWindow::Close(update);
}

// DC uses push_back for the available-spell entry. Complete uses
// getSpellLevel here (DC's older caller uses GetSpellSchoolLevel).
VA(0x0059c9a0, 0x691)
DC_ADDRESS(0x14c904, 0x50c)
MAC_ADDRESS(0x18c5d8, 0x5c4)
DC_LOC(526, 146)
void TSpellbookWindow::GotoPage(int page)
{
    // The game indexes the four school sprites directly.
    DATA(0x00641d94) static const char* const level_sprites[] = {
        DATA_COMPGEN(0x00684b74, spellLevelAirSprite, "SPLEVA.def"),
        DATA_COMPGEN(0x00684b68, spellLevelFireSprite, "SPLEVF.def"),
        DATA_COMPGEN(0x00684b5c, spellLevelWaterSprite, "SPLEVW.def"),
        DATA_COMPGEN(0x00684b50, spellLevelEarthSprite, "SPLEVE.def")
    };

    // DC locals: available_spells and FIRST_SLOT_AFTER_HEADING.
    const int FIRST_SLOT_AFTER_HEADING = 2;
    if (page < 0)
        return;

    std::vector<TSpellbookEntry> available_spells;
    available_spells.reserve(kNumSpells);

    for (int spell = 0; spell < kNumSpells; ++spell) {
        if (Hero.SpellIsAvailable(spell)
            && (akSpellTraits[spell].m_school & School)
            && (akSpellTraits[spell].m_flags & ContextMask)) {
            TSpellSchool highestSchool =
                Hero.GetHighestSchool(akSpellTraits[spell].m_school);
            TSpellSchool school = School == eSchoolAll ? highestSchool : School;
            TSkillMastery mastery = Hero.get_spell_level(
                SpellID(spell), m_magicTerrain);
            available_spells.push_back(TSpellbookEntry(SpellID(spell), school, mastery));
        }
    }

    std::sort(available_spells.begin(), available_spells.end());

    unsigned spellIndex = page * SPELLS_PER_PAGE;
    if (page > 0 && School != eSchoolAll)
        spellIndex -= FIRST_SLOT_AFTER_HEADING;

    int widgetIndex;
    if (page == 0 && School != eSchoolAll) {
        HeadingWidget->status |= widget::WIDGET_ACTIVE | widget::WIDGET_DRAWN;
        HeadingWidget->SetIconFrame(GetPositionFromSchool(School));

        SpellLevelWidgets[0]->status &=
            ~(widget::WIDGET_ACTIVE | widget::WIDGET_DRAWN);
        SpellIconWidgets[0]->status &=
            ~(widget::WIDGET_ACTIVE | widget::WIDGET_DRAWN);
        SpellNameWidgets[0]->SetText(
            DATA_COMPGEN(0x00691210, adventureRolloverEmptyText, ""));
        SpellMap[0] = eSpellNone;

        SpellLevelWidgets[1]->status &=
            ~(widget::WIDGET_ACTIVE | widget::WIDGET_DRAWN);
        SpellIconWidgets[1]->status &=
            ~(widget::WIDGET_ACTIVE | widget::WIDGET_DRAWN);
        SpellNameWidgets[1]->SetText(
            DATA_COMPGEN(0x00691210, adventureRolloverEmptyText, ""));
        SpellMap[1] = eSpellNone;
        widgetIndex = FIRST_SLOT_AFTER_HEADING;
    } else {
        HeadingWidget->status &=
            ~(widget::WIDGET_ACTIVE | widget::WIDGET_DRAWN);
        widgetIndex = 0;
    }

    while (widgetIndex < SPELLS_PER_PAGE) {
        if (spellIndex >= available_spells.size())
            break;
        const TSpellbookEntry& entry = available_spells[spellIndex];
        SpellID displaySpell = entry.Id;
        SpellLevelWidgets[widgetIndex]->status |=
            widget::WIDGET_ACTIVE | widget::WIDGET_DRAWN;
        SpellLevelWidgets[widgetIndex]->SetSprite(
            level_sprites[GetPositionFromSchool(entry.School)]);
        SpellLevelWidgets[widgetIndex]->SetIconFrame(entry.Mastery);

        SpellIconWidgets[widgetIndex]->status |=
            widget::WIDGET_ACTIVE | widget::WIDGET_DRAWN;
        SpellIconWidgets[widgetIndex]->SetIconFrame(displaySpell);

        // The three abbreviated mastery labels belong to text.cpp.
        if (entry.Mastery > 0) {
            sprintf(gText,
                    DATA_COMPGEN(0x00684bec, spellInfoWithMastery,
                                 "{%s}\n%s/%s\n%s: %d"),
                    akSpellTraits[displaySpell].m_name,
                    get_level_string(displaySpell),
                    gAbbSecondarySkillLevels[entry.Mastery - 1],
                    (*GameText)[GENERAL_TEXT_SPELL_POINTS_LABEL],
                    Hero.GetManaCost(
                        displaySpell, EnemyGroup, m_magicTerrain));
        } else {
            sprintf(gText,
                    DATA_COMPGEN(0x00684bdc, spellInfoWithoutMastery,
                                 "{%s}\n%s\n%s: %d"),
                    akSpellTraits[displaySpell].m_name,
                    get_level_string(displaySpell), (*GameText)[GENERAL_TEXT_SPELL_POINTS_LABEL],
                    Hero.GetManaCost(
                        displaySpell, EnemyGroup, m_magicTerrain));
        }
        SpellNameWidgets[widgetIndex]->SetText(gText);

        if (Hero.GetManaCost(
                displaySpell, EnemyGroup, m_magicTerrain) <= Hero.mana)
            SpellNameWidgets[widgetIndex]->status &= ~widget::WIDGET_DIMMED;
        else
            SpellNameWidgets[widgetIndex]->status |= widget::WIDGET_DIMMED;

        SpellMap[widgetIndex] = displaySpell;
        ++widgetIndex;
        ++spellIndex;
    }

    while (widgetIndex < SPELLS_PER_PAGE) {
        SpellLevelWidgets[widgetIndex]->status &=
            ~(widget::WIDGET_ACTIVE | widget::WIDGET_DRAWN);
        SpellIconWidgets[widgetIndex]->status &=
            ~(widget::WIDGET_ACTIVE | widget::WIDGET_DRAWN);
        SpellNameWidgets[widgetIndex]->SetText(
            DATA_COMPGEN(0x00691210, adventureRolloverEmptyText, ""));
        SpellMap[widgetIndex] = eSpellNone;
        ++widgetIndex;
    }

    Page = page;
    LastPage = page;

    if (page > 0)
        PreviousPageWidget->status |=
            widget::WIDGET_ACTIVE | widget::WIDGET_DRAWN;
    else
        PreviousPageWidget->status &=
            ~(widget::WIDGET_ACTIVE | widget::WIDGET_DRAWN);

    if (spellIndex < available_spells.size())
        NextPageWidget->status |=
            widget::WIDGET_ACTIVE | widget::WIDGET_DRAWN;
    else
        NextPageWidget->status &=
            ~(widget::WIDGET_ACTIVE | widget::WIDGET_DRAWN);
}

DC_ADDRESS(0x14ce10, 0x58)
MAC_ADDRESS(0x18cc00, 0xec)
DC_LOC(680, 14)
void TSpellbookWindow::DisplayNewSchool(int position)
{
    if (GetSchool() != GetSchoolFromPosition(position)) {
        if (gConfig.AnimateSpellBook)
            VideoPlay(VIDEO_ID_PAGE_TURN_RIGHT, x + 13, y + 14, -1, -1);
        SetSchool(GetSchoolFromPosition(position));
        GotoPage(0);
        SchoolTabsWidget->SetIconFrame(position);
        DrawWindow(true, heroWindow::MIN_WIDGET_ID, heroWindow::MAX_WIDGET_ID);
    }
}

DC_ADDRESS(0x14ce68, 0x64)
MAC_ADDRESS(0x18ccec, 0xcc)
DC_LOC(702, 42)
int TSpellbookWindow::convertID2HelpID(int id) const
{
    if (id < 0)
        return -1;
    int helpID;
    switch (id) {
    case PREVIOUS_PAGE_ID: helpID = 0; break;
    case NEXT_PAGE_ID: helpID = 1; break;
    case ADVENTURE_SPELLS_ID: helpID = 2; break;
    case COMBAT_SPELLS_ID: helpID = 3; break;
    case AIR_SCHOOL_ID: helpID = 4; break;
    case FIRE_SCHOOL_ID: helpID = 5; break;
    case WATER_SCHOOL_ID: helpID = 6; break;
    case EARTH_SCHOOL_ID: helpID = 7; break;
    case ALL_SCHOOL_ID: helpID = 8; break;
    case SPELL_POINTS_ID: helpID = 9; break;
    case DIALOG_RETURN_CANCEL: helpID = 10; break;
    default: helpID = -1;
    }
    return helpID;
}

// The widget dispatch (spells, schools, combat, adventure, previous, next,
// cancel), real exit flag, mana-ok SpellMap re-subscript, and rollover
// cache guard. dialogReturn is stored after the id, and a rollover cache
// hit does not return early. DC redraws the whole book on mouse movement
// when gpCombatManager+52 equals 1; Complete instead enters the cached
// rollover path, drawing only widget 249 and updating its rectangle.
VA(0x0059d040, 0xBA0)
DC_ADDRESS(0x14cecc, 0x3c2)
MAC_ADDRESS(0x18cdb8, 0xaa0)  // anchor-callee: calls GotoPage/get_spell_description/GetManaCost/SetIconFrame, msg jump-table, ret 4; absorbs inlined DisplayNewSchool+convertID2HelpID;
DC_LOC(755, 279)
int TSpellbookWindow::WindowHandler(message& msg)
{
    DATA(0x00641da4) static const int tab_map[] = {0, 2, 3, 1, 4};

    DATA(0x00641db8) static const int tab_id_offset_map[] = {0, 3, 1, 2, 4};

    int handled = CAdvPopup::WindowHandler(msg);
    if (handled)
        return handled;
    bool exitFlag = false;

    PollSound();

    if (msg.qualifier & MESSAGE_MODIFIER_RIGHT) {
        if (msg.codeX == widget::WIDGET_SELECT
            || msg.codeX == widget::WIDGET_RIGHT_SELECT) {
            if (msg.codeY >= SPELL_0_ID && msg.codeY <= SPELL_11_ID) {
                int spell = SpellMap[msg.codeY - SPELL_0_ID];
                NormalDialog(get_spell_description(spell, &Hero, false).c_str(),
                             NORMAL_DIALOG_POPUP, -1, -1,
                             RES_SPELL, spell, -1, 0, -1, 0, -1, 0);
            } else {
                int helpId = convertID2HelpID(msg.codeY);
                if (helpId >= 0)
                    NormalDialog(gSpellbookHelp[helpId].RightClick,
                                 NORMAL_DIALOG_POPUP, -1, -1, -1, 0, -1, 0,
                                 -1, 0, -1, 0);
            }
        }
    } else if (msg.id == MESSAGE_KEY_DOWN) {
        switch (msg.codeX) {
        case KEYCODE_KP_4: // left
            if (PreviousPageWidget->status & widget::WIDGET_ACTIVE) {
                if (gConfig.AnimateSpellBook)
                    VideoPlay(VIDEO_ID_PAGE_TURN_LEFT, x + 13, y + 14,
                              -1, -1);
                PreviousPage();
                DrawWindow(true, heroWindow::MIN_WIDGET_ID, heroWindow::MAX_WIDGET_ID);
            }
            break;

        case KEYCODE_KP_6: // right
            if (NextPageWidget->status & widget::WIDGET_ACTIVE) {
                if (gConfig.AnimateSpellBook)
                    VideoPlay(VIDEO_ID_PAGE_TURN_RIGHT, x + 13, y + 14,
                              -1, -1);
                NextPage();
                DrawWindow(true, heroWindow::MIN_WIDGET_ID, heroWindow::MAX_WIDGET_ID);
            }
            break;

        case KEYCODE_KP_8: { // up
            int tab = tab_map[GetPositionFromSchool(GetSchool())] - 1;
            if (tab < 0)
                tab = 4;
            DisplayNewSchool(tab_id_offset_map[tab]);
            break;
        }

        case KEYCODE_KP_2: { // down
            int tab = tab_map[GetPositionFromSchool(GetSchool())] + 1;
            if (tab >= 5)
                tab = 0;
            DisplayNewSchool(tab_id_offset_map[tab]);
            break;
        }

        case KEYCODE_A: // adventure spells
            if (GetContextMask() != eAdventureContextMask) {
                if (gConfig.AnimateSpellBook)
                    VideoPlay(VIDEO_ID_PAGE_TURN_RIGHT, x + 13, y + 14,
                              -1, -1);
                SetContext(eContextAdventure);
                GotoPage(0);
                DrawWindow(true, heroWindow::MIN_WIDGET_ID, heroWindow::MAX_WIDGET_ID);
            }
            break;

        case KEYCODE_C: // combat spells
            if (GetContextMask() != eCombatContextMask) {
                if (gConfig.AnimateSpellBook)
                    VideoPlay(VIDEO_ID_PAGE_TURN_LEFT, x + 13, y + 14,
                              -1, -1);
                SetContext(eContextCombat);
                GotoPage(0);
                DrawWindow(true, heroWindow::MIN_WIDGET_ID, heroWindow::MAX_WIDGET_ID);
            }
            break;

        case KEYCODE_ESCAPE:
        case KEYCODE_ENTER:
            msg.codeY = DIALOG_RETURN_CANCEL;
            exitFlag = true;
            break;
        }
    } else if (msg.id == MESSAGE_WIDGET) {
        // SoD 3.1 (replaced in Complete): the /Od body (0x6978bd) dispatches
        // msg.codeX through a one-case switch; written so, Complete's
        // rollover arms tail-merge differently (98.91%).
        if (msg.codeX == widget::WIDGET_SELECT) {
            switch (msg.codeY) {
            case SPELL_0_ID:
            case SPELL_1_ID:
            case SPELL_2_ID:
            case SPELL_3_ID:
            case SPELL_4_ID:
            case SPELL_5_ID:
            case SPELL_6_ID:
            case SPELL_7_ID:
            case SPELL_8_ID:
            case SPELL_9_ID:
            case SPELL_10_ID:
            case SPELL_11_ID: {
                int spell = SpellMap[msg.codeY - SPELL_0_ID];
                if ((AllowedContext == eContextCombat
                     && GetContextMask() == eCombatContextMask)
                    || (AllowedContext == eContextAdventure
                        && GetContextMask() == eAdventureContextMask)) {
                    int manaCost = Hero.GetManaCost(
                        spell, EnemyGroup, m_magicTerrain);
                    if (manaCost <= Hero.mana) {
                        msg.codeY = SpellMap[msg.codeY - SPELL_0_ID];
                        exitFlag = true;
                    } else {
                        sprintf(gText, (*GameText)[GENERAL_TEXT_SPELL_POINTS_INSUFFICIENT_FORMAT],
                                manaCost, Hero.mana);
                        NormalDialog(gText, NORMAL_DIALOG_DEFAULT, -1, -1, -1, 0, -1, 0,
                                     -1, 0, -1, 0);
                    }
                } else {
                    NormalDialog(
                        get_spell_description(spell, &Hero, false).c_str(),
                        NORMAL_DIALOG_DEFAULT, -1, -1, RES_SPELL, spell, -1, 0,
                        -1, 0, -1, 0);
                }
                break;
            }

            case AIR_SCHOOL_ID:
            case FIRE_SCHOOL_ID:
            case WATER_SCHOOL_ID:
            case EARTH_SCHOOL_ID:
            case ALL_SCHOOL_ID:
                DisplayNewSchool(msg.codeY - AIR_SCHOOL_ID);
                break;

            case COMBAT_SPELLS_ID:
                if (GetContextMask() != eCombatContextMask) {
                    if (gConfig.AnimateSpellBook)
                        VideoPlay(VIDEO_ID_PAGE_TURN_LEFT, x + 13, y + 14,
                                  -1, -1);
                    SetContext(eContextCombat);
                    GotoPage(0);
                    DrawWindow(true, heroWindow::MIN_WIDGET_ID, heroWindow::MAX_WIDGET_ID);
                }
                break;

            case ADVENTURE_SPELLS_ID:
                if (GetContextMask() != eAdventureContextMask) {
                    if (gConfig.AnimateSpellBook)
                        VideoPlay(VIDEO_ID_PAGE_TURN_RIGHT, x + 13, y + 14,
                                  -1, -1);
                    SetContext(eContextAdventure);
                    GotoPage(0);
                    DrawWindow(true, heroWindow::MIN_WIDGET_ID, heroWindow::MAX_WIDGET_ID);
                }
                break;

            case PREVIOUS_PAGE_ID:
                if (gConfig.AnimateSpellBook)
                    VideoPlay(VIDEO_ID_PAGE_TURN_LEFT, x + 13, y + 14,
                              -1, -1);
                PreviousPage();
                DrawWindow(true, heroWindow::MIN_WIDGET_ID, heroWindow::MAX_WIDGET_ID);
                break;

            case NEXT_PAGE_ID:
                if (gConfig.AnimateSpellBook)
                    VideoPlay(VIDEO_ID_PAGE_TURN_RIGHT, x + 13, y + 14,
                              -1, -1);
                NextPage();
                DrawWindow(true, heroWindow::MIN_WIDGET_ID, heroWindow::MAX_WIDGET_ID);
                break;

            case DIALOG_RETURN_CANCEL:
                exitFlag = true;
                break;
            }
        }
    } else if (msg.id == MESSAGE_MOUSE_MOVE) {
        DATA(0x00684b4c) static int lastHoverId = -1;
        int id = findWidget(msg.mouseX, msg.mouseY);
        if (id != lastHoverId) {
            std::string rollover;
            lastHoverId = id;
            if (id != -1) {
                gpMouseManager->SetPointer(1, mouseManager::DEFAULT_SET);
                if (id >= SPELL_0_ID && id <= SPELL_11_ID) {
                    int spell = SpellMap[id - SPELL_0_ID];
                    rollover = get_spell_description(spell, &Hero, true);
                } else {
                    int helpId = convertID2HelpID(id);
                    if (helpId >= 0)
                        rollover = gSpellbookHelp[helpId].Rollover;
                    else
                        rollover = "";
                }
            } else {
                gpMouseManager->SetPointer(0, mouseManager::DEFAULT_SET);
                rollover = "";
            }

            textWidget* rolloverWidget = RolloverWidget;
            rolloverWidget->SetText(rollover.c_str());
            DrawWindow(false, ROLLOVER_ID, ROLLOVER_ID);
            gpWindowManager->UpdateScreen(
                x + rolloverWidget->x, y + rolloverWidget->y,
                rolloverWidget->width, rolloverWidget->height);
        }
    }

    if (exitFlag) {
        msg.id = MESSAGE_WIDGET;
        gpWindowManager->dialogReturn = msg.codeY;
        msg.codeY = widget::WIDGET_END_DIALOG;
        msg.codeX = widget::WIDGET_END_DIALOG;
        return MESSAGE_DISPATCH_FORWARD;
    }
    return MESSAGE_DISPATCH_CONSUME;
}

VA(0x0059dbe0, 0x84)
DC_ADDRESS(0x14d290, 0x90)
MAC_ADDRESS(0x18d858, 0xa8)
OD_ADDRESS(0x6981f0, 0xa8)
DC_LOC(1049, 19)
bool TSpellbookWindow::TSpellbookEntry::operator<(const TSpellbookEntry& y) const
{
    const TSpellTraits* traits = &akSpellTraits[Id];
    const TSpellTraits* yTraits = &akSpellTraits[y.Id];
    if (traits->m_level < yTraits->m_level)
        return true;
    if (traits->m_level > yTraits->m_level)
        return false;
    if (School < y.School)
        return true;
    if (School > y.School)
        return false;
    return stricmp(traits->m_name, yTraits->m_name) < 0;
}

// COMDAT pairing: std::_Sort<TSpellbookEntry>.
VA_COMPGEN(0x0059dc90, 0x260, STD_SORT, tspellbookentry)

// COMDAT pairing: basic_string<char>::erase(size_t, size_t).
VA_COMPGEN(0x0041bdb0, 0x11C, BASIC_STRING_ERASE, char)
