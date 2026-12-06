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

// Source-private active-window slot.
static TSpellbookWindow* g_spellbookWindow;

int TSpellbookWindow::LastPage = -1;
TSpellbookWindow::TSpellContext
    TSpellbookWindow::LastContext = TSpellbookWindow::eContextInvalid;
// The hero of the last spellbook instance: the constructor resets the
// remembered view when the spellbook changes heroes. Defined here, between
// LastContext and the hover cache.
THeroID TSpellbookWindow::LastHero = eHeroNone;

// Complete places the current school in zero-fill storage immediately before
// get_level_string's five-pointer table.
TSpellSchool TSpellbookWindow::LastSchool;

// Complete indexes this four-pointer table directly. The positive mastery
// branch reads the three abbreviated labels owned by text.cpp.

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

TSpellSchool TSpellbookWindow::GetSchoolFromPosition(int j)
{
    return j < kNumSpellSchools ? (TSpellSchool)(1 << j)
                        : eSchoolAll;
}

void TSpellbookWindow::Reset()
{
    LastSchool = const_invalid_school;
    LastPage = -1;
    LastContext = eContextInvalid;
    LastHero = eHeroNone;
}

static const char* get_level_string(SpellID spell)
{
    static const char* level_strings[] = {
        (*GameText)[GENERAL_TEXT_SPELL_LEVEL_ONE_LABEL],
        (*GameText)[GENERAL_TEXT_SPELL_LEVEL_TWO_LABEL],
        (*GameText)[GENERAL_TEXT_SPELL_LEVEL_THREE_LABEL],
        (*GameText)[GENERAL_TEXT_SPELL_LEVEL_FOUR_LABEL],
        (*GameText)[GENERAL_TEXT_SPELL_LEVEL_FIVE_LABEL]
    };
    // Capture that actual index before lookup.
    int index = akSpellTraits[spell].m_level - 1;
    return level_strings[index];
}

// The ordinary get_level_string helper takes the bound lookup index.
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
        int damage = const_cast<hero*>(current_hero)->modify_spell_damage(
            SpellID(spell),
            traits->m_power_factor * power + traits->m_mastery_bonus[mastery],
            NULL);
        sprintf(gText, (*GameText)[GENERAL_TEXT_SPELL_DAMAGE_DESCRIPTION_FORMAT], damage);
        result += gText;
    }
    return result;
}

TSpellbookWindow::TSpellbookWindow(const hero& h, const armyGroup* g, TSpellbookWindow::TSpellContext context, int magicTerrain)
    : CAdvPopup(90, 2, 620, 595,
                SAVEBACK | DROP_SHADOW),
      AllowedContext(context),
      Hero(h),
      EnemyGroup(g),
      m_magicTerrain(magicTerrain)
{
    ResourceManager::del_Spr_from_Cache();

    if (h.id != LastHero) {
        LastPage = -1;
        LastSchool = const_invalid_school;
        LastContext = eContextInvalid;
        LastHero = Hero.id;
    }
    g_spellbookWindow = this;

    Widgets.reserve(51);

    bitmapBorder* const background = new bitmapBorder(
        0, 0, 620, 595, BACKGROUND_ID,
        "Spelback.pcx",
        0x800);
    if (h.playerOwner >= 0)
        background->SetPlayerPaletteColors(h.playerOwner);
    else
        background->SetPlayerPaletteColors(gpGame->GetLocalPlayerGamePos());
    Widgets.push_back(background);

    int spell_level_widgets_index = Widgets.size();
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

    int spell_icon_widgets_index = Widgets.size();
    id = SPELL_0_ID;
    for (row = 89; row < 377; row += 96) {
        for (column = 117; column < 289; column += 86) {
            Widgets.push_back(new iconWidget(
                column, row, 78, 65, id++,
                "spells.def",
                0, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));
        }
    }
    id = SPELL_6_ID;
    for (row = 89; row < 377; row += 96) {
        for (column = 333; column < 505; column += 86) {
            Widgets.push_back(new iconWidget(
                column, row, 78, 65, id++,
                "spells.def",
                0, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));
        }
    }

    int spell_name_widgets_index = Widgets.size();
    id = SPELL_0_NAME_ID;
    for (row = 154; row < 442; row += 96) {
        for (column = 113; column < 285; column += 86) {
            Widgets.push_back(new textWidget(
                column, row, 86, 36, NULL,
                "tiny.fnt",
                font::PRIMARY, id++,
                font::CENTER_JUSTIFIED, 0, 8));
        }
    }
    id = SPELL_6_NAME_ID;
    for (row = 154; row < 442; row += 96) {
        for (column = 329; column < 501; column += 86) {
            Widgets.push_back(new textWidget(
                column, row, 86, 36, NULL,
                "tiny.fnt",
                font::PRIMARY, id++,
                font::CENTER_JUSTIFIED, 0, 8));
        }
    }

    HeadingWidget = new iconWidget(
        117, 74, 160, 96, SCHOOL_HEADING_ID,
        "schools.def",
        0, 0, false, 0,
        iconWidget::ICON_STYLE_PLAIN);
    Widgets.push_back(HeadingWidget);

    SchoolTabsWidget = new iconWidget(
        524, 88, 83, 294, SCHOOL_TABS_ID,
        "SpelTab.def",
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
        "SpelTrnL.pcx",
        0x800);
    Widgets.push_back(PreviousPageWidget);

    NextPageWidget = new bitmapBorder(
        487, 74, 29, 32, NEXT_PAGE_ID,
        "SpelTrnR.pcx",
        0x800);
    Widgets.push_back(NextPageWidget);

    Widgets.push_back(new border(
        219, 404, 37, 47, COMBAT_SPELLS_ID, 1));
    Widgets.push_back(new border(
        353, 405, 35, 41, ADVENTURE_SPELLS_ID, 1));

    sprintf(gText,
        "%d",
        Hero.mana);
    Widgets.push_back(new textWidget(
        417, 405, 36, 45, gText,
        "smalfont.fnt",
        font::HEADING,
        SPELL_POINTS_ID,
        font::CENTER_JUSTIFIED | font::VERT_CENTER_JUSTIFIED, 0, 8));

    Widgets.push_back(new border(
        478, 407, 35, 42, DIALOG_RETURN_CANCEL, 1));

    RolloverWidget = new bitmapBackedTextWidget(
        8, 569, 605, 19,
        NULL,
        "smalfont.fnt",
        "spelroll.pcx",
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
            TSpellSchool selectedSchool = LastSchool;
            SetSchool(selectedSchool);
            SchoolTabsWidget->SetIconFrame(
                GetPositionFromSchool(selectedSchool));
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
        TSpellSchool selectedSchool = LastSchool;
        SetSchool(selectedSchool);
        SchoolTabsWidget->SetIconFrame(
            GetPositionFromSchool(selectedSchool));
        GotoPage(LastPage);
    } else {
        SetContext(context);
        SetSchool(eSchoolAll);
        SchoolTabsWidget->SetIconFrame(
            GetPositionFromSchool(eSchoolAll));
        GotoPage(0);
    }
}

// Dinkumware's _Insertion_sort_1 over TSpellbookEntry, the tail of the sort
// that orders the open page's entries.

TSpellbookWindow::~TSpellbookWindow()
{
    g_spellbookWindow = NULL;
    for (widget** it = Widgets.begin(); it != Widgets.end(); ++it) {
        if (*it)
            delete *it;
    }
    ResourceManager::del_Spr_from_Cache();
}

int TSpellbookWindow::Open(int newPriority, bool update)
{
    return heroWindow::Open(newPriority, update) ? 3 : 0;
}

void TSpellbookWindow::Close(bool update)
{
    heroWindow::Close(update);
}

void TSpellbookWindow::GotoPage(int page)
{
    static const char* const level_sprites[] = {
        "SPLEVA.def",
        "SPLEVF.def",
        "SPLEVW.def",
        "SPLEVE.def"
    };

    if (page < 0)
        return;

    const int FIRST_SLOT_AFTER_HEADING = 2;
    std::vector<TSpellbookEntry> available_spells;
    available_spells.reserve(kNumSpells);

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

    for (; widgetIndex < SPELLS_PER_PAGE && spellIndex < available_spells.size();
         ++widgetIndex, ++spellIndex) {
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

        if (entry.Mastery > 0) {
            sprintf(gText,
                    "{%s}\n%s/%s\n%s: %d",
                    akSpellTraits[displaySpell].m_name,
                    get_level_string(displaySpell),
                    gAbbSecondarySkillLevels[entry.Mastery - 1],
                    (*GameText)[GENERAL_TEXT_SPELL_POINTS_LABEL],
                    Hero.GetManaCost(
                        displaySpell, EnemyGroup, m_magicTerrain));
        } else {
            sprintf(gText,
                    "{%s}\n%s\n%s: %d",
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
    }

    for (; widgetIndex < SPELLS_PER_PAGE; ++widgetIndex) {
        SpellLevelWidgets[widgetIndex]->status &=
            ~(widget::WIDGET_ACTIVE | widget::WIDGET_DRAWN);
        SpellIconWidgets[widgetIndex]->status &=
            ~(widget::WIDGET_ACTIVE | widget::WIDGET_DRAWN);
        SpellNameWidgets[widgetIndex]->SetText(
            "");
        SpellMap[widgetIndex] = eSpellNone;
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

// The widget dispatch (spells, schools, combat, adventure, previous, next,
// cancel), real exit flag, mana-ok SpellMap re-subscript, and rollover
// cache guard. dialogReturn is stored after the id, and a rollover cache
// hit does not return early.
int TSpellbookWindow::WindowHandler(message& msg)
{
    static const int tab_map[] = {0, 2, 3, 1, 4};

    static const int tab_id_offset_map[] = {0, 3, 1, 2, 4};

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
                int spell = SpellMap[id - SPELL_0_ID];
                NormalDialog(get_spell_description(spell, &Hero, false).c_str(),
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
            int tab = tab_map[schoolPosition] - 1;
            if (tab < 0)
                tab = 4;
            DisplayNewSchool(tab_id_offset_map[tab]);
            break;
        }

        case KEYCODE_KP_2: { // down
            int schoolPosition = GetPositionFromSchool(School);
            int tab = tab_map[schoolPosition] + 1;
            if (tab >= 5)
                tab = 0;
            DisplayNewSchool(tab_id_offset_map[tab]);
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
                int spell = SpellMap[msg.codeY - SPELL_0_ID];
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
                exitFlag = 1;
                break;
            }
        }
    } else if (msg.id == MESSAGE_MOUSE_MOVE) {
        static int lastHoverId = -1;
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
