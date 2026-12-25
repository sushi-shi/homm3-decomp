#include "text.h"
#include "va.h"
#include "includes.h"

#include <stdio.h>

#include "terrain.h"
#include "viewarmywindow.h"

#include "army.h"
#include "armygrp.h"
#include "border.h"
#include "button.h"
#include "cmbtmgr.h"
#include "creaturetype.h"
#include "exec.h"
#include "game.h"
#include "hero.h"
#include "iconwdgt.h"
#include "global.h"
#include "kb.h"
#include "kbwin.h"
#include "message.h"
#include "misc.h"
#include "mousemgr.h"
#include "recruit.h"
#include "soundmgr.h"
#include "textwdgt.h"
#include "widget.h"
#include "winmgr.h"

// Morale and luck use descriptions built for the current stack.
const int g_moraleHelpIndex = 9;
const int g_luckHelpIndex = 10;

// The combat stack includes temporary bonuses. Compare its current
// values with the base creature traits.
VA(0x005f3360, 0x7B5)
DC_ADDRESS(0x190abc, 0x3bc)
MAC_ADDRESS(0x1ff748, 0x650)
DC_LOC(55, 70)
TViewArmyWindow::TViewArmyWindow(const army* this_army, int x0, int y0,
                                 bool show_ok)
    : CAdvPopup(x0, y0, 298, 311,
                SAVEBACK | DROP_SHADOW),
      ArmyType(this_army->armyType),
      ArmySize(this_army->numTroops),
      ShowingUpgradeButton(false),
      ShowingDismissButton(false),
      ShowingOkButton(show_ok)
{
    const TCreatureTypeTraits* stackTraits = &this_army->sMonInfo;
    const TCreatureTypeTraits& traits =
        akCreatureTypeTraits[this_army->armyType];

    // Show the better of the ranged and melee attacks.
    bool shooting = this_army->can_shoot(NULL);
    int attack = this_army->get_adjusted_attack(NULL, shooting);
    int defense = this_army->get_adjusted_defense(NULL, true);
    if (shooting) {
        attack = max(attack, this_army->get_adjusted_attack(NULL, false));
    }

    Widgets.reserve(NWIDGETS);

    create_background_widget(this_army->get_controller());

    create_name_widget(this_army->GetName());

    create_portrait_widget(stackTraits->m_sprite_name,
                           stackTraits->townType, this_army->numTroops);
    create_attack_widget(traits.attackSkill, attack);
    create_defense_widget(traits.defenseSkill, defense);
    create_shots_widget(*stackTraits, traits.numShots,
                        stackTraits->numShots);
    create_damage_widget(*stackTraits, this_army->get_controller());
    create_hitpoints_widget(traits.hitPoints, stackTraits->hitPoints);
    create_hitpoints_left_widget(stackTraits->hitPoints
                                 - this_army->residualDamage);
    create_speed_widget(traits.speed, this_army->GetSpeed());

    create_morale_widget(this_army->GetMorale(false));

    int side = this_army->get_owning_side();
    hero* this_hero = this_army->get_owner();
    hero* enemy_hero = gpCombatManager->Heroes[1 - side];
    armyGroup* group = gpCombatManager->ArmyGroups[side];
    armyGroup* enemies = gpCombatManager->ArmyGroups[1 - side];
    const town* ourTown = NULL;
    bool hasAngelicAlliance = gpCombatManager->m_hasAngelicAlliance[side];
    if (side == COMBAT_DEFENDER)
        ourTown = gpCombatManager->combatTown;
    int currentMorale = morale;
    morale_help += group->get_morale_description(
        ArmyType, currentMorale, this_hero, ourTown,
        enemy_hero, enemies, gpCombatManager->m_magicTerrain,
        hasAngelicAlliance);

    create_luck_widget(this_army->GetLuck(false));
    int currentLuck = luck;
    luck_help += group->get_luck_description(
        ArmyType, currentLuck, this_hero, ourTown,
        enemy_hero, enemies, gpCombatManager->m_magicTerrain);

    create_spell_influence_widgets(this_army);
    if (show_ok)
        create_ok_widget();

    create_rollover_widget();

    // The Faerie Dragon's cast button replaces the ability description.
    if (show_ok
            && this_army->get_controlling_side()
                   == gpCombatManager->currControl
            && this_army->armyType == eCreatureFaerieDragon
            && stackTraits->m_numSpells > 0
            && !gpCombatManager->InPlacementPhase) {
        Widgets.push_back(new bitmapBorder(
            74, 236, 48, 34, NO_WIDGET_ID,
            "Box46x32.pcx",
            widget::BITMAP_BORDER));
        Widgets.push_back(new type_func_button(
            75, 237, 48, 36, CAST_SPELL_ID,
            DATA_COMPGEN(0x0066ffd4, viewArmyCastButton, "icm005.def"), cast_spell));
    } else if (stackTraits->special_ability) {
        Widgets.push_back(new textWidget(
            20, 232, 192, 41, stackTraits->special_ability, "smalfont.fnt",
            font::WHITE, NO_WIDGET_ID, font::LEFT_JUSTIFIED));
    }

    for (widget** it = Widgets.begin(); it != Widgets.end(); ++it) {
        if (*it)
            AddWidget(*it, APPEND_PRIORITY);
        else
            MemError();
    }
}

VA_COMPGEN(0x005f3b20, 0x21, SCALAR_DELETING_DTOR, TViewArmyWindow)

// In the army view, apply the hero's bonuses to a local copy of the
// creature traits.
VA(0x005f3b50, 0x6B2)
DC_ADDRESS(0x190e78, 0x614)
MAC_ADDRESS(0x1ffd98, 0x4f8)
DC_LOC(140, 120)
TViewArmyWindow::TViewArmyWindow(const armyGroup& group, int iarmy,
                                 const hero* this_hero, const town* this_town,
                                 int x0, int y0, TCreatureType upgrade,
                                 bool show_dismiss,
                                 bool show_ok,
                                 bool hasAngelicAlliance)
    : CAdvPopup(x0, y0, 298, 311,
                SAVEBACK | DROP_SHADOW),
      ArmyType(group.armies[iarmy]),
      ArmySize(group.numTroops[iarmy]),
      ShowingOkButton(show_ok)
{
    if (!show_ok) {
        upgrade = eCreatureNone;
        show_dismiss = false;
    }
    Upgrade = upgrade;

    const TCreatureTypeTraits& typeTraits = akCreatureTypeTraits[ArmyType];
    TCreatureTypeTraits traits = typeTraits;

    Widgets.reserve(NWIDGETS);

    create_background_widget(this_hero);

    create_name_widget(GetArmyName(ArmyType));

    create_portrait_widget(traits.m_sprite_name,
                           gpGame->get_creature_alignment(ArmyType),
                           group.numTroops[iarmy]);

    if (this_hero)
        this_hero->applyCreatureStatBonuses(ArmyType, &traits);

    create_attack_widget(typeTraits.attackSkill, traits.attackSkill);
    create_defense_widget(typeTraits.defenseSkill, traits.defenseSkill);
    create_shots_widget(traits, traits.numShots, traits.numShots);
    create_damage_widget(traits, this_hero);
    create_hitpoints_widget(typeTraits.hitPoints, traits.hitPoints);
    create_speed_widget(typeTraits.speed, traits.speed);

    create_morale_widget(group.GetArmyMorale(
        iarmy, this_hero, this_town, MAGIC_TERRAIN_INVALID, hasAngelicAlliance, false));
    morale_help = group.get_morale_description(
        ArmyType, morale, this_hero, this_town,
        NULL, NULL, MAGIC_TERRAIN_INVALID, hasAngelicAlliance);

    // Retail bug: This luck is already cut to 3. When the bonuses add up to
    // more, the description lists the difference as an extra penalty.
    create_luck_widget(group.GetArmyLuck(iarmy, this_hero, this_town, MAGIC_TERRAIN_INVALID, true));
    luck_help = group.get_luck_description(
        ArmyType, luck, this_hero, this_town,
        NULL, NULL, MAGIC_TERRAIN_INVALID);

    if (show_ok)
        create_ok_widget();

    if (upgrade != eCreatureNone) {
        create_upgrade_widget();
        ShowingUpgradeButton = true;
    }
    if (show_dismiss) {
        create_dismiss_widget();
        ShowingDismissButton = true;
    }
    if (!show_dismiss && upgrade == eCreatureNone && traits.special_ability) {
        Widgets.push_back(new textWidget(
            20, 232, 192, 41, traits.special_ability, "smalfont.fnt",
            font::WHITE, NO_WIDGET_ID, font::LEFT_JUSTIFIED));
    }

    create_rollover_widget();

    for (int i = 0; i < NSPELLS; ++i) {
        Influence[i] = eSpellNone;
    }

    for (widget** it = Widgets.begin(); it != Widgets.end(); ++it) {
        if (*it)
            AddWidget(*it, APPEND_PRIORITY);
        else
            MemError();
    }

    if (upgrade != eCreatureNone) {
        long upgrade_cost[NUM_RESOURCES];
        get_upgrade_cost(ArmyType,
                         upgrade, ArmySize, upgrade_cost);
        for (int i = 0; i < NUM_RESOURCES; i++) {
            if (gpCurPlayer->resources[i] < upgrade_cost[i]) {
                WidgetSetStatus(UPGRADE_ID, widget::WIDGET_DIMMED);
                break;
            }
        }
    }
}

VA(0x005f4210, 0x3C1)
DC_ADDRESS(0x19148c, 0x1d2)
MAC_ADDRESS(0x200290, 0x2a4)
DC_LOC(274, 40)
TViewArmyWindow::TViewArmyWindow(TCreatureType army_type, int x0, int y0,
                                 bool show_ok)
    : CAdvPopup(x0, y0, 298, 311,
                SAVEBACK | DROP_SHADOW),
      ArmyType(army_type),
      ShowingUpgradeButton(false),
      ShowingDismissButton(false),
      ShowingOkButton(show_ok)
{
    const TCreatureTypeTraits* traits = &akCreatureTypeTraits[army_type];

    Widgets.reserve(NWIDGETS);

    create_background_widget(NULL);
    create_name_widget(traits->m_plural_name);

    create_portrait_widget(traits->m_sprite_name,
                           gpGame->get_creature_alignment(army_type), 0);

    create_attack_widget(traits->attackSkill, traits->attackSkill);
    create_defense_widget(traits->defenseSkill, traits->defenseSkill);
    create_shots_widget(*traits, traits->numShots, traits->numShots);
    create_damage_widget(*traits, NULL);
    create_hitpoints_widget(traits->hitPoints, traits->hitPoints);
    create_speed_widget(traits->speed, traits->speed);

    if (show_ok)
        create_ok_widget();

    if (traits->special_ability) {
        Widgets.push_back(new textWidget(
            20, 232, 192, 41, traits->special_ability, "smalfont.fnt",
            font::WHITE, NO_WIDGET_ID, font::LEFT_JUSTIFIED));
    }

    create_rollover_widget();

    for (int i = 0; i < NSPELLS; ++i) {
        Influence[i] = eSpellNone;
    }

    for (widget** it = Widgets.begin(); it != Widgets.end(); ++it) {
        if (*it)
            AddWidget(*it, APPEND_PRIORITY);
        else
            MemError();
    }
}

VA(0x005f45e0, 0xD5)
DC_ADDRESS(0x191660, 0x72)
MAC_ADDRESS(0x200534, 0xc4)
OD_ADDRESS(0x71b360, 0xc9)
DC_LOC(318, 3)
TViewArmyWindow::~TViewArmyWindow()
{
    for (widget** it = Widgets.begin(); it != Widgets.end(); ++it)
        delete *it;
}

VA(0x005f46c0, 0x12C)
DC_ADDRESS(0x1916d4, 0x8e)
MAC_ADDRESS(0x2005f8, 0x198)
OD_ADDRESS(0x71b460, 0x1d1)
DC_LOC(325, 37)
int TViewArmyWindow::convertID2HelpID(int id) const
{
    if (id < 0)
        return -1;

    int helpID;
    switch (id) {
    case NAME_ID:
        helpID = 0;
        break;
    case NUMBER_ID:
        helpID = 1;
        break;
    case ATTACK_LABEL_ID:
        helpID = 2;
        break;
    case ATTACK_ID:
        helpID = 2;
        break;
    case DEFENSE_LABEL_ID:
        helpID = 3;
        break;
    case DEFENSE_ID:
        helpID = 3;
        break;
    case SHOTS_LABEL_ID:
        helpID = 4;
        break;
    case SHOTS_ID:
        helpID = 4;
        break;
    case DAMAGE_LABEL_ID:
        helpID = 5;
        break;
    case DAMAGE_ID:
        helpID = 5;
        break;
    case HEALTH_LABEL_ID:
        helpID = 6;
        break;
    case HEALTH_ID:
        helpID = 6;
        break;
    case HEALTH_REMAINING_LABEL_ID:
        helpID = 7;
        break;
    case HEALTH_REMAINING_ID:
        helpID = 7;
        break;
    // This is the help for remaining health. It never shows, because the
    // speed value covers the whole label and answers for it.
    case SPEED_LABEL_ID:
        helpID = 7;
        break;
    case SPEED_ID:
        helpID = 8;
        break;
    case MORALE_ID:
        helpID = g_moraleHelpIndex;
        break;
    case LUCK_ID:
        helpID = g_luckHelpIndex;
        break;
    case AFFECTING_SPELLS_0_ID:
    case AFFECTING_SPELLS_1_ID:
    case AFFECTING_SPELLS_2_ID:
        helpID = 11;
        break;
    case DISMISS_ID:
        helpID = 12;
        break;
    case UPGRADE_ID:
        helpID = 13;
        break;
    case DIALOG_RETURN_OK:
        helpID = 14;
        break;
    // Retail bug: Row 15 is past the end of gViewArmyHelp. The two
    // pointers read by the handler belong to gMineDescriptions.
    case CAST_SPELL_ID:
        return 15;
    default:
        helpID = -1;
        break;
    }
    return helpID;
}

DC_ADDRESS(0x191764, 0x40)
MAC_ADDRESS(0x200790, 0x2c)
DC_LOC(366, 6)
void TViewArmyWindow::QuickView()
{
    gpWindowManager->DoQuickView(this);
}

VA(0x005f47f0, 0x5C)
DC_ADDRESS(0x1917a4, 0x60)
MAC_ADDRESS(0x2007bc, 0xa8)
OD_ADDRESS(0x71b6e0, 0x84)
DC_LOC(374, 20)
void TViewArmyWindow::DoModal()
{
    glTimers[GLOBAL_ANIMATION_TIMER_SLOT] =
        GameTime::Get() + VIEW_ARMY_DELAY;

    if (!gpCurPlayer->IsLocalHuman()) {
        widget* action = GetWidget(UPGRADE_ID);
        if (action)
            action->enable(false);
        action = GetWidget(DISMISS_ID);
        if (action)
            action->enable(false);
    }
    heroWindow::DoModal(false);
}

VA(0x005f4850, 0x7D7)
DC_ADDRESS(0x191804, 0x604)
MAC_ADDRESS(0x200864, 0x814)
DC_LOC(404, 205)
int TViewArmyWindow::WindowHandler(message& msg)
{
    DATA(0x0068c660) static int lastIMHoverID = NO_WIDGET_ID;

    PollSound();

    int result = CAdvPopup::WindowHandler(msg);
    if (result)
        return result;

    bool bExitFlag = false;
    if (msg.qualifier & MESSAGE_MODIFIER_RIGHT) {
        if (msg.codeX == widget::WIDGET_SELECT
            || msg.codeX == widget::WIDGET_RIGHT_SELECT) {
            int helpID = convertID2HelpID(msg.codeY);
            int resType = -1;
            std::string text;
            switch (helpID) {
            case g_moraleHelpIndex:
                if (morale > 0) {
                    text = format_string(cMoraleInfo[MORALE_LUCK_TEXT_FORMAT],
                                         cMoraleInfo[MORALE_LUCK_TEXT_GOOD]);
                    resType = RES_GOOD_MORALE;
                } else if (morale == 0) {
                    text = format_string(cMoraleInfo[MORALE_LUCK_TEXT_FORMAT],
                                         cMoraleInfo[MORALE_LUCK_TEXT_NEUTRAL]);
                    resType = RES_NEUTRAL_MORALE;
                } else {
                    text = format_string(cMoraleInfo[MORALE_LUCK_TEXT_FORMAT],
                                         cMoraleInfo[MORALE_LUCK_TEXT_BAD]);
                    resType = RES_BAD_MORALE;
                }
                if (morale_help.length() == 0)
                    text += cMoraleInfo[MORALE_NO_MODIFIERS];
                else
                    text += morale_help;
                break;
            case g_luckHelpIndex:
                if (luck > 0) {
                    text = format_string(cLuckInfo[MORALE_LUCK_TEXT_FORMAT],
                                         cLuckInfo[MORALE_LUCK_TEXT_GOOD]);
                    resType = RES_GOOD_LUCK;
                } else if (luck == 0) {
                    text = format_string(cLuckInfo[MORALE_LUCK_TEXT_FORMAT],
                                         cLuckInfo[MORALE_LUCK_TEXT_NEUTRAL]);
                    resType = RES_NEUTRAL_LUCK;
                } else {
                    text = format_string(cLuckInfo[MORALE_LUCK_TEXT_FORMAT],
                                         cLuckInfo[MORALE_LUCK_TEXT_BAD]);
                    resType = RES_BAD_LUCK;
                }
                if (luck_help.length() == 0)
                    text += cLuckInfo[LUCK_NO_MODIFIERS];
                else
                    text += luck_help;
                break;
            default:
                if (helpID >= 0)
                    text = gViewArmyHelp[helpID].RightClick;
                break;
            }
            if (text.length() > 0)
                NormalDialog(text.c_str(), NORMAL_DIALOG_POPUP,
                             DIALOG_CENTER, DIALOG_CENTER, resType, 0);
        }
    } else if (msg.id == MESSAGE_WIDGET) {
        switch (msg.codeX) {
        case widget::WIDGET_DESELECT:
            switch (msg.codeY) {
            case DIALOG_RETURN_OK:
                bExitFlag = true;
                break;
            case UPGRADE_ID: {
                long upgrade_cost[NUM_RESOURCES];
                int amount = 0;
                get_upgrade_cost(ArmyType, Upgrade,
                                 ArmySize, upgrade_cost);
                int resource;
                for (resource = GOLD - 1; resource >= WOOD; resource--) {
                    if (upgrade_cost[resource] > 0)
                        break;
                }
                if (resource >= 0)
                    amount = upgrade_cost[resource];
                NormalDialog((*GameText)[GENERAL_TEXT_UPGRADE_ARMY_PROMPT],
                             NORMAL_DIALOG_YESNO, DIALOG_CENTER, DIALOG_CENTER,
                             GOLD, upgrade_cost[GOLD], resource, amount);
                if (gpWindowManager->dialogReturn == DIALOG_RETURN_ACCEPT)
                    bExitFlag = true;
                break;
            }
            case DISMISS_ID:
                NormalDialog((*GameText)[GENERAL_TEXT_DISMISS_ARMY_PROMPT],
                             NORMAL_DIALOG_YESNO);
                if (gpWindowManager->dialogReturn == DIALOG_RETURN_ACCEPT)
                    bExitFlag = true;
                break;
            }
            break;
        }
    } else if (msg.id == MESSAGE_MOUSE_MOVE) {
        int hoverID = findWidget(msg.mouseX, msg.mouseY);
        if (hoverID != lastIMHoverID) {
            const char* rollover = "";
            lastIMHoverID = hoverID;
            if (hoverID != NO_WIDGET_ID) {
                gpMouseManager->SetPointer(
                    mouseManager::DEFAULT_HOVER_POINTER, mouseManager::DEFAULT_SET);
                int helpID = convertID2HelpID(hoverID);
                if (helpID >= 0) {
                    if (hoverID >= AFFECTING_SPELLS_0_ID
                        && hoverID <= AFFECTING_SPELLS_2_ID
                        && Influence[hoverID - AFFECTING_SPELLS_0_ID] != eSpellNone) {
                        int slot = hoverID - AFFECTING_SPELLS_0_ID;
                        // These effects have no fixed turn count.
                        if (Influence[slot] == eSpellBind)
                            sprintf(gText,
                                    (*GameText)[GENERAL_TEXT_ARMY_SPELL_UNTIL_FORMAT],
                                    akSpellTraits[Influence[slot]].m_name,
                                    (*GameText)[GENERAL_TEXT_ARMY_SPELL_BIND]);
                        else if (Influence[slot] == eSpellBerserk)
                            sprintf(gText,
                                    (*GameText)[GENERAL_TEXT_ARMY_SPELL_UNTIL_FORMAT],
                                    akSpellTraits[Influence[slot]].m_name,
                                    (*GameText)[GENERAL_TEXT_ARMY_SPELL_BERSERK]);
                        else if (Influence[slot] == eSpellDisruptiveRay)
                            sprintf(gText,
                                    (*GameText)[GENERAL_TEXT_ARMY_SPELL_UNTIL_FORMAT],
                                    akSpellTraits[Influence[slot]].m_name,
                                    (*GameText)[GENERAL_TEXT_ARMY_SPELL_DISRUPTING_RAY]);
                        else
                            sprintf(gText,
                                    (*GameText)[GENERAL_TEXT_ARMY_SPELL_ROUNDS_FORMAT],
                                    akSpellTraits[Influence[slot]].m_name,
                                    Duration[slot]);
                        rollover = gText;
                    } else {
                        rollover = gViewArmyHelp[helpID].Rollover;
                    }
                }
            } else {
                gpMouseManager->SetPointer(
                    mouseManager::DEFAULT_ARROW_POINTER, mouseManager::DEFAULT_SET);
            }
            RolloverWidget->SetText(rollover);
            DrawWindow(false, ROLLOVER_ID, ROLLOVER_ID);
            gpWindowManager->UpdateScreen(RolloverWidget->x + x,
                                          RolloverWidget->y + y,
                                          RolloverWidget->width,
                                          RolloverWidget->height);
        }
    }

    if (bExitFlag) {
        msg.id = MESSAGE_WIDGET;
        gpWindowManager->dialogReturn = msg.codeY;
        msg.codeY = widget::WIDGET_END_DIALOG;
        msg.codeX = widget::WIDGET_END_DIALOG;
        return MESSAGE_DISPATCH_FORWARD;
    }

    if (GameTime::IsPast(glTimers[GLOBAL_ANIMATION_TIMER_SLOT])) {
        if (IsSiegeWeapon(ArmyType)) {
            SpriteWidget->NextRandomSiegeEngineFrame();
        } else {
            SpriteWidget->NextRandomFrame();
        }
        DrawWindow(true);
        glTimers[GLOBAL_ANIMATION_TIMER_SLOT] =
            GameTime::NextFrameTime(
                glTimers[GLOBAL_ANIMATION_TIMER_SLOT],
                VIEW_ARMY_DELAY);
    }
    return MESSAGE_DISPATCH_CONSUME;
}

VA(0x005f5030, 0x2B)
MAC_ADDRESS(0x201078, 0x40)
OD_ADDRESS(0x71c280, 0x4f)
int TViewArmyWindow::cast_spell(message& msg)
{
    if (msg.codeX == widget::WIDGET_DESELECT
            && !(msg.qualifier & MESSAGE_MODIFIER_RIGHT)) {
        msg.id = MESSAGE_WIDGET;
        msg.codeX = widget::WIDGET_END_DIALOG;
        msg.codeY = TViewArmyWindow::CAST_SPELL_ID;
        return MESSAGE_DISPATCH_FORWARD;
    }
    return 0;
}

DC_ADDRESS(0x191e08, 0xc2)
MAC_ADDRESS(0x2010b8, 0x118)
DC_LOC(617, 10)
void TViewArmyWindow::create_background_widget(const hero* this_hero)
{
    bitmapBorder* plate = new bitmapBorder(
        0, 0, 298, 311, BACKGROUND_ID,
        DATA_COMPGEN(0x0068c698, viewArmyPlate, "CrStkPU.pcx"),
        widget::BITMAP_BORDER);
    if (this_hero != NULL && this_hero->playerOwner >= 0)
        plate->SetPlayerPaletteColors(this_hero->playerOwner);
    else
        plate->SetPlayerPaletteColors(gpGame->GetLocalPlayerGamePos());
    Widgets.push_back(plate);
}

DC_ADDRESS(0x191ecc, 0x60)
MAC_ADDRESS(0x2011d0, 0xfc)
DC_LOC(635, 3)
void TViewArmyWindow::create_name_widget(const char* name)
{
    Widgets.push_back(new textWidget(
        20, 21, 258, 19, name, "smalfont.fnt",
        font::HEADING, NAME_ID,
        font::CENTER_JUSTIFIED | font::VERT_CENTER_JUSTIFIED));
}

VA(0x005f5060, 0x2D6)
DC_ADDRESS(0x191f2c, 0x154)
MAC_ADDRESS(0x2012cc, 0x27c)
OD_ADDRESS(0x71c4e0, 0x1b6)
DC_LOC(646, 17)
void TViewArmyWindow::create_portrait_widget(const char* sprite_name,
                                             TTownType town_type, int count)
{
    Widgets.push_back(new bitmapBorder(
        21, 48, 100, 130, SPRITE_BACKGROUND_ID,
        CreatureBackgroundNames[town_type + 1],
        widget::BITMAP_BORDER));

    SpriteWidget = new iconWidget(
        21, 48, 100, 130, SPRITE_ID, sprite_name, 0, cs_wait, false, 0,
        widget::ICON_WIDGET_CREATURE);
    Widgets.push_back(SpriteWidget);

    if (count > 0) {
        sprintf(gText, "%d", count);
        Widgets.push_back(new textWidget(
            21, 160, 100, 20, gText,
            DATA_COMPGEN(0x006700b4, viewArmyCountFont, "Verd10B.fnt"),
            font::WHITE, NUMBER_ID,
            font::RIGHT_JUSTIFIED | font::BOTTOM_JUSTIFIED));
    }
}

VA(0x005f5340, 0x28E)
DC_ADDRESS(0x192080, 0xde)
MAC_ADDRESS(0x201548, 0x1f0)
OD_ADDRESS(0x71c710, 0x153)
DC_LOC(671, 10)
void TViewArmyWindow::create_attack_widget(int normal_attack_skill,
                                           int current_attack_skill)
{
    Widgets.push_back(new textWidget(
        154, 48, 122, 17, gStatNames[ePriSkillAttack], "smalfont.fnt",
        font::PRIMARY, ATTACK_LABEL_ID, font::VERT_CENTER_JUSTIFIED));

    if (normal_attack_skill == current_attack_skill)
        sprintf(gText, "%d", normal_attack_skill);
    else
        sprintf(gText, "%d(%d)", normal_attack_skill, current_attack_skill);

    Widgets.push_back(new textWidget(
        154, 48, 122, 17, gText, "smalfont.fnt",
        font::PRIMARY, ATTACK_ID,
        font::RIGHT_JUSTIFIED | font::VERT_CENTER_JUSTIFIED));
}

VA(0x005f55d0, 0x28E)
DC_ADDRESS(0x192160, 0x10c)
MAC_ADDRESS(0x201738, 0x1f0)
OD_ADDRESS(0x71c8c0, 0x153)
DC_LOC(689, 10)
void TViewArmyWindow::create_defense_widget(int normal_defense_skill,
                                            int current_defense_skill)
{
    Widgets.push_back(new textWidget(
        154, 66, 122, 17, gStatNames[ePriSkillDefense], "smalfont.fnt",
        font::PRIMARY, DEFENSE_LABEL_ID, font::VERT_CENTER_JUSTIFIED));

    if (normal_defense_skill == current_defense_skill)
        sprintf(gText, "%d", normal_defense_skill);
    else
        sprintf(gText, "%d(%d)", normal_defense_skill,
                current_defense_skill);

    Widgets.push_back(new textWidget(
        154, 66, 122, 17, gText, "smalfont.fnt",
        font::PRIMARY, DEFENSE_ID,
        font::RIGHT_JUSTIFIED | font::VERT_CENTER_JUSTIFIED));
}

// The hero's Attack skill multiplies both ends of a Ballista's damage range.
VA(0x005f5860, 0x2C2)
DC_ADDRESS(0x19226c, 0x154)
MAC_ADDRESS(0x201928, 0x270)
OD_ADDRESS(0x71ca70, 0x1ae)
DC_LOC(707, 20)
void TViewArmyWindow::create_damage_widget(const TCreatureTypeTraits& traits,
                                           const hero* our_hero)
{
    Widgets.push_back(new textWidget(
        154, 104, 122, 17,
        (*GameText)[GENERAL_TEXT_VIEW_ARMY_DAMAGE],
        "smalfont.fnt", font::PRIMARY, DAMAGE_LABEL_ID, font::VERT_CENTER_JUSTIFIED));

    int low = traits.damageLowBound;
    int high = traits.damageHighBound;
    if (our_hero != NULL && ArmyType == eCreatureBallista) {
        low *= our_hero->GetPrimarySkill(ePriSkillAttack) + 1;
        high *= our_hero->GetPrimarySkill(ePriSkillAttack) + 1;
    }

    if (low == high)
        sprintf(gText, "%d", low);
    else
        sprintf(gText, DATA_COMPGEN(0x0068c6a4, viewArmyDamageRangeFormat,
                                    "%d - %d"),
                low, high);

    Widgets.push_back(new textWidget(
        154, 103, 122, 17, gText, "smalfont.fnt",
        font::PRIMARY, DAMAGE_ID,
        font::RIGHT_JUSTIFIED | font::VERT_CENTER_JUSTIFIED));
}

VA(0x005f5b30, 0x29D)
DC_ADDRESS(0x1923c0, 0xf0)
MAC_ADDRESS(0x201b98, 0x210)
OD_ADDRESS(0x71cc90, 0x16f)
DC_LOC(735, 13)
void TViewArmyWindow::create_shots_widget(const TCreatureTypeTraits& traits,
                                          int normal_shots, int current_shots)
{
    if (traits.attributes & creatureShootingArmy) {
        Widgets.push_back(new textWidget(
            154, 85, 122, 17,
            (*GameText)[GENERAL_TEXT_VIEW_ARMY_SHOTS],
            "smalfont.fnt", font::PRIMARY, SHOTS_LABEL_ID, font::VERT_CENTER_JUSTIFIED));

        if (normal_shots == current_shots)
            sprintf(gText, "%d", normal_shots);
        else
            sprintf(gText, "%d(%d)", normal_shots, current_shots);

        Widgets.push_back(new textWidget(
            154, 85, 122, 17, gText, "smalfont.fnt",
            font::PRIMARY, SHOTS_ID,
            font::RIGHT_JUSTIFIED | font::VERT_CENTER_JUSTIFIED));
    }
}

VA(0x005f5dd0, 0x297)
DC_ADDRESS(0x1924b0, 0x122)
MAC_ADDRESS(0x201da8, 0x204)
OD_ADDRESS(0x71ce60, 0x15e)
DC_LOC(756, 10)
void TViewArmyWindow::create_hitpoints_widget(int normal_hitpoints,
                                              int current_hitpoints)
{
    Widgets.push_back(new textWidget(
        154, 123, 122, 17,
        (*GameText)[GENERAL_TEXT_VIEW_ARMY_HEALTH],
        "smalfont.fnt", font::PRIMARY, HEALTH_LABEL_ID, font::VERT_CENTER_JUSTIFIED));

    if (normal_hitpoints == current_hitpoints)
        sprintf(gText, "%d", normal_hitpoints);
    else
        sprintf(gText, "%d(%d)", normal_hitpoints, current_hitpoints);

    Widgets.push_back(new textWidget(
        154, 123, 122, 17, gText, "smalfont.fnt",
        font::PRIMARY, HEALTH_ID,
        font::RIGHT_JUSTIFIED | font::VERT_CENTER_JUSTIFIED));
}

VA(0x005f6070, 0x27D)
DC_ADDRESS(0x1925d4, 0x100)
MAC_ADDRESS(0x201fac, 0x1e0)
OD_ADDRESS(0x71d020, 0x140)
DC_LOC(774, 7)
void TViewArmyWindow::create_hitpoints_left_widget(int hitpoints_left)
{
    Widgets.push_back(new textWidget(
        154, 142, 122, 17,
        (*GameText)[GENERAL_TEXT_VIEW_ARMY_HEALTH_REMAINING],
        "smalfont.fnt", font::PRIMARY, HEALTH_REMAINING_LABEL_ID, font::VERT_CENTER_JUSTIFIED));

    sprintf(gText, "%d", hitpoints_left);

    Widgets.push_back(new textWidget(
        154, 142, 122, 17, gText, "smalfont.fnt",
        font::PRIMARY, HEALTH_REMAINING_ID,
        font::RIGHT_JUSTIFIED | font::VERT_CENTER_JUSTIFIED));
}

VA(0x005f62f0, 0x2BE)
DC_ADDRESS(0x1926d4, 0x100)
MAC_ADDRESS(0x20218c, 0x240)
OD_ADDRESS(0x71d1b0, 0x186)
DC_LOC(789, 12)
void TViewArmyWindow::create_speed_widget(int normal_speed,
                                          int current_speed)
{
    Widgets.push_back(new textWidget(
        154, 161, 122, 17,
        (*GameText)[GENERAL_TEXT_VIEW_ARMY_SPEED],
        "smalfont.fnt", font::PRIMARY, SPEED_LABEL_ID, font::VERT_CENTER_JUSTIFIED));

    normal_speed = max(0, normal_speed);
    current_speed = max(0, current_speed);
    if (normal_speed == current_speed)
        sprintf(gText, "%d", normal_speed);
    else
        sprintf(gText, "%d(%d)", normal_speed, current_speed);

    Widgets.push_back(new textWidget(
        154, 161, 122, 17, gText, "smalfont.fnt",
        font::PRIMARY, SPEED_ID,
        font::RIGHT_JUSTIFIED | font::VERT_CENTER_JUSTIFIED));
}

DC_ADDRESS(0x1927d4, 0xb8)
MAC_ADDRESS(0x2023cc, 0x130)
DC_LOC(809, 6)
void TViewArmyWindow::create_morale_widget(int new_morale)
{
    morale = new_morale;
    Widgets.push_back(new iconWidget(
        23, 189, 42, 38, MORALE_ID,
        DATA_COMPGEN(0x0068c68c, viewArmyMoraleIcons, "imrl42.def"),
        limit(-MORALE_LUCK_LIMIT, morale, MORALE_LUCK_LIMIT)
            + MORALE_LUCK_NEUTRAL_FRAME));
}

DC_ADDRESS(0x19288c, 0x74)
MAC_ADDRESS(0x2024fc, 0x130)
DC_LOC(823, 5)
void TViewArmyWindow::create_luck_widget(int new_luck)
{
    luck = new_luck;
    Widgets.push_back(new iconWidget(
        77, 189, 42, 38, LUCK_ID,
        DATA_COMPGEN(0x0068c680, viewArmyLuckIcons, "ilck42.def"),
        limit(-MORALE_LUCK_LIMIT, luck, MORALE_LUCK_LIMIT)
            + MORALE_LUCK_NEUTRAL_FRAME));
}

// Show the three most recent spell effects.
VA(0x005f65b0, 0x2B5)
DC_ADDRESS(0x192900, 0x128)
MAC_ADDRESS(0x20262c, 0x1b0)
OD_ADDRESS(0x71d5a0, 0x1a9)
DC_LOC(837, 26)
void TViewArmyWindow::create_spell_influence_widgets(const army* this_army)
{
    int widgetX = 127;
    int widgetY = 186;
    int widgetWidth = ACTIVE_SPELL_ICON_WIDTH;
    int widgetHeight = ACTIVE_SPELL_ICON_HEIGHT;
    int widgetStep = 52;
    int widgetId = AFFECTING_SPELLS_0_ID;
    unsigned int spell = max(
        0, static_cast<int>(this_army->SpellInfluenceQueue.size()) - NSPELLS);

    for (int xp = 0; xp < NSPELLS; ++xp) {
        if (spell < this_army->SpellInfluenceQueue.size()) {
            Influence[xp] = this_army->SpellInfluenceQueue[spell];
            Duration[xp] = this_army->get_spell_time(Influence[xp]);
            Widgets.push_back(new iconWidget(
                widgetX, widgetY, widgetWidth, widgetHeight, widgetId,
                DATA_COMPGEN(0x006700a4, viewArmySpellIcons, "spellint.def"),
                Influence[xp] + ACTIVE_SPELL_FIRST_FRAME));
        } else {
            Influence[xp] = eSpellNone;
        }
        ++widgetId;
        ++spell;
        widgetX += widgetStep;
    }
}

VA(0x005f6870, 0x264)
DC_ADDRESS(0x192a28, 0xae)
MAC_ADDRESS(0x2027dc, 0x1c4)
OD_ADDRESS(0x71d7c0, 0x12b)
DC_LOC(873, 7)
void TViewArmyWindow::create_ok_widget()
{
    Widgets.push_back(new bitmapBorder(
        215, 237, BUTTON_BOX_WIDTH, BUTTON_BOX_HEIGHT, OK_BORDER_ID,
        DATA_COMPGEN(0x0067016c, viewArmyOkBorder, "Box64x30.pcx"),
        widget::BITMAP_BORDER));

    button* accept = new button(
        216, 238, DIALOG_BUTTON_WIDTH, DIALOG_BUTTON_HEIGHT, DIALOG_RETURN_OK,
        DATA_COMPGEN(0x0068c6ac, viewArmyOkButton, "iOKAY.def"));
    accept->set_hotkey(KEYCODE_ESCAPE);
    accept->set_hotkey(KEYCODE_ENTER);
    Widgets.push_back(accept);
}

VA(0x005f6ae0, 0x265)
DC_ADDRESS(0x192ad8, 0x66)
MAC_ADDRESS(0x2029a0, 0x1ac)
OD_ADDRESS(0x71d940, 0x118)
DC_LOC(889, 5)
void TViewArmyWindow::create_upgrade_widget()
{
    Widgets.push_back(new bitmapBorder(
        74, 236, 48, 34, NO_WIDGET_ID,
        DATA_COMPGEN(0x0068c664, viewArmySmallActionBorder, "Box46x32.pcx"),
        widget::BITMAP_BORDER));

    button* upgrade = new button(
        75, 237, 46, 32, UPGRADE_ID,
        DATA_COMPGEN(0x00660134, viewArmyUpgradeButton, "iViewCr.def"));
    upgrade->set_hotkey(KEYCODE_U);
    Widgets.push_back(upgrade);
}

VA(0x005f6d50, 0x265)
DC_ADDRESS(0x192b40, 0x9c)
MAC_ADDRESS(0x202b4c, 0x1ac)
OD_ADDRESS(0x71daa0, 0x118)
DC_LOC(903, 5)
void TViewArmyWindow::create_dismiss_widget()
{
    Widgets.push_back(new bitmapBorder(
        19, 236, 48, 34, NO_WIDGET_ID,
        "Box46x32.pcx",
        widget::BITMAP_BORDER));

    button* dismiss = new button(
        20, 237, 46, 32, DISMISS_ID,
        DATA_COMPGEN(0x00660124, viewArmyDismissButton, "iViewCr2.def"));
    dismiss->set_hotkey(KEYCODE_D);
    Widgets.push_back(dismiss);
}

DC_ADDRESS(0x192bdc, 0x78)
MAC_ADDRESS(0x202cf8, 0xec)
DC_LOC(917, 4)
void TViewArmyWindow::create_rollover_widget()
{
    RolloverWidget = new bitmapBackedTextWidget(
        7, 285, 284, 19, NULL, "smalfont.fnt",
        DATA_COMPGEN(0x0068c674, viewArmyRolloverBack, "VARBack.pcx"),
        font::PRIMARY, ROLLOVER_ID, font::CENTER_JUSTIFIED, widget::TEXT_WIDGET);
    Widgets.push_back(RolloverWidget);
}

VA_COMPGEN(0x00404860, 0x210, BASIC_STRING_ASSIGN_STR, char)

VA_COMPGEN(0x00404bc0, 0x06, BASIC_STRING_MAX_SIZE, char)

VA_COMPGEN(0x00404ce0, 0xD8, BASIC_STRING_SPLIT, char)
