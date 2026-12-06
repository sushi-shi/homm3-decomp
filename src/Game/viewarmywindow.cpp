#include "text.h"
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

// The body is `if (msg->codeX == 13 && !(msg->qualifier & 0x200)) {
// msg->id = MESSAGE_WIDGET; msg->codeX = 10; msg->codeY = OK_ID; return
// MESSAGE_DISPATCH_FORWARD; } return 0;`. DECLARED ONLY - defining it
// would put an unpaired function in this object.
int viewArmyCastSpellHandler(message& msg);

// The two rows of convertID2HelpID's compact 0..15 domain that
// WindowHandler builds text for instead of reading HELP.TXT.
const int g_moraleHelpIndex = 9;
const int g_luckHelpIndex = 10;

// InitializeHelpText fills fifteen rows. gMineDescriptions begins
// immediately afterward.

// Rows 0/1/2 are the positive/neutral/negative descriptor and row 3 is
// the carrier format both describers hand to format_string; the high
// row is the "nothing is modifying this" fallback used when the popup's
// own describer string came back empty. kb.cpp's standalone morale and
// luck describers read the SAME rows at the same offsets with the same
// format_string/append shape, which is what fixes both bases and both
// roles.

// The single-stack popup: one army's whole record laid out over the
// 298x311 CrStkPU.pcx plate.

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
                           static_cast<TTownType>(stackTraits->townType), this_army->numTroops);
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
    const town* ourTown = NULL;
    hero* enemy_hero = gpCombatManager->Heroes[1 - side];
    armyGroup* group = gpCombatManager->ArmyGroups[side];
    armyGroup* enemies = gpCombatManager->ArmyGroups[1 - side];
    unsigned char groupAlignments = gpCombatManager->m_hasAngelicAlliance[side];
    if (side == 1)
        ourTown = gpCombatManager->combatTown;
    morale_help += group->get_morale_description(
        ArmyType, getMorale(), this_hero, ourTown,
        enemy_hero, enemies, gpCombatManager->m_magicTerrain,
        groupAlignments);

    create_luck_widget(this_army->GetLuck(false));
    int currentLuck = getLuck();
    luck_help += group->get_luck_description(
        ArmyType, currentLuck, this_hero, ourTown,
        enemy_hero, enemies, gpCombatManager->m_magicTerrain);

    create_spell_influence_widgets(this_army);
    if (show_ok)
        create_ok_widget();

    // Complete places the rollover before the Faerie Dragon action slot.
    create_rollover_widget();

    // The bottom-left action slot: the Faerie Dragon's own cast button
    // when it is this side's turn and the stack still has its spell,
    // otherwise the creature's special-ability blurb.
    if (show_ok
            && this_army->get_controlling_side()
                   == gpCombatManager->currControl
            && this_army->armyType == eCreatureFaerieDragon
            && stackTraits->m_hasSpell > 0
            && !gpCombatManager->InPlacementPhase) {
        Widgets.push_back(new bitmapBorder(
            74, 236, 48, 34, -1,
            "Box46x32.pcx",
            0x800));
        Widgets.push_back(new type_func_button(
            75, 237, 48, 36, OK_ID,
            "icm005.def",
            viewArmyCastSpellHandler, 0, 1));
    } else if (stackTraits->special_ability) {
        Widgets.push_back(new textWidget(
            20, 232, 192, 41, stackTraits->special_ability, "smalfont.fnt",
            font::WHITE, -1, font::LEFT_JUSTIFIED, 0, 8));
    }

    for (widget** it = Widgets.begin(); it != Widgets.end(); ++it) {
        if (*it)
            AddWidget(*it, -1);
        else
            MemError();
    }
}

// The background's recorded palette-call arms and the morale/luck helpers'
// owning member stores are positive source facts.
//
// Three things separate it from the one-army constructor:
//  * Every "modified" column then reads the copy while its "base" column
//    reads the table row through the cached pointer.
//  * ShowingUpgradeButton and ShowingDismissButton are NOT in the mem-init
//    list - each is set to 1 only inside the branch that creates its
//    button. Only ShowingOkButton is initialised.
//  * `Upgrade` is written from the BODY, because the !show_ok early
//    clean-up rewrites its incoming value first.
TViewArmyWindow::TViewArmyWindow(armyGroup* group, int iarmy,
                                 const hero* this_hero, const town* this_town,
                                 int x0, int y0, int upgrade,
                                 bool show_dismiss,
                                 bool show_ok,
                                 unsigned char groupAlignments)
    : CAdvPopup(x0, y0, 298, 311,
                SAVEBACK | DROP_SHADOW),
      ArmyType(group->armies[iarmy]),
      ArmySize(group->numTroops[iarmy]),
      ShowingOkButton(show_ok)
{
    if (!show_ok) {
        upgrade = -1;
        show_dismiss = false;
    }
    Upgrade = upgrade;

    const TCreatureTypeTraits* typeTraits = &akCreatureTypeTraits[ArmyType];
    TCreatureTypeTraits traits = *typeTraits;

    Widgets.reserve(NWIDGETS);

    create_background_widget(this_hero);

    create_name_widget(GetArmyName(ArmyType, 2));

    int townType = gpGame->getAlignment(ArmyType);
    create_portrait_widget(traits.m_sprite_name, static_cast<TTownType>(townType),
                           group->numTroops[iarmy]);

    if (this_hero)
        this_hero->applyCreatureStatBonuses(ArmyType, &traits);

    create_attack_widget(typeTraits->attackSkill, traits.attackSkill);
    create_defense_widget(typeTraits->defenseSkill, traits.defenseSkill);
    create_shots_widget(traits, traits.numShots, traits.numShots);
    create_damage_widget(traits, this_hero);
    create_hitpoints_widget(typeTraits->hitPoints, traits.hitPoints);
    create_speed_widget(typeTraits->speed, traits.speed);

    create_morale_widget(group->GetArmyMorale(
        iarmy, this_hero, this_town, -1, groupAlignments, false));
    morale_help = group->get_morale_description(
        ArmyType, morale, this_hero, this_town,
        NULL, NULL, -1, groupAlignments);

    create_luck_widget(group->GetArmyLuck(iarmy, this_hero, this_town, -1, true));
    luck_help = group->get_luck_description(
        ArmyType, luck, this_hero, this_town,
        NULL, NULL, -1);

    if (show_ok)
        create_ok_widget();

    if (upgrade != -1) {
        create_upgrade_widget();
        ShowingUpgradeButton = true;
    }
    if (show_dismiss) {
        create_dismiss_widget();
        ShowingDismissButton = true;
    } else if (upgrade == -1 && traits.special_ability) {
        Widgets.push_back(new textWidget(
            20, 232, 192, 41, traits.special_ability, "smalfont.fnt",
            font::WHITE, -1, font::LEFT_JUSTIFIED, 0, 8));
    }

    create_rollover_widget();

    for (int i = 0; i < 3; ++i) {
        Influence[i] = -1;
    }

    for (widget** it = Widgets.begin(); it != Widgets.end(); ++it) {
        if (*it)
            AddWidget(*it, -1);
        else
            MemError();
    }

    // The upgrade button greys itself out when the player cannot pay.
    if (upgrade != -1) {
        long upgrade_cost[NUM_RESOURCES];
        get_upgrade_cost(ArmyType,
                         TCreatureType(upgrade), ArmySize, upgrade_cost);
        for (int i = 0; i < NUM_RESOURCES; i++) {
            if (gpCurPlayer->resources[i] < upgrade_cost[i]) {
                WidgetSetStatus(UPGRADE_ID, widget::WIDGET_DIMMED);
                break;
            }
        }
    }
}

TViewArmyWindow::TViewArmyWindow(int army_type, int x0, int y0,
                                 bool show_ok)
    : CAdvPopup(x0, y0, 298, 311,
                SAVEBACK | DROP_SHADOW),
      ArmyType(TCreatureType(army_type)),
      ShowingUpgradeButton(false),
      ShowingDismissButton(false),
      ShowingOkButton(show_ok)
{
    const TCreatureTypeTraits* traits = &akCreatureTypeTraits[army_type];

    Widgets.reserve(NWIDGETS);

    // No hero owns a bare creature type, so the plate takes the local
    // player's colours unconditionally.
    create_background_widget(NULL);
    create_name_widget(traits->m_plural_name);

    int townType = gpGame->getAlignment(army_type);
    create_portrait_widget(traits->m_sprite_name, static_cast<TTownType>(townType), 0);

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
            font::WHITE, -1, font::LEFT_JUSTIFIED, 0, 8));
    }

    create_rollover_widget();

    int i;
    for (i = 0; i < static_cast<int>(sizeof(Influence) / sizeof(Influence[0])); ++i)
        Influence[i] = -1;

    for (widget** it = Widgets.begin(); it != Widgets.end(); ++it) {
        if (*it)
            AddWidget(*it, -1);
        else
            MemError();
    }
}

TViewArmyWindow::~TViewArmyWindow()
{
    for (widget** it = Widgets.begin(); it != Widgets.end(); ++it) {
        if (*it)
            delete *it;
    }
}

int TViewArmyWindow::convertID2HelpID(int id) const
{
    if (id < 0)
        return -1;

    switch (id) {
    case NAME_ID: return 0;
    case NUMBER_ID: return 1;
    case ATTACK_LABEL_ID: return 2;
    case ATTACK_ID: return 2;
    case DEFENSE_LABEL_ID: return 3;
    case DEFENSE_ID: return 3;
    case SHOTS_LABEL_ID: return 4;
    case SHOTS_ID: return 4;
    case DAMAGE_LABEL_ID: return 5;
    case DAMAGE_ID: return 5;
    case HEALTH_LABEL_ID: return 6;
    case HEALTH_ID: return 6;
    case HEALTH_REMAINING_LABEL_ID: return 7;
    case HEALTH_REMAINING_ID: return 7;
    case SPEED_LABEL_ID: return 7;  // Retail bug: SPEED_ID's row is 8.
    case SPEED_ID: return 8;
    case MORALE_ID: return 9;
    case LUCK_ID: return 10;
    case AFFECTING_SPELLS_0_ID: return 11;
    case AFFECTING_SPELLS_1_ID: return 11;
    case AFFECTING_SPELLS_2_ID: return 11;
    case DISMISS_ID: return 12;
    case UPGRADE_ID: return 13;
    case ACCEPT_ID: return 14;
    case OK_ID: return 15;
    default: return -1;
    }
}

// HillFortWindow's right-click path invokes the common quick-view wrapper.
void TViewArmyWindow::QuickView()
{
    gpWindowManager->DoQuickView(this);
}

void TViewArmyWindow::DoModal()
{
    glTimers[GLOBAL_ADVENTURE_ANIMATION_TIMER_SLOT] =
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

// The popup's whole input surface, in three arms over one message:
// right-click help, the three action buttons, and the rollover strip -
// with the creature sprite's animation step as the unconditional tail.
//
// The rollover arm's one special case is a spell icon: for the three
// spells whose effect has no turn count (Bind, Berserk, Disrupting Ray)
// the strip gets a fixed descriptor instead of Duration.
//
// On Windows the help-text stores use assign, the rollover spell is a const
// reference to its Influence slot, and the dialog/rollover texts call
// GetText directly.
int TViewArmyWindow::WindowHandler(message& msg)
{
    static int lastIMHoverID = -1;

    bool bExitFlag;
    PollSound();

    int result = CAdvPopup::WindowHandler(msg);
    if (result)
        return result;

    bExitFlag = false;
    if (msg.qualifier & MESSAGE_MODIFIER_RIGHT) {
        if (msg.codeX == widget::WIDGET_SELECT
            || msg.codeX == widget::WIDGET_RIGHT_SELECT) {
            int helpID = convertID2HelpID(msg.codeY);
            int resType = -1;
            std::string text;
            switch (helpID) {
            case g_moraleHelpIndex:
                if (morale > 0) {
                    text.assign(format_string(cMoraleInfo[3], cMoraleInfo[0]));
                    resType = RES_GOOD_MORALE;
                } else if (morale == 0) {
                    text.assign(format_string(cMoraleInfo[3], cMoraleInfo[1]));
                    resType = RES_NEUTRAL_MORALE;
                } else {
                    text.assign(format_string(cMoraleInfo[3], cMoraleInfo[2]));
                    resType = RES_BAD_MORALE;
                }
                if (morale_help.length() == 0)
                    text += cMoraleInfo[23];
                else
                    text += morale_help;
                break;
            case g_luckHelpIndex:
                if (luck > 0) {
                    text.assign(format_string(cLuckInfo[3], cLuckInfo[0]));
                    resType = RES_GOOD_LUCK;
                } else if (luck == 0) {
                    text.assign(format_string(cLuckInfo[3], cLuckInfo[1]));
                    resType = RES_NEUTRAL_LUCK;
                } else {
                    text.assign(format_string(cLuckInfo[3], cLuckInfo[2]));
                    resType = RES_BAD_LUCK;
                }
                if (luck_help.length() == 0)
                    text += cLuckInfo[18];
                else
                    text += luck_help;
                break;
            default:
                if (helpID >= 0)
                    text.assign(gViewArmyHelp[helpID].RightClick);
                break;
            }
            if (text.length() > 0)
                NormalDialog(text.c_str(), NORMAL_DIALOG_POPUP, -1, -1,
                             resType, 0, -1, 0, -1, 0, -1, 0);
        }
    } else if (msg.id == MESSAGE_WIDGET) {
        if (msg.codeX == widget::WIDGET_DESELECT) {
            switch (msg.codeY) {
            case UPGRADE_ID: {
                long upgrade_cost[NUM_RESOURCES];
                int amount;
                amount = 0;
                int upgradeType;
                upgradeType = Upgrade;
                get_upgrade_cost(ArmyType, TCreatureType(upgradeType),
                                 ArmySize, upgrade_cost);
                int resource;
                for (resource = 5; resource >= 0; resource--) {
                    if (upgrade_cost[resource] > 0)
                        break;
                }
                if (resource >= 0)
                    amount = upgrade_cost[resource];
                NormalDialog(GameText->GetText(GENERAL_TEXT_UPGRADE_ARMY_PROMPT),
                             NORMAL_DIALOG_YESNO, -1, -1, GOLD, upgrade_cost[GOLD],
                             resource, amount, -1, 0, -1, 0);
                if (gpWindowManager->dialogReturn == DIALOG_RETURN_ACCEPT)
                    bExitFlag = true;
                break;
            }
            case DISMISS_ID:
                NormalDialog(GameText->GetText(GENERAL_TEXT_DISMISS_ARMY_PROMPT),
                             NORMAL_DIALOG_YESNO, -1, -1, -1, 0, -1, 0, -1, 0, -1, 0);
                if (gpWindowManager->dialogReturn == DIALOG_RETURN_ACCEPT)
                    bExitFlag = true;
                break;
            case ACCEPT_ID:
                bExitFlag = true;
                break;
            }
        }
    } else if (msg.id == MESSAGE_MOUSE_MOVE) {
        int hoverID = findWidget(msg.mouseX, msg.mouseY);
        if (hoverID != lastIMHoverID) {
            const char* rollover = "";
            lastIMHoverID = hoverID;
            if (hoverID != -1) {
                gpMouseManager->SetPointer(1, mouseManager::DEFAULT_SET);
                int helpID = convertID2HelpID(hoverID);
                if (helpID >= 0) {
                    if (hoverID >= AFFECTING_SPELLS_0_ID
                        && hoverID <= AFFECTING_SPELLS_2_ID
                        && Influence[hoverID - AFFECTING_SPELLS_0_ID] != eSpellNone) {
                        const int& spell =
                            Influence[hoverID - AFFECTING_SPELLS_0_ID];
                        if (spell == eSpellBind)
                            sprintf(gText,
                                    GameText->GetText(GENERAL_TEXT_ARMY_SPELL_UNTIL_FORMAT),
                                    akSpellTraits[spell].m_name,
                                    GameText->GetText(GENERAL_TEXT_ARMY_SPELL_BIND));
                        else if (spell == eSpellBerserk)
                            sprintf(gText,
                                    GameText->GetText(GENERAL_TEXT_ARMY_SPELL_UNTIL_FORMAT),
                                    akSpellTraits[spell].m_name,
                                    GameText->GetText(GENERAL_TEXT_ARMY_SPELL_BERSERK));
                        else if (spell == eSpellDisruptingRay)
                            sprintf(gText,
                                    GameText->GetText(GENERAL_TEXT_ARMY_SPELL_UNTIL_FORMAT),
                                    akSpellTraits[spell].m_name,
                                    GameText->GetText(GENERAL_TEXT_ARMY_SPELL_DISRUPTING_RAY));
                        else
                            sprintf(gText,
                                    GameText->GetText(GENERAL_TEXT_ARMY_SPELL_ROUNDS_FORMAT),
                                    akSpellTraits[spell].m_name,
                                    Duration[hoverID - AFFECTING_SPELLS_0_ID]);
                        rollover = gText;
                    } else {
                        rollover = gViewArmyHelp[helpID].Rollover;
                    }
                }
            } else {
                gpMouseManager->SetPointer(0, mouseManager::DEFAULT_SET);
            }
            RolloverWidget->SetText(rollover);
            DrawWindow(false, ROLLOVER_ID, ROLLOVER_ID);
            gpWindowManager->UpdateScreen(x + RolloverWidget->x,
                                          y + RolloverWidget->y,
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

    if (GameTime::IsPast(glTimers[GLOBAL_ADVENTURE_ANIMATION_TIMER_SLOT])) {
        if (IsSiegeWeapon(ArmyType)) {
            SpriteWidget->NextRandomSiegeEngineFrame();
        } else {
            SpriteWidget->NextRandomFrame();
        }
        DrawWindow(true, heroWindow::MIN_WIDGET_ID, heroWindow::MAX_WIDGET_ID);
        glTimers[GLOBAL_ADVENTURE_ANIMATION_TIMER_SLOT] =
            GameTime::NextFrameTime(
                glTimers[GLOBAL_ADVENTURE_ANIMATION_TIMER_SLOT],
                VIEW_ARMY_DELAY);
    }
    return MESSAGE_DISPATCH_CONSUME;
}

int viewArmyCastSpellHandler(message& msg)
{
    if (msg.codeX == widget::WIDGET_DESELECT
            && !(msg.qualifier & MESSAGE_MODIFIER_RIGHT)) {
        msg.id = MESSAGE_WIDGET;
        msg.codeX = widget::WIDGET_END_DIALOG;
        msg.codeY = TViewArmyWindow::OK_ID;
        return MESSAGE_DISPATCH_FORWARD;
    }
    return 0;
}

void TViewArmyWindow::create_background_widget(const hero* this_hero)
{
    bitmapBorder* plate = new bitmapBorder(
        0, 0, 298, 311, BACKGROUND_ID,
        "CrStkPU.pcx",
        0x800);
    if (this_hero != NULL && this_hero->playerOwner >= 0) {
        plate->SetPlayerPaletteColors(this_hero->playerOwner);
    } else {
        plate->SetPlayerPaletteColors(gpGame->GetLocalPlayerGamePos());
    }
    Widgets.push_back(plate);
}

void TViewArmyWindow::create_name_widget(const char* name)
{
    Widgets.push_back(new textWidget(
        20, 21, 258, 19, name, "smalfont.fnt",
        font::HEADING, NAME_ID,
        font::CENTER_JUSTIFIED | font::VERT_CENTER_JUSTIFIED, 0, 8));
}

// The creature portrait: the town-alignment backdrop, the creature's own
// animated sprite kept in SpriteWidget, and the stack size printed under
// them in the popup's one Verd10B row. The count line is suppressed for an
// empty slot.
void TViewArmyWindow::create_portrait_widget(const char* sprite_name,
                                             TTownType town_type, int count)
{
    Widgets.push_back(new bitmapBorder(
        21, 48, 100, 130, SPRITE_BACKGROUND_ID,
        CreatureBackgroundNames[town_type + 1],
        0x800));

    SpriteWidget = new iconWidget(
        21, 48, 100, 130, SPRITE_ID, sprite_name, 0, 2, false, 0,
        iconWidget::ICON_STYLE_CREATURE);
    Widgets.push_back(SpriteWidget);

    if (count > 0) {
        sprintf(gText, "%d", count);
        Widgets.push_back(new textWidget(
            21, 160, 100, 20, gText,
            "Verd10B.fnt",
            font::WHITE, NUMBER_ID,
            font::RIGHT_JUSTIFIED | font::BOTTOM_JUSTIFIED, 0, 8));
    }
}

void TViewArmyWindow::create_attack_widget(int normal_attack_skill,
                                           int current_attack_skill)
{
    Widgets.push_back(new textWidget(
        154, 48, 122, 17, gStatNames[0], "smalfont.fnt",
        font::PRIMARY, ATTACK_LABEL_ID, font::VERT_CENTER_JUSTIFIED, 0, 8));

    if (normal_attack_skill == current_attack_skill)
        sprintf(gText, "%d", normal_attack_skill);
    else
        sprintf(gText, "%d(%d)", normal_attack_skill, current_attack_skill);

    Widgets.push_back(new textWidget(
        154, 48, 122, 17, gText, "smalfont.fnt",
        font::PRIMARY, ATTACK_ID,
        font::RIGHT_JUSTIFIED | font::VERT_CENTER_JUSTIFIED, 0, 8));
}

void TViewArmyWindow::create_defense_widget(int normal_defense_skill,
                                            int current_defense_skill)
{
    Widgets.push_back(new textWidget(
        154, 66, 122, 17, gStatNames[1], "smalfont.fnt",
        font::PRIMARY, DEFENSE_LABEL_ID, font::VERT_CENTER_JUSTIFIED, 0, 8));

    if (normal_defense_skill == current_defense_skill)
        sprintf(gText, "%d", normal_defense_skill);
    else
        sprintf(gText, "%d(%d)", normal_defense_skill,
                current_defense_skill);

    Widgets.push_back(new textWidget(
        154, 66, 122, 17, gText, "smalfont.fnt",
        font::PRIMARY, DEFENSE_ID,
        font::RIGHT_JUSTIFIED | font::VERT_CENTER_JUSTIFIED, 0, 8));
}

// The damage row prints a single number when the creature's low and high
// bounds agree and a "low - high" range otherwise. The one creature whose
// damage is not the table's is the BALLISTA: its bounds are scaled by the
// wielding hero's Attack skill, which is why the builder takes a hero at
// all. Both `+ 1` factors use the hero's Attack skill.
void TViewArmyWindow::create_damage_widget(const TCreatureTypeTraits& traits,
                                           const hero* our_hero)
{
    Widgets.push_back(new textWidget(
        154, 104, 122, 17,
        (*GameText)[GENERAL_TEXT_VIEW_ARMY_DAMAGE],
        "smalfont.fnt", font::PRIMARY, DAMAGE_LABEL_ID,
        font::VERT_CENTER_JUSTIFIED, 0, 8));

    int low = traits.damageLowBound;
    int high = traits.damageHighBound;
    if (our_hero != NULL && ArmyType == eCreatureBallista) {
        low *= our_hero->GetPrimarySkill(ePriSkillAttack) + 1;
        high *= our_hero->GetPrimarySkill(ePriSkillAttack) + 1;
    }

    if (low == high)
        sprintf(gText, "%d", low);
    else
        sprintf(gText, "%d - %d",
                low, high);

    Widgets.push_back(new textWidget(
        154, 103, 122, 17, gText, "smalfont.fnt",
        font::PRIMARY, DAMAGE_ID,
        font::RIGHT_JUSTIFIED | font::VERT_CENTER_JUSTIFIED, 0, 8));
}

// The ammunition row exists only for a shooter: a melee stack gets neither
// the label nor the count. Inside, the base/modified pair is the same
// presentation the primary skills use, on one shared y.
void TViewArmyWindow::create_shots_widget(const TCreatureTypeTraits& traits,
                                          int normal_shots, int current_shots)
{
    if (traits.attributes & creatureShootingArmy) {
        Widgets.push_back(new textWidget(
            154, 85, 122, 17,
            (*GameText)[GENERAL_TEXT_VIEW_ARMY_SHOTS],
            "smalfont.fnt", font::PRIMARY, SHOTS_LABEL_ID,
            font::VERT_CENTER_JUSTIFIED, 0, 8));

        if (normal_shots == current_shots)
            sprintf(gText, "%d", normal_shots);
        else
            sprintf(gText, "%d(%d)", normal_shots, current_shots);

        Widgets.push_back(new textWidget(
            154, 85, 122, 17, gText, "smalfont.fnt",
            font::PRIMARY, SHOTS_ID,
            font::RIGHT_JUSTIFIED | font::VERT_CENTER_JUSTIFIED, 0, 8));
    }
}

void TViewArmyWindow::create_hitpoints_widget(int normal_hitpoints,
                                              int current_hitpoints)
{
    Widgets.push_back(new textWidget(
        154, 123, 122, 17,
        (*GameText)[GENERAL_TEXT_VIEW_ARMY_HEALTH],
        "smalfont.fnt", font::PRIMARY, HEALTH_LABEL_ID,
        font::VERT_CENTER_JUSTIFIED, 0, 8));

    if (normal_hitpoints == current_hitpoints)
        sprintf(gText, "%d", normal_hitpoints);
    else
        sprintf(gText, "%d(%d)", normal_hitpoints, current_hitpoints);

    Widgets.push_back(new textWidget(
        154, 123, 122, 17, gText, "smalfont.fnt",
        font::PRIMARY, HEALTH_ID,
        font::RIGHT_JUSTIFIED | font::VERT_CENTER_JUSTIFIED, 0, 8));
}

void TViewArmyWindow::create_hitpoints_left_widget(int hitpoints_left)
{
    Widgets.push_back(new textWidget(
        154, 142, 122, 17,
        (*GameText)[GENERAL_TEXT_VIEW_ARMY_HEALTH_REMAINING],
        "smalfont.fnt", font::PRIMARY, HEALTH_REMAINING_LABEL_ID,
        font::VERT_CENTER_JUSTIFIED, 0, 8));

    sprintf(gText, "%d", hitpoints_left);

    Widgets.push_back(new textWidget(
        154, 142, 122, 17, gText, "smalfont.fnt",
        font::PRIMARY, HEALTH_REMAINING_ID,
        font::RIGHT_JUSTIFIED | font::VERT_CENTER_JUSTIFIED, 0, 8));
}

void TViewArmyWindow::create_speed_widget(int normal_speed,
                                          int current_speed)
{
    Widgets.push_back(new textWidget(
        154, 161, 122, 17,
        (*GameText)[GENERAL_TEXT_VIEW_ARMY_SPEED],
        "smalfont.fnt", font::PRIMARY, SPEED_LABEL_ID,
        font::VERT_CENTER_JUSTIFIED, 0, 8));

    normal_speed = max(0, normal_speed);
    current_speed = max(0, current_speed);
    if (normal_speed == current_speed)
        sprintf(gText, "%d", normal_speed);
    else
        sprintf(gText, "%d(%d)", normal_speed, current_speed);

    Widgets.push_back(new textWidget(
        154, 161, 122, 17, gText, "smalfont.fnt",
        font::PRIMARY, SPEED_ID,
        font::RIGHT_JUSTIFIED | font::VERT_CENTER_JUSTIFIED, 0, 8));
}

void TViewArmyWindow::create_morale_widget(int new_morale)
{
    morale = new_morale;
    Widgets.push_back(new iconWidget(
        23, 189, 42, 38, MORALE_ID,
        "imrl42.def",
        limit(-3, morale, 3) + 3, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));
}

void TViewArmyWindow::create_luck_widget(int new_luck)
{
    luck = new_luck;
    Widgets.push_back(new iconWidget(
        77, 189, 42, 38, LUCK_ID,
        "ilck42.def",
        limit(-3, luck, 3) + 3, 0, false, 0,
        iconWidget::ICON_STYLE_PLAIN));
}

void TViewArmyWindow::create_spell_influence_widgets(const army* this_army)
{
    int widgetX = 127;
    int widgetId = AFFECTING_SPELLS_0_ID;
    unsigned int spell = max(
        0, static_cast<int>(this_army->SpellInfluenceQueue.size()) - NSPELLS);

    for (int xp = 0; xp < NSPELLS; ++xp) {
        if (spell < this_army->SpellInfluenceQueue.size()) {
            Influence[xp] = this_army->SpellInfluenceQueue[spell];
            Duration[xp] = this_army->get_spell_time(SpellID(Influence[xp]));
            Widgets.push_back(new iconWidget(
                widgetX, 186, 48, 36, widgetId,
                "spellint.def",
                Influence[xp] + 1, 0, false, 0,
                iconWidget::ICON_STYLE_PLAIN));
        } else {
            Influence[xp] = eSpellNone;
        }
        ++widgetId;
        ++spell;
        widgetX += 52;
    }
}

void TViewArmyWindow::create_ok_widget()
{
    Widgets.push_back(new bitmapBorder(
        215, 237, 66, 32, OK_BORDER_ID,
        "Box64x30.pcx",
        0x800));

    button* accept = new button(
        216, 238, 64, 30, ACCEPT_ID,
        "iOKAY.def",
        0, 1, false, 0, 2);
    accept->set_hotkey(KEYCODE_ESCAPE);
    accept->set_hotkey(KEYCODE_ENTER);
    Widgets.push_back(accept);
}

void TViewArmyWindow::create_upgrade_widget()
{
    Widgets.push_back(new bitmapBorder(
        74, 236, 48, 34, -1,
        "Box46x32.pcx",
        0x800));

    button* upgrade = new button(
        75, 237, 46, 32, UPGRADE_ID,
        "iViewCr.def",
        0, 1, false, 0, 2);
    upgrade->set_hotkey(KEYCODE_U);
    Widgets.push_back(upgrade);
}

void TViewArmyWindow::create_dismiss_widget()
{
    Widgets.push_back(new bitmapBorder(
        19, 236, 48, 34, -1,
        "Box46x32.pcx",
        0x800));

    button* dismiss = new button(
        20, 237, 46, 32, DISMISS_ID,
        "iViewCr2.def",
        0, 1, false, 0, 2);
    dismiss->set_hotkey(KEYCODE_D);
    Widgets.push_back(dismiss);
}

void TViewArmyWindow::create_rollover_widget()
{
    RolloverWidget = new bitmapBackedTextWidget(
        7, 285, 284, 19, NULL, "smalfont.fnt",
        "VARBack.pcx",
        font::PRIMARY, ROLLOVER_ID, 1, 8);
    Widgets.push_back(RolloverWidget);
}
