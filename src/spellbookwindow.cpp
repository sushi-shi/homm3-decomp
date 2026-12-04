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
DATA(0x006a34ec) static TSpellbookWindow* g_spellbookWindow;

// Complete retains the DC static member and initializes it to the same
// sentinel used for every empty SpellMap slot.
DATA(0x00684b40) int TSpellbookWindow::s_lastPage = -1;
DATA(0x00684b44) TSpellbookWindow::TSpellContext
    TSpellbookWindow::s_lastContext = TSpellbookWindow::eContextInvalid;

// Complete places the current school in zero-fill storage immediately
// before get_level_string's five-pointer table.  The handler and constructor
// both retain it across spellbook instances.
DATA(0x006a34f4) TSpellSchool TSpellbookWindow::s_lastSchool;

// Dreamcast names this source-private rollover cache `lastIMHoverID`.
// Complete's sole two references are both in WindowHandler.
DATA(0x00684b4c) static int g_lastImHoverId = -1;

// Id of the hero used for the last spellbook instance.  The constructor
// resets the remembered view when the spellbook changes heroes.
// Dreamcast declares this as the static member TSpellbookWindow::LastPage; kept global here.
DATA(0x00684b48) static int LastPage = -1;

// Dreamcast names this table `level_sprites`; the retail .rdata relocation
// run at 0x641d94 fixes both its order and its four literals.
DATA(0x00641d94) static const char* const level_sprites[] = {
    DATA_COMPGEN(0x00684b74, spellLevelAirSprite, "SPLEVA.def"),
    DATA_COMPGEN(0x00684b68, spellLevelFireSprite, "SPLEVF.def"),
    DATA_COMPGEN(0x00684b5c, spellLevelWaterSprite, "SPLEVW.def"),
    DATA_COMPGEN(0x00684b50, spellLevelEarthSprite, "SPLEVE.def")
};

// Complete indexes this four-pointer table directly, unlike the pointer
// form attested for Dreamcast's gSecondarySkillLevels.
// The positive mastery branch reads the three abbreviated labels owned by
// text.cpp.

// E:\gamedcs\spellbookwindow.cpp:82
DC_ADDRESS(0x14d3a4, 0x28)
int TSpellbookWindow::GetPositionFromSchool(unsigned school_mask)
{
    if (school_mask == eSchoolAll)
        return kNumSpellSchools;
    for (int position = 0; position < kNumSpellSchools; ++position) {
        if (school_mask & (1 << position))
            return position;
    }
    return 0;
}

// E:\gamedcs\spellbookwindow.cpp:103. Dreamcast retains both calls from
// DisplayNewSchool; inlined in its caller, which still emits a separate
// body.
DC_ADDRESS(0x14d3cc, 0x12)
TSpellSchool TSpellbookWindow::GetSchoolFromPosition(int j)
{
    return j < kNumSpellSchools ? (TSpellSchool)(1 << j)
                        : eSchoolAll;
}

VA(0x0059ba80, 0x1D)
DC_ADDRESS(0x14bc58, 0x28)
MAC_ADDRESS(0x18ad78, 0x2c)
void TSpellbookWindow::Reset()
{
    s_lastSchool = const_invalid_school;
    s_lastPage = -1;
    s_lastContext = eContextInvalid;
    LastPage = -1;
}

// Dreamcast retains this source-private helper out of line, as does Mac;
// inlined in get_spell_description.
DC_ADDRESS(0x14bc80, 0x74)
MAC_ADDRESS(0x18ada4, 0xec)
static const char* get_level_string(SpellID spell)
{
    // Retail: construction guard 0x6a34dc and the five label pointers at
    // 0x6a34f8 (stored by the inlined copies in get_spell_description and
    // GotoPage, indexed by get_spell_description).
    DATA_COMPGEN_GUARD(0x006a34dc, levelStringsGuard, levelStrings)
    DATA(0x006a34f8)
    static const char* levelStrings[] = {
        (*g_generalText)[GENERAL_TEXT_SPELL_LEVEL_ONE_LABEL],
        (*g_generalText)[GENERAL_TEXT_SPELL_LEVEL_TWO_LABEL],
        (*g_generalText)[GENERAL_TEXT_SPELL_LEVEL_THREE_LABEL],
        (*g_generalText)[GENERAL_TEXT_SPELL_LEVEL_FOUR_LABEL],
        (*g_generalText)[GENERAL_TEXT_SPELL_LEVEL_FIVE_LABEL]
    };
    // DC117 initializes the five labels; DC119 reads the level, subtracts
    // one and indexes this table. Capture that actual index before lookup.
    // Binding it keeps get_spell_description's return copy calling _Tidy as
    // retail does; folded back into the subscript, that _Tidy expands.
    int index = akSpellTraits[spell].m_level - 1;
    return levelStrings[index];
}

// E:\gamedcs\spellbookwindow.cpp:128
// The ordinary get_level_string helper takes the bound lookup index.
VA(0x0059baa0, 0x341)
DC_ADDRESS(0x14bcf4, 0x194)
MAC_ADDRESS(0x18ae90, 0x21c)  // retail widens DC's magic-plains byte to the Complete magic-terrain field at +0x6c;
std::string TSpellbookWindow::get_spell_description(
    SpellID spell, const hero* currentHero, unsigned char rollover)
{
    const TSpellTraits* traits = &akSpellTraits[spell];
    std::string result;
    int mastery = 0;
    if (currentHero)
        mastery = currentHero->get_spell_level(
            spell, m_magicTerrain);
    result = traits->m_description[mastery];

    if (rollover) {
        for (unsigned int i = 0; i < result.size(); ++i) {
            if (result[i] == '\n') {
                result = result.substr(0, i);
                break;
            }
        }
        result += " (";
        result += get_level_string(spell);
        result += ")";
    } else if (currentHero && (traits->m_flags & SPELL_FLAG_DAMAGE)) {
        int power = currentHero->GetPrimarySkill(ePriSkillPower);
        int damage = const_cast<hero*>(currentHero)->modify_spell_damage(
            spell,
            traits->m_power_factor * power + traits->m_mastery_bonus[mastery],
            NULL);
        sprintf(gText, (*g_generalText)[GENERAL_TEXT_SPELL_DAMAGE_DESCRIPTION_FORMAT], damage);
        result += gText;
    }
    return result;
}

// E:\gamedcs\spellbookwindow.cpp:180
VA(0x0059bdf0, 0xAC9)
DC_ADDRESS(0x14be88, 0x9dc)
MAC_ADDRESS(0x18b0ac, 0x1424)  // anchor-bracket: immediately precedes scalar-del-dtor 0x59c8c0; EH, ret 0x10 = 4 args; spelback.pcx setup;
TSpellbookWindow::TSpellbookWindow(const hero& h, const armyGroup* g, TSpellbookWindow::TSpellContext context, int magicTerrain)
    : CAdvPopup(90, 2, 620, 595,
                SAVEBACK | DROP_SHADOW),
      AllowedContext(context),
      Hero(h),
      EnemyGroup(g),
      m_magicTerrain(magicTerrain)
{
    // DC181 names the cache hook; its Complete body is empty.
    ResourceManager::del_Spr_from_Cache();

    if (h.id != LastPage) {
        s_lastPage = -1;
        s_lastSchool = const_invalid_school;
        s_lastContext = eContextInvalid;
        LastPage = Hero.id;
    }
    g_spellbookWindow = this;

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

    int spellLevelWidgetsIndex = Widgets.size();
    int id = SPELL_LEVEL_0_ID;
    int row;
    int column;
    for (row = 89; row < 377; row += 96) {
        for (column = 117; column < 289; column += 86) {
            Widgets.push_back(new iconWidget(
                column, row, 78, 65, id++, NULL, 0, 0, false, 0,
                iconWidget::ICON_STYLE_PLAIN));
        }
    }
    id = SPELL_LEVEL_6_ID;
    for (row = 89; row < 377; row += 96) {
        for (column = 333; column < 505; column += 86) {
            Widgets.push_back(new iconWidget(
                column, row, 78, 65, id++, NULL, 0, 0, false, 0,
                iconWidget::ICON_STYLE_PLAIN));
        }
    }

    int spellIconWidgetsIndex = Widgets.size();
    id = SPELL_0_ID;
    for (row = 89; row < 377; row += 96) {
        for (column = 117; column < 289; column += 86) {
            Widgets.push_back(new iconWidget(
                column, row, 78, 65, id++,
                DATA_COMPGEN(0x00660208, m_spellIcons, "spells.def"),
                0, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));
        }
    }
    id = SPELL_6_ID;
    for (row = 89; row < 377; row += 96) {
        for (column = 333; column < 505; column += 86) {
            Widgets.push_back(new iconWidget(
                column, row, 78, 65, id++,
                DATA_COMPGEN(0x00660208, m_spellIcons, "spells.def"),
                0, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));
        }
    }

    int spellNameWidgetsIndex = Widgets.size();
    id = SPELL_0_NAME_ID;
    for (row = 154; row < 442; row += 96) {
        for (column = 113; column < 285; column += 86) {
            Widgets.push_back(new textWidget(
                column, row, 86, 36, NULL,
                DATA_COMPGEN(0x00660cb4, spellbookTinyFont, "tiny.fnt"),
                font::PRIMARY, id++,
                font::CENTER_JUSTIFIED, 0, 8));
        }
    }
    id = SPELL_6_NAME_ID;
    for (row = 154; row < 442; row += 96) {
        for (column = 329; column < 501; column += 86) {
            Widgets.push_back(new textWidget(
                column, row, 86, 36, NULL,
                DATA_COMPGEN(0x00660cb4, spellbookTinyFont, "tiny.fnt"),
                font::PRIMARY, id++,
                font::CENTER_JUSTIFIED, 0, 8));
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
        &Widgets[spellLevelWidgetsIndex]));
    SpellIconWidgets = static_cast<iconWidget**>(static_cast<void*>(
        &Widgets[spellIconWidgetsIndex]));
    SpellNameWidgets = static_cast<textWidget**>(static_cast<void*>(
        &Widgets[spellNameWidgetsIndex]));

    for (widget** it = Widgets.begin(); it != Widgets.end(); ++it) {
        if (*it)
            AddWidget(*it, -1);
        else
            MemError();
    }

    if (context == eContextNeither) {
        if (s_lastContext != eContextInvalid) {
            SetContext(s_lastContext);
            TSpellSchool selectedSchool = s_lastSchool;
            SetSchool(selectedSchool);
            SchoolTabsWidget->SetIconFrame(
                GetPositionFromSchool(selectedSchool));
            GotoPage(s_lastPage);
        } else {
            SetContext(eContextAdventure);
            SetSchool(eSchoolAll);
            SchoolTabsWidget->SetIconFrame(
                GetPositionFromSchool(eSchoolAll));
            GotoPage(0);
        }
    } else if (s_lastContext == context) {
        SetContext(context);
        TSpellSchool selectedSchool = s_lastSchool;
        SetSchool(selectedSchool);
        SchoolTabsWidget->SetIconFrame(
            GetPositionFromSchool(selectedSchool));
        GotoPage(s_lastPage);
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
TSpellbookWindow::~TSpellbookWindow()
{
    g_spellbookWindow = NULL;
    for (widget** it = Widgets.begin(); it != Widgets.end(); ++it) {
        if (*it)
            delete *it;
    }
    ResourceManager::del_Spr_from_Cache();
}

VA(0x0059c970, 0x1B)
DC_ADDRESS(0x14c8d4, 0x1a)
MAC_ADDRESS(0x18c584, 0x34)
int TSpellbookWindow::Open(int newPriority, bool update)
{
    return heroWindow::Open(newPriority, update) ? 3 : 0;
}

VA(0x0059c990, 0x10)
DC_ADDRESS(0x14c8f0, 0x12)
MAC_ADDRESS(0x18c5b8, 0x20)
void TSpellbookWindow::Close(unsigned char update)
{
    heroWindow::Close(update);
}

// DC uses push_back for the available-spell entry. Complete uses
// getSpellLevel here (DC's older caller uses GetSpellSchoolLevel).
VA(0x0059c9a0, 0x691)
DC_ADDRESS(0x14c904, 0x50c)
MAC_ADDRESS(0x18c5d8, 0x5c4)
void TSpellbookWindow::GotoPage(int page)
{
    if (page < 0)
        return;

    // DC locals: available_spells and FIRST_SLOT_AFTER_HEADING.
    const int firstSlotAfterHeading = 2;
    std::vector<TSpellbookEntry> availableSpells;
    availableSpells.reserve(kNumSpells);

    for (int spell = 0; spell < kNumSpells; ++spell) {
        if (Hero.SpellIsAvailable(spell)
            && (School & akSpellTraits[spell].m_school)
            && (ContextMask & akSpellTraits[spell].m_flags)) {
            TSpellSchool highestSchool =
                Hero.GetHighestSchool(akSpellTraits[spell].m_school);
            TSpellSchool school = School;
            if (school == eSchoolAll)
                school = highestSchool;
            TSkillMastery mastery = Hero.get_spell_level(
                spell, m_magicTerrain);
            availableSpells.push_back(TSpellbookEntry(spell, school, mastery));
        }
    }

    std::sort(availableSpells.begin(), availableSpells.end());

    unsigned spellIndex = page * SPELLS_PER_PAGE;
    if (page > 0 && School != eSchoolAll)
        spellIndex -= firstSlotAfterHeading;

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
        SpellMap[0] = -1;

        SpellLevelWidgets[1]->status &=
            ~(widget::WIDGET_ACTIVE | widget::WIDGET_DRAWN);
        SpellIconWidgets[1]->status &=
            ~(widget::WIDGET_ACTIVE | widget::WIDGET_DRAWN);
        SpellNameWidgets[1]->SetText(
            DATA_COMPGEN(0x00691210, adventureRolloverEmptyText, ""));
        SpellMap[1] = -1;
        widgetIndex = firstSlotAfterHeading;
    } else {
        HeadingWidget->status &=
            ~(widget::WIDGET_ACTIVE | widget::WIDGET_DRAWN);
        widgetIndex = 0;
    }

    for (; widgetIndex < SPELLS_PER_PAGE && spellIndex < availableSpells.size();
         ++widgetIndex, ++spellIndex) {
        const TSpellbookEntry& entry = availableSpells[spellIndex];
        SpellID displaySpell = entry.m_id;
        SpellLevelWidgets[widgetIndex]->status |=
            widget::WIDGET_ACTIVE | widget::WIDGET_DRAWN;
        SpellLevelWidgets[widgetIndex]->SetSprite(
            level_sprites[GetPositionFromSchool(entry.m_school)]);
        SpellLevelWidgets[widgetIndex]->SetIconFrame(entry.m_mastery);

        SpellIconWidgets[widgetIndex]->status |=
            widget::WIDGET_ACTIVE | widget::WIDGET_DRAWN;
        SpellIconWidgets[widgetIndex]->SetIconFrame(displaySpell);

        if (entry.m_mastery > 0) {
            sprintf(gText,
                    DATA_COMPGEN(0x00684bec, spellInfoWithMastery,
                                 "{%s}\n%s/%s\n%s: %d"),
                    akSpellTraits[displaySpell].m_name,
                    get_level_string(displaySpell),
                    gAbbSecondarySkillLevels[entry.m_mastery - 1],
                    (*g_generalText)[GENERAL_TEXT_SPELL_POINTS_LABEL],
                    Hero.GetManaCost(
                        displaySpell, EnemyGroup, m_magicTerrain));
        } else {
            sprintf(gText,
                    DATA_COMPGEN(0x00684bdc, spellInfoWithoutMastery,
                                 "{%s}\n%s\n%s: %d"),
                    akSpellTraits[displaySpell].m_name,
                    get_level_string(displaySpell), (*g_generalText)[GENERAL_TEXT_SPELL_POINTS_LABEL],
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
    }

    for (; widgetIndex < SPELLS_PER_PAGE; ++widgetIndex) {
        SpellLevelWidgets[widgetIndex]->status &=
            ~(widget::WIDGET_ACTIVE | widget::WIDGET_DRAWN);
        SpellIconWidgets[widgetIndex]->status &=
            ~(widget::WIDGET_ACTIVE | widget::WIDGET_DRAWN);
        SpellNameWidgets[widgetIndex]->SetText(
            DATA_COMPGEN(0x00691210, adventureRolloverEmptyText, ""));
        SpellMap[widgetIndex] = -1;
    }

    Page = page;
    s_lastPage = page;

    if (page > 0)
        PreviousPageWidget->status |=
            widget::WIDGET_ACTIVE | widget::WIDGET_DRAWN;
    else
        PreviousPageWidget->status &=
            ~(widget::WIDGET_ACTIVE | widget::WIDGET_DRAWN);

    if (spellIndex < availableSpells.size())
        NextPageWidget->status |=
            widget::WIDGET_ACTIVE | widget::WIDGET_DRAWN;
    else
        NextPageWidget->status &=
            ~(widget::WIDGET_ACTIVE | widget::WIDGET_DRAWN);
}

DC_ADDRESS(0x14ce10, 0x58)
MAC_ADDRESS(0x18cc00, 0xec)
void TSpellbookWindow::DisplayNewSchool(int position)
{
    if (GetSchool() == GetSchoolFromPosition(position))
        return;

    if (gConfig.AnimateSpellBook)
        VideoPlay(VIDEO_ID_PAGE_TURN_RIGHT, x + 13, y + 14, -1, -1);
    SetSchool(GetSchoolFromPosition(position));
    GotoPage(0);
    SchoolTabsWidget->SetIconFrame(position);
    DrawWindow(true, heroWindow::MIN_WIDGET_ID, heroWindow::MAX_WIDGET_ID);
}

// E:\gamedcs\spellbookwindow.cpp:702
DC_ADDRESS(0x14ce68, 0x64)
MAC_ADDRESS(0x18ccec, 0xcc)
int TSpellbookWindow::convertID2HelpID(int id) const
{
    if (id < 0)
        return -1;
    switch (id) {
    case PREVIOUS_PAGE_ID: return 0;
    case NEXT_PAGE_ID: return 1;
    case ADVENTURE_SPELLS_ID: return 2;
    case COMBAT_SPELLS_ID: return 3;
    case AIR_SCHOOL_ID: return 4;
    case FIRE_SCHOOL_ID: return 5;
    case WATER_SCHOOL_ID: return 6;
    case EARTH_SCHOOL_ID: return 7;
    case ALL_SCHOOL_ID: return 8;
    case SPELL_POINTS_ID: return 9;
    case DIALOG_RETURN_CANCEL: return 10;
    }
    return -1;
}

DATA(0x00641da4) static const int g_schoolToTab[] = {0, 2, 3, 1, 4};
DATA(0x00641db8) static const int g_tabToSchool[] = {0, 3, 1, 2, 4};

// E:\gamedcs\spellbookwindow.cpp:755
// The widget dispatch (spells, schools, combat, adventure, previous, next,
// cancel), real exit flag, mana-ok SpellMap re-subscript, and rollover
// cache guard. dialogReturn is stored after the id, and a rollover cache
// hit does not return early. DC redraws the whole book on mouse movement
// when gpCombatManager+52 equals 1; Complete instead enters the cached
// rollover path, drawing only widget 249 and updating its rectangle.
VA(0x0059d040, 0xBA0)
DC_ADDRESS(0x14cecc, 0x3c2)
MAC_ADDRESS(0x18cdb8, 0xaa0)  // anchor-callee: calls GotoPage/get_spell_description/GetManaCost/SetIconFrame, msg jump-table, ret 4; absorbs inlined DisplayNewSchool+convertID2HelpID;
int TSpellbookWindow::WindowHandler(message& msg)
{
    int exitFlag = 0;
    int handled = CAdvPopup::WindowHandler(msg);
    if (handled)
        return handled;

    PollSound();

    if (msg.qualifier & MESSAGE_MODIFIER_RIGHT) {
        if (msg.codeX == widget::WIDGET_SELECT
            || msg.codeX == widget::WIDGET_RIGHT_SELECT) {
            int id = msg.codeY;
            if (id >= SPELL_0_ID && id <= SPELL_11_ID) {
                SpellID spell = SpellMap[id - SPELL_0_ID];
                NormalDialog(get_spell_description(spell, &Hero, 0).c_str(),
                             NORMAL_DIALOG_POPUP, -1, -1,
                             RES_SPELL, spell, -1, 0, -1, 0, -1, 0);
            } else {
                int helpId = convertID2HelpID(id);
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
            int schoolPosition = GetPositionFromSchool(School);
            int tab = g_schoolToTab[schoolPosition] - 1;
            if (tab < 0)
                tab = 4;
            DisplayNewSchool(g_tabToSchool[tab]);
            break;
        }

        case KEYCODE_KP_2: { // down
            int schoolPosition = GetPositionFromSchool(School);
            int tab = g_schoolToTab[schoolPosition] + 1;
            if (tab >= 5)
                tab = 0;
            DisplayNewSchool(g_tabToSchool[tab]);
            break;
        }

        case KEYCODE_A: // adventure spells
            if (ContextMask != eAdventureContextMask) {
                if (gConfig.AnimateSpellBook)
                    VideoPlay(VIDEO_ID_PAGE_TURN_RIGHT, x + 13, y + 14,
                              -1, -1);
                SetContext(eContextAdventure);
                GotoPage(0);
                DrawWindow(true, heroWindow::MIN_WIDGET_ID, heroWindow::MAX_WIDGET_ID);
            }
            break;

        case KEYCODE_C: // combat spells
            if (ContextMask != eCombatContextMask) {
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
            exitFlag = 1;
            break;
        }
    } else if (msg.id == MESSAGE_WIDGET) {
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
                SpellID spell = SpellMap[msg.codeY - SPELL_0_ID];
                if ((AllowedContext == eContextCombat
                     && GetContextMask() == eCombatContextMask)
                    || (AllowedContext == eContextAdventure
                        && GetContextMask() == eAdventureContextMask)) {
                    int manaCost = Hero.GetManaCost(
                        spell, EnemyGroup, m_magicTerrain);
                    if (manaCost <= Hero.mana) {
                        exitFlag = 1;
                        msg.codeY = SpellMap[msg.codeY - SPELL_0_ID];
                    } else {
                        sprintf(gText, (*g_generalText)[GENERAL_TEXT_SPELL_POINTS_INSUFFICIENT_FORMAT],
                                manaCost, Hero.mana);
                        NormalDialog(gText, NORMAL_DIALOG_DEFAULT, -1, -1, -1, 0, -1, 0,
                                     -1, 0, -1, 0);
                    }
                } else {
                    NormalDialog(
                        get_spell_description(spell, &Hero, 0).c_str(),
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
                exitFlag = 1;
                break;
            }
        }
    } else if (msg.id == MESSAGE_MOUSE_MOVE) {
        int id = findWidget(msg.mouseX, msg.mouseY);
        if (id != g_lastImHoverId) {
            std::string rollover;
            g_lastImHoverId = id;
            if (id != -1) {
                gpMouseManager->SetPointer(1, mouseManager::DEFAULT_SET);
                if (id >= SPELL_0_ID && id <= SPELL_11_ID) {
                    SpellID spell = SpellMap[id - SPELL_0_ID];
                    rollover = get_spell_description(spell, &Hero, 1);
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
bool TSpellbookWindow::TSpellbookEntry::operator<(const TSpellbookEntry& y) const
{
    const TSpellTraits* traits = &akSpellTraits[m_id];
    const TSpellTraits* yTraits = &akSpellTraits[y.m_id];
    if (traits->m_level < yTraits->m_level)
        return true;
    if (traits->m_level > yTraits->m_level)
        return false;
    if (m_school < y.m_school)
        return true;
    if (m_school > y.m_school)
        return false;
    return strcmpi(traits->m_name, yTraits->m_name) < 0;
}

// COMDAT pairing: std::_Sort<TSpellbookEntry>.
VA_COMPGEN(0x0059dc90, 0x260, STD_SORT, tspellbookentry)

// COMDAT pairing: basic_string<char>::erase(size_t, size_t).
VA_COMPGEN(0x0041bdb0, 0x11C, BASIC_STRING_ERASE, char)
