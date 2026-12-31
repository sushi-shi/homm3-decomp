#include "era.h"
#include "era_magic.h"
#include "era_spell_hints.h"
#include "era_hooks.h"
#include "era_input.h"

#include <algorithm>
#include <string.h>
#include <vector>

#include "spellbookwindow.h"

#include "armygrp.h"
#include "border.h"
#include "canvas.h"
#include "game.h"
#include "hdoptions.h"
#include "netmsg.h"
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
#include "text_compare.h"
#include "textresource.h"
#include "textwdgt.h"
#include "widget.h"
#include "winmgr.h"
#include "screengeometry.h"

// Never read.
// The book records itself while open and clears the pointer on close.
static TSpellbookWindow* g_spellbook;

// Remember the page and school until the hero or spell context changes.
i32 TSpellbookWindow::LastPage = -1;
TSpellbookWindow::TSpellContext
    TSpellbookWindow::LastContext = TSpellbookWindow::eContextInvalid;
THeroID TSpellbookWindow::LastHero = eHeroNone;

TSpellSchool TSpellbookWindow::LastSchool = const_invalid_school;

void TSpellbookWindow::Reset()
{
    LastPage = -1;
    LastSchool = const_invalid_school;
    LastContext = eContextInvalid;
    LastHero = eHeroNone;
}

inline i32 TSpellbookWindow::GetPositionFromSchool(u32 school_mask)
{
    if (school_mask == eSchoolAll)
        return kNumSpellSchools;
    for (i32 position = 0; position < kNumSpellSchools; ++position) {
        if ((1 << position) & school_mask)
            return position;
    }
    return 0;
}

inline TSpellSchool TSpellbookWindow::GetSchoolFromPosition(i32 j)
{
    return j < kNumSpellSchools ? (TSpellSchool)(1 << j)
                                 : eSchoolAll;
}

static const char* get_level_string(SpellID spell)
{
    static const char* level_strings[MAX_SPELL_LEVEL] = {
        (*GameText)[GENERAL_TEXT_SPELL_LEVEL_ONE_LABEL],
        (*GameText)[GENERAL_TEXT_SPELL_LEVEL_TWO_LABEL],
        (*GameText)[GENERAL_TEXT_SPELL_LEVEL_THREE_LABEL],
        (*GameText)[GENERAL_TEXT_SPELL_LEVEL_FOUR_LABEL],
        (*GameText)[GENERAL_TEXT_SPELL_LEVEL_FIVE_LABEL]
    };
    return level_strings[akSpellTraits[spell].m_level - 1];
}

// A rollover shows the first line and the spell level. The full description
// includes the hero's damage bonus for a damage spell.
std::string TSpellbookWindow::get_spell_description(
    SpellID spell, const hero* current_hero, bool rollover, TSpecialTerrainType magicTerrain)
{
    const TSpellTraits* traits = &akSpellTraits[spell];
    std::string result;
    TSkillMastery mastery = eMasteryNone;
    if (current_hero)
        mastery = current_hero->get_spell_level(
            spell, magicTerrain);
    result = traits->m_description[mastery];

    if (rollover) {
        for (u32 i = 0; i < result.size(); ++i) {
            if (result[i] == '\n') {
                result = result.substr(0, i);
                break;
            }
        }
        result += " (";
        result += get_level_string(spell);
        result += ")";
    } else if (current_hero && Era::bookNote(*current_hero, spell, mastery, result)) {
        // The plugin has added its own line.
    } else if (current_hero && (traits->m_flags & SPELL_FLAG_DAMAGE)) {
        i32 power = current_hero->GetPrimarySkill(ePriSkillPower);
        i32 damage = traits->m_power_factor * power + traits->m_mastery_bonus[mastery];
        damage = current_hero->modify_spell_damage(
            spell, damage, NULL);
        // game bug fixes extended.dll (0x59BFFD) applies the specialty
        // for a first-tier target after Sorcery and any elemental orb.
        if (Era::plugins())
            damage += current_hero->GetHeroSpellBonus(spell, 0, damage);
        sprintf(gText, (*GameText)[GENERAL_TEXT_SPELL_DAMAGE_DESCRIPTION_FORMAT], damage);
        result += gText;
    }
    return current_hero ? Era::bookText(*current_hero, spell, !rollover, result) : result;
}

// Where the book's parts are, in the window. The slots of a page are
// numbered row by row, the left side first:
//
//     original book            HD book
//    +-----+ +-------+     +----------+ +----------+
//    | 0 1 | |  6  7 |     |  0  1  2 | | 12 13 14 |
//    | 2 3 | |  8  9 |     |  3  4  5 | | 15 16 17 |
//    | 4 5 | | 10 11 |     |  6  7  8 | | 18 19 20 |
//    +-----+ +-------+     |  9 10 11 | | 21 22 23 |
//                          +----------+ +----------+
//
// On the first page of one school the title covers slots 0 and 1.
struct TSpellbookWindow::TLayout {
    // The window, from the canvas origin.
    i32 x;
    i32 y;
    i32 width;
    i32 height;
    u32 type;
    const char* background;
    // The background takes the owner's colours.
    bool playerColors;
    // The page-turning video plays when the player's option asks for it.
    bool pageTurnVideo;
    // Slots on each side, their first column on each side and the step
    // between them; the name sits under the icon.
    i32 columns;
    i32 rows;
    i32 spellLeft[BOOK_SIDES];
    i32 spellTop;
    i32 nameLeft[BOOK_SIDES];
    i32 nameTop;
    i32 nameWidth;
    i32 columnStep;
    i32 rowStep;
    i32 firstLevelId;
    i32 firstSpellId;
    i32 firstNameId;
    i32 headingX, headingY;
    i32 tabsX, tabsY;
    // The school tabs' borders stand in a column at the tabs' left edge.
    i32 schoolBorderX;
    i32 previousPageX, previousPageY;
    i32 nextPageX, nextPageY;
    i32 combatSpellsX, combatSpellsY;
    i32 adventureSpellsX, adventureSpellsY;
    i32 spellPointsX, spellPointsY;
    i32 closeX, closeY;
    i32 statusX, statusY, statusWidth;
    const char* statusBackground;
};

static const TSpellbookWindow::TLayout kOriginalBook = {
    90, 2, 620, 595,              // x, y, width, height
    heroWindow::SAVEBACK | heroWindow::DROP_SHADOW,
    "Spelback.pcx", true, true,   // background, playerColors, pageTurnVideo
    2, 3,                         // columns, rows
    { 117, 333 }, 89,             // spellLeft, spellTop
    { 113, 329 }, 154, 86,        // nameLeft, nameTop, nameWidth
    86, 96,                       // columnStep, rowStep
    TSpellbookWindow::SPELL_LEVEL_0_ID, TSpellbookWindow::SPELL_0_ID,
    TSpellbookWindow::SPELL_0_NAME_ID,
    117, 74,                      // heading
    524, 88, 523,                 // tabs, schoolBorderX
    97, 77, 487, 74,              // previousPage, nextPage
    219, 404, 353, 405,           // combatSpells, adventureSpells
    417, 405, 478, 407,           // spellPoints, close
    8, 569, 605, "spelroll.pcx"   // status, statusWidth, statusBackground
};

// The HD edition's book fills the canvas. Its own picture has no room
// for the page-turning video.
static const TSpellbookWindow::TLayout kHDBook = {
    0, 0, LAYOUT_WIDTH, LAYOUT_HEIGHT,   // x, y, width, height
    heroWindow::SAVEBACK,
    "SpelBk2.pcx", false, false,  // background, playerColors, pageTurnVideo
    3, 4,                         // columns, rows
    { 107, 421 }, 52,             // spellLeft, spellTop
    { 99, 413 }, 117, 96,         // nameLeft, nameTop, nameWidth
    96, 96,                       // columnStep, rowStep
    TSpellbookWindow::HD_SPELL_LEVEL_0_ID, TSpellbookWindow::HD_SPELL_0_ID,
    TSpellbookWindow::HD_SPELL_0_NAME_ID,
    113, 34,                      // heading
    713, 88, 712,                 // tabs, schoolBorderX
    87, 40, 683, 36,              // previousPage, nextPage
    311, 463, 444, 464,           // combatSpells, adventureSpells
    540, 464, 634, 466,           // spellPoints, close
    FRAMED_SCREEN_STATUS_X, FRAMED_SCREEN_STATUS_Y, FRAMED_SCREEN_STATUS_WIDTH,
    "HD_TStat.pcx"
};

// The HD book when its pictures are in the HD data folder.
const TSpellbookWindow::TLayout& TSpellbookWindow::ChooseLayout()
{
    if (gHDOptions.active && kHDSpellBookExtensions
        && (ResourceManager::FindOverrideFile("SpelBk2.pcx")
            || ResourceManager::FindOverrideFile("SpelBk2.bmp"))
        && (ResourceManager::FindOverrideFile("HD_TStat.pcx")
            || ResourceManager::FindOverrideFile("HD_TStat.bmp")))
        return kHDBook;
    return kOriginalBook;
}

// The HD book is framed and casts its shadow when the screen has room
// for both round the canvas.
static u32 SpellbookWindowType(const TSpellbookWindow::TLayout& layout)
{
    const i32 roomForBoth = 2 * TScreenGeometry::SCREEN_FRAME_WIDTH
        + heroWindow::DropShadowXOffset + 1;
    if (&layout == &kHDBook && gScreen.width >= LAYOUT_WIDTH + roomForBoth
        && gScreen.height >= LAYOUT_HEIGHT + roomForBoth)
        return layout.type | heroWindow::FRAMED | heroWindow::DROP_SHADOW;
    return layout.type;
}

i32 TSpellbookWindow::SpellsPerPage() const
{
    return BOOK_SIDES * m_layout.columns * m_layout.rows;
}

i32 TSpellbookWindow::SpellSlot(i32 id) const
{
    if (id >= m_layout.firstSpellId && id < m_layout.firstSpellId + SpellsPerPage())
        return id - m_layout.firstSpellId;
    return NO_SPELL_SLOT;
}

bool TSpellbookWindow::AnimatesPages() const
{
    return m_layout.pageTurnVideo && gConfig.AnimateSpellBook;
}

TSpellbookWindow::TSpellbookWindow(const hero& h, const armyGroup* g, TSpellbookWindow::TSpellContext context,
                                   TSpecialTerrainType magicTerrain)
    : CAdvPopup(gScreen.originX + ChooseLayout().x, gScreen.originY + ChooseLayout().y,
                ChooseLayout().width, ChooseLayout().height,
                SpellbookWindowType(ChooseLayout())),
      m_layout(ChooseLayout()),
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
    Era::readBook(&Hero);

    Widgets.reserve(NWIDGETS + WIDGETS_PER_SLOT * (SpellsPerPage() - SPELLS_PER_PAGE));

    bitmapBorder* const background = new bitmapBorder(
        0, 0, m_layout.width, m_layout.height, BACKGROUND_ID,
        m_layout.background,
        widget::BITMAP_BORDER);
    if (m_layout.playerColors) {
        if (h.playerOwner >= 0)
            background->SetPlayerPaletteColors(h.playerOwner);
        else
            background->SetPlayerPaletteColors(gpGame->GetLocalPlayerGamePos());
    }
    Widgets.push_back(background);

    // The spell levels, the icons and the names, each for every slot.
    const i32 cellWidth = 78;
    const i32 cellHeight = 65;
    const i32 nameHeight = 36;
    i32 side;
    i32 row;
    i32 column;

    i32 spell_level_widgets_index = Widgets.size();
    i32 id = m_layout.firstLevelId;
    for (side = 0; side < BOOK_SIDES; ++side) {
        for (row = 0; row < m_layout.rows; ++row) {
            for (column = 0; column < m_layout.columns; ++column) {
                Widgets.push_back(new iconWidget(
                        m_layout.spellLeft[side] + column * m_layout.columnStep,
                        m_layout.spellTop + row * m_layout.rowStep,
                        cellWidth, cellHeight, id++, NULL));
            }
        }
    }

    i32 spell_icon_widgets_index = Widgets.size();
    id = m_layout.firstSpellId;
    for (side = 0; side < BOOK_SIDES; ++side) {
        for (row = 0; row < m_layout.rows; ++row) {
            for (column = 0; column < m_layout.columns; ++column) {
                Widgets.push_back(new iconWidget(
                        m_layout.spellLeft[side] + column * m_layout.columnStep,
                        m_layout.spellTop + row * m_layout.rowStep,
                        cellWidth, cellHeight, id++, "spells.def"));
            }
        }
    }

    i32 spell_name_widgets_index = Widgets.size();
    id = m_layout.firstNameId;
    for (side = 0; side < BOOK_SIDES; ++side) {
        for (row = 0; row < m_layout.rows; ++row) {
            for (column = 0; column < m_layout.columns; ++column) {
                Widgets.push_back(new textWidget(
                        m_layout.nameLeft[side] + column * m_layout.columnStep,
                        m_layout.nameTop + row * m_layout.rowStep,
                        m_layout.nameWidth, nameHeight, NULL,
                        "tiny.fnt",
                        font::PRIMARY, id++, font::CENTER_JUSTIFIED));
            }
        }
    }

    HeadingWidget = new iconWidget(
        m_layout.headingX, m_layout.headingY, 160, 96, SCHOOL_HEADING_ID,
        "schools.def");
    Widgets.push_back(HeadingWidget);

    const i32 tabWidth = 83;
    SchoolTabsWidget = new iconWidget(
        m_layout.tabsX, m_layout.tabsY, tabWidth, 294, SCHOOL_TABS_ID,
        "SpelTab.def");
    Widgets.push_back(SchoolTabsWidget);

    const i32 tabsLeft = m_layout.schoolBorderX;
    const i32 tabHeight = 43;
    Widgets.push_back(new border(tabsLeft, 87, tabWidth, tabHeight, AIR_SCHOOL_ID,
                                 widget::BORDER));
    Widgets.push_back(new border(tabsLeft, 205, tabWidth, tabHeight, FIRE_SCHOOL_ID,
                                 widget::BORDER));
    Widgets.push_back(new border(tabsLeft, 268, tabWidth, tabHeight, WATER_SCHOOL_ID,
                                 widget::BORDER));
    Widgets.push_back(new border(tabsLeft, 145, tabWidth, tabHeight, EARTH_SCHOOL_ID,
                                 widget::BORDER));
    Widgets.push_back(new border(tabsLeft, 329, tabWidth, tabHeight, ALL_SCHOOL_ID,
                                 widget::BORDER));

    PreviousPageWidget = new bitmapBorder(
        m_layout.previousPageX, m_layout.previousPageY, 33, 39, PREVIOUS_PAGE_ID,
        "SpelTrnL.pcx",
        widget::BITMAP_BORDER);
    Widgets.push_back(PreviousPageWidget);

    NextPageWidget = new bitmapBorder(
        m_layout.nextPageX, m_layout.nextPageY, 29, 32, NEXT_PAGE_ID,
        "SpelTrnR.pcx",
        widget::BITMAP_BORDER);
    Widgets.push_back(NextPageWidget);

    Widgets.push_back(new border(
        m_layout.combatSpellsX, m_layout.combatSpellsY, 37, 47, COMBAT_SPELLS_ID,
        widget::BORDER));
    Widgets.push_back(new border(
        m_layout.adventureSpellsX, m_layout.adventureSpellsY, 35, 41, ADVENTURE_SPELLS_ID,
        widget::BORDER));

    sprintf(gText,
        "%d",
        Hero.mana);
    Widgets.push_back(new textWidget(
        m_layout.spellPointsX, m_layout.spellPointsY, 36, 45, gText,
        "smalfont.fnt",
        font::HEADING,
        SPELL_POINTS_ID,
        font::CENTER_JUSTIFIED | font::VERT_CENTER_JUSTIFIED));

    Widgets.push_back(new border(
        m_layout.closeX, m_layout.closeY, 35, 42, DIALOG_RETURN_CANCEL, widget::BORDER));

    RolloverWidget = new bitmapBackedTextWidget(
        m_layout.statusX, m_layout.statusY, m_layout.statusWidth, 19,
        NULL,
        "smalfont.fnt",
        m_layout.statusBackground,
        font::PRIMARY, ROLLOVER_ID, font::CENTER_JUSTIFIED, widget::TEXT_WIDGET);
    Widgets.push_back(RolloverWidget);

    SpellLevelWidgets = static_cast<iconWidget**>(static_cast<void*>(
        &Widgets[spell_level_widgets_index]));
    SpellIconWidgets = static_cast<iconWidget**>(static_cast<void*>(
        &Widgets[spell_icon_widgets_index]));
    SpellNameWidgets = static_cast<textWidget**>(static_cast<void*>(
        &Widgets[spell_name_widgets_index]));

    for (std::vector<widget*>::iterator it = Widgets.begin(); it != Widgets.end(); ++it) {
        if (*it)
            AddWidget(*it, APPEND_PRIORITY);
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

TSpellbookWindow::~TSpellbookWindow()
{
    g_spellbook = NULL;
    Era::readBook(NULL);
    for (std::vector<widget*>::iterator it = Widgets.begin(); it != Widgets.end(); ++it) {
        delete *it;
    }
}

i32 TSpellbookWindow::Open(i32 newPriority, bool update)
{
    if (heroWindow::Open(newPriority, update))
        return 3;
    return 0;
}

void TSpellbookWindow::Close(bool update)
{
    heroWindow::Close(update);
}

// A spell in several schools uses the hero's best school on the All tab.
// On a single school's tab the same spell uses that school's frame.
void TSpellbookWindow::GotoPage(i32 page)
{
    static const char* const level_sprites[] = {
        "SPLEVA.def",
        "SPLEVF.def",
        "SPLEVW.def",
        "SPLEVE.def"
    };

    const i32 FIRST_SLOT_AFTER_HEADING = 2;
    if (page < 0)
        return;

    std::vector<TSpellbookEntry> available_spells;
    available_spells.reserve(kNumSpells);

    for (i32 spell = 0; spell < kNumSpells; ++spell) {
        if (Era::spellVisible(Hero,spell,ContextMask==SPELL_FLAG_ADVENTURE)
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

    u32 spellIndex = page * SpellsPerPage();
    if (page > 0 && School != eSchoolAll)
        spellIndex -= FIRST_SLOT_AFTER_HEADING;

    i32 widgetIndex;
    if (page == 0 && School != eSchoolAll) {
        HeadingWidget->status |= widget::WIDGET_ACTIVE | widget::WIDGET_DRAWN;
        HeadingWidget->SetIconFrame(GetPositionFromSchool(School));

        SpellLevelWidgets[0]->status &=
            ~(widget::WIDGET_ACTIVE | widget::WIDGET_DRAWN);
        SpellIconWidgets[0]->status &=
            ~(widget::WIDGET_ACTIVE | widget::WIDGET_DRAWN);
        SpellNameWidgets[0]->SetText(
            "");
        SpellMap[0] = eSpellNone;

        SpellLevelWidgets[1]->status &=
            ~(widget::WIDGET_ACTIVE | widget::WIDGET_DRAWN);
        SpellIconWidgets[1]->status &=
            ~(widget::WIDGET_ACTIVE | widget::WIDGET_DRAWN);
        SpellNameWidgets[1]->SetText(
            "");
        SpellMap[1] = eSpellNone;
        widgetIndex = FIRST_SLOT_AFTER_HEADING;
    } else {
        HeadingWidget->status &=
            ~(widget::WIDGET_ACTIVE | widget::WIDGET_DRAWN);
        widgetIndex = 0;
    }

    while (widgetIndex < SpellsPerPage()) {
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

        const Era::SpellQuote quote = Era::spellQuote(Hero,displaySpell,EnemyGroup,m_magicTerrain,
                                                     GetContextMask() == SPELL_FLAG_ADVENTURE);
        const i32 cost = quote.cost;
        if (entry.Mastery > eMasteryNone) {
            sprintf(gText,
                    "{%s}\n%s/%s\n%s: %d",
                    akSpellTraits[displaySpell].m_name,
                    get_level_string(displaySpell),
                    gAbbSecondarySkillLevels[entry.Mastery - 1],
                    (*GameText)[GENERAL_TEXT_SPELL_POINTS_LABEL],
                    cost);
        } else {
            sprintf(gText,
                    "{%s}\n%s\n%s: %d",
                    akSpellTraits[displaySpell].m_name,
                    get_level_string(displaySpell), (*GameText)[GENERAL_TEXT_SPELL_POINTS_LABEL],
                    cost);
        }
        SpellNameWidgets[widgetIndex]->SetText(gText);

        if (quote.affordable)
            SpellNameWidgets[widgetIndex]->status &= ~widget::WIDGET_DIMMED;
        else
            SpellNameWidgets[widgetIndex]->status |= widget::WIDGET_DIMMED;

        SpellMap[widgetIndex] = displaySpell;
        ++widgetIndex;
        ++spellIndex;
    }

    while (widgetIndex < SpellsPerPage()) {
        SpellLevelWidgets[widgetIndex]->status &=
            ~(widget::WIDGET_ACTIVE | widget::WIDGET_DRAWN);
        SpellIconWidgets[widgetIndex]->status &=
            ~(widget::WIDGET_ACTIVE | widget::WIDGET_DRAWN);
        SpellNameWidgets[widgetIndex]->SetText(
            "");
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

void TSpellbookWindow::DisplayNewSchool(i32 position)
{
    if (GetSchool() != GetSchoolFromPosition(position)) {
        if (AnimatesPages())
            VideoPlay(VIDEO_ID_PAGE_TURN_RIGHT, x + 13, y + 14);
        SetSchool(GetSchoolFromPosition(position));
        GotoPage(0);
        SchoolTabsWidget->SetIconFrame(position);
        DrawWindow(true);
    }
}

i32 TSpellbookWindow::convertID2HelpID(i32 id) const
{
    if (id < 0)
        return -1;
    enum ESpellbookHelp {
        SPELLBOOK_HELP_PREVIOUS_PAGE,
        SPELLBOOK_HELP_NEXT_PAGE,
        SPELLBOOK_HELP_ADVENTURE_SPELLS,
        SPELLBOOK_HELP_COMBAT_SPELLS,
        SPELLBOOK_HELP_AIR_SPELLS,
        SPELLBOOK_HELP_FIRE_SPELLS,
        SPELLBOOK_HELP_WATER_SPELLS,
        SPELLBOOK_HELP_EARTH_SPELLS,
        SPELLBOOK_HELP_ALL_SPELLS,
        SPELLBOOK_HELP_SPELL_POINTS,
        SPELLBOOK_HELP_EXIT
    };
    i32 helpID;
    switch (id) {
    case PREVIOUS_PAGE_ID: helpID = SPELLBOOK_HELP_PREVIOUS_PAGE; break;
    case NEXT_PAGE_ID: helpID = SPELLBOOK_HELP_NEXT_PAGE; break;
    case ADVENTURE_SPELLS_ID: helpID = SPELLBOOK_HELP_ADVENTURE_SPELLS; break;
    case COMBAT_SPELLS_ID: helpID = SPELLBOOK_HELP_COMBAT_SPELLS; break;
    case AIR_SCHOOL_ID: helpID = SPELLBOOK_HELP_AIR_SPELLS; break;
    case FIRE_SCHOOL_ID: helpID = SPELLBOOK_HELP_FIRE_SPELLS; break;
    case WATER_SCHOOL_ID: helpID = SPELLBOOK_HELP_WATER_SPELLS; break;
    case EARTH_SCHOOL_ID: helpID = SPELLBOOK_HELP_EARTH_SPELLS; break;
    case ALL_SCHOOL_ID: helpID = SPELLBOOK_HELP_ALL_SPELLS; break;
    case SPELL_POINTS_ID: helpID = SPELLBOOK_HELP_SPELL_POINTS; break;
    case DIALOG_RETURN_CANCEL: helpID = SPELLBOOK_HELP_EXIT; break;
    default: helpID = -1;
    }
    return helpID;
}

// The player may browse either set of spells. Only the matching context
// permits casting, and a book opened just for viewing permits neither.
i32 TSpellbookWindow::WindowHandler(message& msg)
{
    // The up and down keys follow the tabs down the page. Tab IDs and
    // sprite frames follow the bit positions in the school mask.
    //
    //                      Air  Earth  Fire  Water  All
    //     row from top       0      1     2      3    4
    //     frame / ID offset  0      3     1      2    4
    static const i32 tab_map[] = {0, 2, 3, 1, 4};

    static const i32 tab_id_offset_map[] = {0, 3, 1, 2, 4};

    i32 handled = CAdvPopup::WindowHandler(msg);
    if (handled)
        return handled;
    bool exitFlag = false;

    PollSound();

    if (msg.qualifier & MESSAGE_MODIFIER_RIGHT) {
        if (msg.codeX == widget::WIDGET_SELECT
            || msg.codeX == widget::WIDGET_RIGHT_SELECT) {
            if (SpellSlot(msg.codeY) >= 0) {
                SpellID spell = SpellMap[SpellSlot(msg.codeY)];
                NormalDialog(get_spell_description(spell, &Hero, false, m_magicTerrain).c_str(),
                             NORMAL_DIALOG_POPUP, DIALOG_CENTER, DIALOG_CENTER,
                             RES_SPELL, spell);
            } else {
                i32 helpId = convertID2HelpID(msg.codeY);
                if (helpId >= 0)
                    NormalDialog(gSpellbookHelp[helpId].RightClick, NORMAL_DIALOG_POPUP);
            }
        }
    } else if (msg.id == MESSAGE_KEY_DOWN) {
        switch (msg.codeX) {
        case KEYCODE_LEFT:
            if (PreviousPageWidget->status & widget::WIDGET_ACTIVE) {
                if (AnimatesPages())
                    VideoPlay(VIDEO_ID_PAGE_TURN_LEFT, x + 13, y + 14);
                PreviousPage();
                DrawWindow(true);
            }
            break;

        case KEYCODE_RIGHT:
            if (NextPageWidget->status & widget::WIDGET_ACTIVE) {
                if (AnimatesPages())
                    VideoPlay(VIDEO_ID_PAGE_TURN_RIGHT, x + 13, y + 14);
                NextPage();
                DrawWindow(true);
            }
            break;

        case KEYCODE_UP: {
            i32 tab = tab_map[GetPositionFromSchool(GetSchool())] - 1;
            if (tab < 0)
                tab = kNumSpellSchools;
            DisplayNewSchool(tab_id_offset_map[tab]);
            break;
        }

        case KEYCODE_DOWN: {
            i32 tab = tab_map[GetPositionFromSchool(GetSchool())] + 1;
            if (tab >= kNumSpellSchools + 1)
                tab = 0;
            DisplayNewSchool(tab_id_offset_map[tab]);
            break;
        }

        case KEYCODE_A: // adventure spells
            if (GetContextMask() != SPELL_FLAG_ADVENTURE) {
                if (AnimatesPages())
                    VideoPlay(VIDEO_ID_PAGE_TURN_RIGHT, x + 13, y + 14);
                SetContext(eContextAdventure);
                GotoPage(0);
                DrawWindow(true);
            }
            break;

        case KEYCODE_C: // combat spells
            if (GetContextMask() != SPELL_FLAG_COMBAT) {
                if (AnimatesPages())
                    VideoPlay(VIDEO_ID_PAGE_TURN_LEFT, x + 13, y + 14);
                SetContext(eContextCombat);
                GotoPage(0);
                DrawWindow(true);
            }
            break;

        case KEYCODE_ESCAPE:
        case KEYCODE_ENTER:
            msg.codeY = DIALOG_RETURN_CANCEL;
            exitFlag = true;
            break;
        }
    } else if (msg.id == MESSAGE_WIDGET) {
        switch (msg.codeX) {
        case widget::WIDGET_SELECT:
            if (SpellSlot(msg.codeY) >= 0) {
                SpellID spell = SpellMap[SpellSlot(msg.codeY)];
                if ((AllowedContext == eContextCombat
                     && GetContextMask() == SPELL_FLAG_COMBAT)
                    || (AllowedContext == eContextAdventure
                        && GetContextMask() == SPELL_FLAG_ADVENTURE)) {
                    const Era::SpellQuote quote = Era::spellQuote(Hero,spell,EnemyGroup,m_magicTerrain,
                                                                 GetContextMask() == SPELL_FLAG_ADVENTURE);
                    if (Era::plugins() && !quote.available) {
                        NormalDialog((*GameText)[GENERAL_TEXT_NO_ACTIVE_SPELLS],NORMAL_DIALOG_DEFAULT);
                    } else if (quote.affordable) {
                        msg.codeY = spell;
                        exitFlag = true;
                    } else {
                        sprintf(gText, (*GameText)[GENERAL_TEXT_SPELL_POINTS_INSUFFICIENT_FORMAT],
                                quote.cost, Hero.mana);
                        NormalDialog(gText, NORMAL_DIALOG_DEFAULT);
                    }
                } else {
                    NormalDialog(get_spell_description(spell, &Hero, false, m_magicTerrain).c_str(),
                                 NORMAL_DIALOG_DEFAULT, DIALOG_CENTER, DIALOG_CENTER,
                                 RES_SPELL, spell);
                }
                break;
            }
            switch (msg.codeY) {
            case AIR_SCHOOL_ID:
            case FIRE_SCHOOL_ID:
            case WATER_SCHOOL_ID:
            case EARTH_SCHOOL_ID:
            case ALL_SCHOOL_ID:
                DisplayNewSchool(msg.codeY - AIR_SCHOOL_ID);
                break;

            case COMBAT_SPELLS_ID:
                if (GetContextMask() != SPELL_FLAG_COMBAT) {
                    if (AnimatesPages())
                        VideoPlay(VIDEO_ID_PAGE_TURN_LEFT, x + 13, y + 14);
                    SetContext(eContextCombat);
                    GotoPage(0);
                    DrawWindow(true);
                }
                break;

            case ADVENTURE_SPELLS_ID:
                if (GetContextMask() != SPELL_FLAG_ADVENTURE) {
                    if (AnimatesPages())
                        VideoPlay(VIDEO_ID_PAGE_TURN_RIGHT, x + 13, y + 14);
                    SetContext(eContextAdventure);
                    GotoPage(0);
                    DrawWindow(true);
                }
                break;

            case PREVIOUS_PAGE_ID:
                if (AnimatesPages())
                    VideoPlay(VIDEO_ID_PAGE_TURN_LEFT, x + 13, y + 14);
                PreviousPage();
                DrawWindow(true);
                break;

            case NEXT_PAGE_ID:
                if (AnimatesPages())
                    VideoPlay(VIDEO_ID_PAGE_TURN_RIGHT, x + 13, y + 14);
                NextPage();
                DrawWindow(true);
                break;

            case DIALOG_RETURN_CANCEL:
                exitFlag = true;
                break;
            }
        }
    } else if (msg.id == MESSAGE_MOUSE_MOVE) {
        static i32 lastHoverId = NO_WIDGET_ID;
        i32 id = findWidget(msg.mouseX, msg.mouseY);
        if (id != lastHoverId) {
            std::string rollover;
            lastHoverId = id;
            if (id != NO_WIDGET_ID) {
                gpMouseManager->SetPointer(
                    mouseManager::DEFAULT_HOVER_POINTER, mouseManager::DEFAULT_SET);
                if (SpellSlot(id) >= 0) {
                    SpellID spell = SpellMap[SpellSlot(id)];
                    rollover = get_spell_description(spell, &Hero, true, m_magicTerrain);
                } else {
                    i32 helpId = convertID2HelpID(id);
                    if (helpId >= 0) {
                        rollover = gSpellbookHelp[helpId].Rollover;
                    } else {
                        rollover = "";
                    }
                }
            } else {
                gpMouseManager->SetPointer(
                    mouseManager::DEFAULT_ARROW_POINTER, mouseManager::DEFAULT_SET);
                rollover = "";
            }

            textWidget* rolloverWidget = RolloverWidget;
            rolloverWidget->SetText(rollover.c_str());
            DrawWindow(false, ROLLOVER_ID, ROLLOVER_ID);
            gpWindowManager->UpdateScreen(
                rolloverWidget->x + x, rolloverWidget->y + y,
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
    return compareIgnoringCase(traits->m_name, yTraits->m_name) < 0;
}
