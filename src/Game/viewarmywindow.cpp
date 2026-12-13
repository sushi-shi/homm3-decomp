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

// The Faerie Dragon's in-combat cast button handler, retail 0x5f5030
// (0x2b bytes, defined below): it turns the button's click into a
// CAST_SPELL_ID widget message.
int viewArmyCastSpellHandler(message& msg);

// The two rows of convertID2HelpID's compact 0..15 domain that
// WindowHandler builds text for instead of reading HELP.TXT.
const int g_moraleHelpIndex = 9;
const int g_luckHelpIndex = 10;

// InitializeHelpText fills fifteen rows at 0x6a7458. gMineDescriptions
// begins immediately afterward at 0x6a74d0. Retail's CAST_SPELL_ID -> 15 mapping
// below does not prove an additional help row; preserve that dispatch.

// Two ARRAYTXT.TXT runs text.obj's second loader (0x5b9cc0) fills with
// stride-4 char pointers: 42 rows from 0x6a57bc and 25 from 0x6a532c.
// Rows 0/1/2 are the positive/neutral/negative descriptor and row 3 is
// the carrier format both describers hand to format_string; the high
// row is the "nothing is modifying this" fallback used when the popup's
// own describer string came back empty. kb.cpp's standalone morale and
// luck describers (0x4f32a0 / 0x4f3540) read the SAME rows at the same
// offsets with the same format_string/append shape, which is what fixes
// both bases and both roles.

// The single-stack popup: one army's whole record laid out over the
// 298x311 CrStkPU.pcx plate. EH-bearing (`push -1 / push __ehhandler$ /
// fs:[0]`) with thirteen unwind states, one per live widget allocation
// plus the two std::string members and the two describer temporaries.

// The mem-init list is what puts retail's vptr store at 0x5f33f0, AFTER
// both string constructors and the three flag bytes: VC6 lays the list
// out in DECLARATION order and only then stores the vptr, so
// ArmyType/ArmySize land ahead of morale_help/luck_help and the three
// Showing* bytes behind them, exactly as retail has it. morale, luck
// and Upgrade are NOT in the list - the first two are written from the
// body just before their icon rows, and Upgrade is never written here
// at all.

// Remaining nested-inline/lifetime differences are not permission to
// manufacture compiler work. Earlier bounded controls: mem-init depth 1/2
// and reserve depth 1/2/3 do not reach the missing nested boundaries;
// reserve depth 0 instead loses its expansion. Pasting the five widget
// helpers scores 61.42, an alternate clamp 87.11, and a forwarding vector
// reserve 88.3837 while also harming the other constructors. Plain vector
// derivation is byte-flat. Dummy size/capacity expressions and dead calls
// were rejected, as was extracting an unproven action-slot helper (89.30).
// Keep the canonical helpers and actual string lifetime boundaries.

// Retail's named call sequence independently fixes controller for the
// background and damage, owner for morale. The old assignment/pinned
// operator= discussion was wrong for this battle constructor; the group
// constructor really does use assignment. No union is needed to work
// around a de-inlined enum adapter once the owning member is typed.
VA(0x005f3360, 0x7B5)
DC_ADDRESS(0x190abc, 0x3bc)
MAC_ADDRESS(0x1ff748, 0x650)  // direct caller + CrStkPU.pcx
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
    // The stack's OWN traits row is the copy embedded in army at +0x74
    // (army.h's sMonInfo slice); the table row is the unmodified one.
    const TCreatureTypeTraits* stackTraits = &this_army->sMonInfo;
    const TCreatureTypeTraits& traits =
        akCreatureTypeTraits[this_army->armyType];

    // At 97.20% (before the 2026-11-29 reorder noted below) every block,
    // reloc and call agreed, and the sole residual was one stack slot -
    // retail spills the shooting-attack max to [ebp-0x1c] where we use
    // [ebp-0x18]. Everything stored before it matched; that offset alone
    // does not prove another source local.
    // Unsuccessful isolated probes: hoisting `side`'s declaration (no change -
    // VC6 slots by first use, not declaration), `int shooting` (96.73,
    // and the divergence moves earlier), and an added early int (folded
    // away). DC types the traits local as a reference, which is adopted
    // above and is byte-neutral.
    // Complete adds this shooting predicate. Infer bool from canShoot
    // and the independently proven bool get_adjusted_attack formal, rather
    // than materializing an unsigned byte and normalizing it again at
    // the call. VC6 restores the retail call prefix (97.01 -> 97.20).
    bool shooting = this_army->can_shoot(NULL);
    int attack = this_army->get_adjusted_attack(NULL, shooting);
    int defense = this_army->get_adjusted_defense(NULL, true);
    if (shooting) {
        attack = max(attack, this_army->get_adjusted_attack(NULL, false));
    }

    Widgets.reserve(NWIDGETS);

    create_background_widget(this_army->get_controller());

    // DC line 70 calls army::GetName; its canonical inline definition owns
    // the singular/plural lookup and invalid-type fallback.
    create_name_widget(this_army->GetName());

    create_portrait_widget(stackTraits->m_sprite_name,
                           static_cast<TTownType>(stackTraits->townType), this_army->numTroops); /* HOMM3_ENUM_CAST_REVISION_BOUNDARY */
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
    unsigned char hasAngelicAlliance = gpCombatManager->m_hasAngelicAlliance[side];
    if (side == 1)
        ourTown = gpCombatManager->combatTown;
    // DC 81..86 fix side, owner, enemy hero, group, enemy group, alignment
    // byte; DC's town null-init row is 87. Declaring ourTown with the owner
    // gives retail's whole frame: town/alignment take the dead thisArmy/x0
    // homes and group shares the attack max temp's bin (97.48 -> 97.65).
    // The full DC order scores 97.20, alignment-first 97.48 (over 200 orders
    // measured).
    // 2026-11-29 (97.80 -> 99.02): the alignment byte precedes the ourTown
    // branch again, as DC lists them and as retail computes them (the byte
    // load sits between the side compare and its jne). The order with the
    // branch first had scored higher (97.80 against 97.65) only because the
    // morale description then read iMorale directly: retail holds that value
    // as an inlined getter's result (docs/vc6/regalloc.md, 3a-1), and with
    // getMorale() there the DC order is 98.57 and the branch-first order
    // 98.40.
    // 2026-12-06 (99.02 -> 100): the luck description takes a local read
    // before the call, and create_luck_widget limits the member directly.
    // Dreamcast line 102 reads the luck member (0x190d3a) on its own row
    // between create_luck_widget (line 100) and the description call (107);
    // morale has no such row. Retail loads the luck into EAX ahead of the
    // call's other arguments, as a named value is loaded. The local's name
    // is inferred. getLuck() directly as the argument is one more top-level
    // inline site and stops reserve's _Ucopy expanding (96.45); getLuck()
    // inside the limit with the local 98.47; a magic-terrain local 99.54.
    // Measured and rejected earlier: getMorale() or the parameter inside
    // create_morale_widget (98.38..98.54), the parameter inside
    // create_luck_widget (98.79).
    // DC lines 98/107 append the returned strings, and retail retains the
    // append calls. Complete reloads ArmyType for each added creature arg.
    morale_help += group->get_morale_description(
        ArmyType, getMorale(), this_hero, ourTown,
        enemy_hero, enemies, gpCombatManager->m_magicTerrain,
        hasAngelicAlliance);

    create_luck_widget(this_army->GetLuck(false));
    int currentLuck = getLuck();
    luck_help += group->get_luck_description(
        ArmyType, currentLuck, this_hero, ourTown,
        enemy_hero, enemies, gpCombatManager->m_magicTerrain);

    create_spell_influence_widgets(this_army);
    if (show_ok)
        create_ok_widget();

    // Complete places the rollover before the Faerie Dragon action slot;
    // retail calls this builder before the button/blurb branch. The older
    // DC rows 113/114 instead put its blurb before create_rollover_widget.
    // WindowHandler retains this widget to retarget its text.
    create_rollover_widget();

    // The bottom-left action slot: the Faerie Dragon's own cast button
    // when it is this side's turn and the stack still has its spell,
    // otherwise the creature's special-ability blurb.
    if (show_ok
            && this_army->get_controlling_side()
                   == gpCombatManager->currControl
            && this_army->armyType == eCreatureFaerieDragon
            && stackTraits->m_numSpells > 0
            && !gpCombatManager->InPlacementPhase) {
        Widgets.push_back(new bitmapBorder(
            74, 236, 48, 34, -1,
            "Box46x32.pcx",  // pooled with create_upgrade_widget's 0x68c664
            0x800));
        Widgets.push_back(new type_func_button(
            75, 237, 48, 36, CAST_SPELL_ID,
            DATA_COMPGEN(0x0066ffd4, viewArmyCastButton, "icm005.def"),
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

VA_COMPGEN(0x005f3b20, 0x21, SCALAR_DELETING_DTOR, TViewArmyWindow)

// The background's recorded palette-call arms and the morale/luck helpers'
// owning member stores are positive source facts. DC 229..232's counted
// influence loop has a braced body (coincident scopes at 231). DC records no
// widget-vector alias.
//
// The garrison/hero-screen popup: one slot of an armyGroup, shown with
// the owning hero's bonuses folded in and the upgrade/dismiss actions
// live. Three things separate it from the one-army constructor:
//  * the traits row is COPIED BY VALUE onto the frame so
//    hero::applyCreatureStatBonuses can fold the hero's own attack/defense
//    and artifacts into the copy without touching the table. Every
//    "modified" column then reads the copy while its "base" column reads
//    the table row through the cached pointer.
//  * ShowingUpgradeButton and ShowingDismissButton are NOT in the mem-init
//    list - each is set to 1 only inside the branch that creates its
//    button. Only ShowingOkButton is initialised.
//  * `Upgrade` is written from the BODY, because the !show_ok early
//    clean-up rewrites its incoming value first.
VA(0x005f3b50, 0x6B2)
DC_ADDRESS(0x190e78, 0x614)
MAC_ADDRESS(0x1ffd98, 0x4f8)  // vtable-store + builder call set + describer pair
DC_LOC(140, 120)
TViewArmyWindow::TViewArmyWindow(armyGroup* group, int iarmy,
                                 const hero* this_hero, const town* this_town,
                                 int x0, int y0, int upgrade,
                                 bool show_dismiss,
                                 bool show_ok,
                                 unsigned char hasAngelicAlliance)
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

    // DC line 159 passes the literal 2 to GetArmyName for a plural name.
    create_name_widget(GetArmyName(ArmyType, 2));

    int townType = gpGame->getAlignment(ArmyType);
    create_portrait_widget(traits.m_sprite_name, static_cast<TTownType>(townType), /* HOMM3_ENUM_CAST_REVISION_BOUNDARY */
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
        iarmy, this_hero, this_town, -1, hasAngelicAlliance, false));
    morale_help = group->get_morale_description(
        ArmyType, morale, this_hero, this_town,
        NULL, NULL, -1, hasAngelicAlliance);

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

    MEMSET_LOCAL(Influence, eSpellNone, sizeof(Influence), 3, i);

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

VA(0x005f4210, 0x3C1)
DC_ADDRESS(0x19148c, 0x1d2)
MAC_ADDRESS(0x200290, 0x2a4)
DC_LOC(274, 40)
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
    create_portrait_widget(traits->m_sprite_name, static_cast<TTownType>(townType), 0); /* HOMM3_ENUM_CAST_REVISION_BOUNDARY */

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
    MEMSET(Influence, eSpellNone, sizeof(Influence), i);

    for (widget** it = Widgets.begin(); it != Widgets.end(); ++it) {
        if (*it)
            AddWidget(*it, -1);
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
    case SPEED_LABEL_ID:  // Retail bug: SPEED_ID's row is 8.
        helpID = 7;
        break;
    case SPEED_ID:
        helpID = 8;
        break;
    case MORALE_ID:
        helpID = 9;
        break;
    case LUCK_ID:
        helpID = 10;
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
    case ACCEPT_ID:
        helpID = 14;
        break;
    case CAST_SPELL_ID:
        return 15;
    default:
        helpID = -1;
        break;
    }
    return helpID;
}

// HillFortWindow's right-click path invokes the common quick-view wrapper.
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
// DC lines 412/511-583 prove the shared exit flag. On Windows the help-text
// stores use assign, the rollover spell is a const reference to its
// Influence slot, and the dialog/rollover texts call GetText directly
// (the Dreamcast build uses operator=, TTextResource::operator[] and a
// copied spell value).
// The /Od SoD 3.1 build (0x71b790) has the Dreamcast's three spellings on
// Windows too: basic_string::operator=, TTextResource::operator[] at all
// nine lookups and no reference. They score 99.97 here (the tail's
// `add eax, esi` commutes), so the three exact spellings stay until what
// else differs is found.
VA(0x005f4850, 0x7D7)
DC_ADDRESS(0x191804, 0x604)
MAC_ADDRESS(0x200864, 0x814)  // direct caller + convertID2HelpID + help table
DC_LOC(404, 205)
int TViewArmyWindow::WindowHandler(message& msg)
{
    DATA(0x0068c660) static int lastIMHoverID = -1;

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
                        const SpellID& spell =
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

// Complete-only Faerie Dragon cast-button callback, the battle
// constructor's handler.
VA(0x005f5030, 0x2B)
MAC_ADDRESS(0x201078, 0x40)  // Complete-only callback: address taken by battle constructor
OD_ADDRESS(0x71c280, 0x4f)
int viewArmyCastSpellHandler(message& msg)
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

// DC records five separate helpers here at rows 617/635, 809/823 and 917;
// Mac retains calls to them in this order. All five are inlined in the
// constructors.
DC_ADDRESS(0x191e08, 0xc2)
MAC_ADDRESS(0x2010b8, 0x118)
DC_LOC(617, 10)
void TViewArmyWindow::create_background_widget(const hero* this_hero)
{
    bitmapBorder* plate = new bitmapBorder(
        0, 0, 298, 311, BACKGROUND_ID,
        DATA_COMPGEN(0x0068c698, viewArmyPlate, "CrStkPU.pcx"),
        0x800);
    // DC rows 620/622/623 give the two palette-call arms; SH4 merges the
    // final call. In the battle constructor, the shared ternary-call probe
    // changes the following widget insert/GetName schedules. These original
    // arms recover their retail instructions under VC6.
    if (this_hero != NULL && this_hero->playerOwner >= 0) {
        plate->SetPlayerPaletteColors(this_hero->playerOwner);
    } else {
        plate->SetPlayerPaletteColors(gpGame->GetLocalPlayerGamePos());
    }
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
        font::CENTER_JUSTIFIED | font::VERT_CENTER_JUSTIFIED, 0, 8));
}

// The creature portrait: the town-alignment backdrop, the creature's own
// animated sprite kept in SpriteWidget, and the stack size printed under
// them in the popup's one Verd10B row. The count line is suppressed for an
// empty slot.
// Keep caller integer domains separate and convert to TTownType at this
// recovered helper boundary.
VA(0x005f5060, 0x2D6)
DC_ADDRESS(0x191f2c, 0x154)
MAC_ADDRESS(0x2012cc, 0x27c)  // ctor call set + CrBkg table + Verd10B.fnt
OD_ADDRESS(0x71c4e0, 0x1b6)
DC_LOC(646, 17)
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
            DATA_COMPGEN(0x006700b4, viewArmyCountFont, "Verd10B.fnt"),
            font::WHITE, NUMBER_ID,
            font::RIGHT_JUSTIFIED | font::BOTTOM_JUSTIFIED, 0, 8));
    }
}

VA(0x005f5340, 0x28E)
DC_ADDRESS(0x192080, 0xde)
MAC_ADDRESS(0x201548, 0x1f0)  // widget IDs + primary-skill table + format literals
OD_ADDRESS(0x71c710, 0x153)
DC_LOC(671, 10)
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

VA(0x005f55d0, 0x28E)
DC_ADDRESS(0x192160, 0x10c)
MAC_ADDRESS(0x201738, 0x1f0)  // widget IDs + primary-skill table + format literals
OD_ADDRESS(0x71c8c0, 0x153)
DC_LOC(689, 10)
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
//
// DC 707 types traits as const TCreatureTypeTraits&, and row 708 calls
// TTextResource::operator[]; the shots helper has the same reference/accessor
// evidence at rows 735/738.
//
VA(0x005f5860, 0x2C2)
DC_ADDRESS(0x19226c, 0x154)
MAC_ADDRESS(0x201928, 0x270)  // widget IDs + text-record field + "%d - %d"
OD_ADDRESS(0x71ca70, 0x1ae)
DC_LOC(707, 20)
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
        sprintf(gText, DATA_COMPGEN(0x0068c6a4, viewArmyDamageRangeFormat,
                                    "%d - %d"),
                low, high);

    Widgets.push_back(new textWidget(
        154, 103, 122, 17, gText, "smalfont.fnt",
        font::PRIMARY, DAMAGE_ID,
        font::RIGHT_JUSTIFIED | font::VERT_CENTER_JUSTIFIED, 0, 8));
}

// The ammunition row exists only for a shooter: a melee stack gets neither
// the label nor the count. Inside, the base/modified pair is the same
// presentation the primary skills use, on one shared y.
VA(0x005f5b30, 0x29D)
DC_ADDRESS(0x1923c0, 0xf0)
MAC_ADDRESS(0x201b98, 0x210)  // widget IDs + text-record field + format literals
OD_ADDRESS(0x71cc90, 0x16f)
DC_LOC(735, 13)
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

VA(0x005f5dd0, 0x297)
DC_ADDRESS(0x1924b0, 0x122)
MAC_ADDRESS(0x201da8, 0x204)  // widget IDs + text-record field + format literals
OD_ADDRESS(0x71ce60, 0x15e)
DC_LOC(756, 10)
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

VA(0x005f6070, 0x27D)
DC_ADDRESS(0x1925d4, 0x100)
MAC_ADDRESS(0x201fac, 0x1e0)  // widget IDs + text-record field + integer format
OD_ADDRESS(0x71d020, 0x140)
DC_LOC(774, 7)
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

VA(0x005f62f0, 0x2BE)
DC_ADDRESS(0x1926d4, 0x100)
MAC_ADDRESS(0x20218c, 0x240)  // widget IDs + text-record field + clamped formats
OD_ADDRESS(0x71d1b0, 0x186)
DC_LOC(789, 12)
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

// DC stores the member before allocation and reloads it for limit; the
// helper owns this store. The group constructor uses the same canonical
// helper.
DC_ADDRESS(0x1927d4, 0xb8)
MAC_ADDRESS(0x2023cc, 0x130)
DC_LOC(809, 6)
void TViewArmyWindow::create_morale_widget(int new_morale)
{
    morale = new_morale;
    Widgets.push_back(new iconWidget(
        23, 189, 42, 38, MORALE_ID,
        DATA_COMPGEN(0x0068c68c, viewArmyMoraleIcons, "imrl42.def"),
        limit(-3, morale, 3) + 3, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));
}

// DC shows the same store-then-reload ownership as create_morale_widget.
DC_ADDRESS(0x19288c, 0x74)
MAC_ADDRESS(0x2024fc, 0x130)
DC_LOC(823, 5)
void TViewArmyWindow::create_luck_widget(int new_luck)
{
    luck = new_luck;
    Widgets.push_back(new iconWidget(
        77, 189, 42, 38, LUCK_ID,
        DATA_COMPGEN(0x0068c680, viewArmyLuckIcons, "ilck42.def"),
        limit(-3, luck, 3) + 3, 0, false, 0,
        iconWidget::ICON_STYLE_PLAIN));
}

// DC lines 849--862 prove an xp-controlled three-slot loop, natural deque
// subscripting and separate advances of the widget id, queue index and x.
VA(0x005f65b0, 0x2B5)
DC_ADDRESS(0x192900, 0x128)
MAC_ADDRESS(0x20262c, 0x1b0)  // queue iterator arithmetic + SpellInt.def + widget ids
OD_ADDRESS(0x71d5a0, 0x1a9)
DC_LOC(837, 26)
void TViewArmyWindow::create_spell_influence_widgets(const army* this_army)
{
    int widgetX = 127;
    int widgetY = 186;
    int widgetWidth = 48;
    int widgetHeight = 36;
    int widgetStep = 52;
    int widgetId = AFFECTING_SPELLS_0_ID;
    // DC 0x19292e calls includes.h's by-value max.
    unsigned int spell = max(
        0, static_cast<int>(this_army->SpellInfluenceQueue.size()) - NSPELLS);

    for (int xp = 0; xp < NSPELLS; ++xp) {
        if (spell < this_army->SpellInfluenceQueue.size()) {
            Influence[xp] = static_cast<SpellID>(this_army->SpellInfluenceQueue[spell]);
            Duration[xp] = this_army->get_spell_time(Influence[xp]);
            Widgets.push_back(new iconWidget(
                widgetX, widgetY, widgetWidth, widgetHeight, widgetId,
                DATA_COMPGEN(0x006700a4, viewArmySpellIcons, "spellint.def"),
                Influence[xp] + 1, 0, false, 0,
                iconWidget::ICON_STYLE_PLAIN));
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
        215, 237, 66, 32, OK_BORDER_ID,
        DATA_COMPGEN(0x0067016c, viewArmyOkBorder, "Box64x30.pcx"),
        0x800));

    button* accept = new button(
        216, 238, 64, 30, ACCEPT_ID,
        DATA_COMPGEN(0x0068c6ac, viewArmyOkButton, "iOKAY.def"),
        0, 1, false, 0, 2);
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
        74, 236, 48, 34, -1,
        DATA_COMPGEN(0x0068c664, viewArmySmallActionBorder, "Box46x32.pcx"),
        0x800));

    button* upgrade = new button(
        75, 237, 46, 32, UPGRADE_ID,
        DATA_COMPGEN(0x00660134, viewArmyUpgradeButton, "iViewCr.def"),
        0, 1, false, 0, 2);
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
        19, 236, 48, 34, -1,
        "Box46x32.pcx",
        0x800));

    button* dismiss = new button(
        20, 237, 46, 32, DISMISS_ID,
        DATA_COMPGEN(0x00660124, viewArmyDismissButton, "iViewCr2.def"),
        0, 1, false, 0, 2);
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
        font::PRIMARY, ROLLOVER_ID, 1, 8);
    Widgets.push_back(RolloverWidget);
}

// COMDAT pairing: basic_string<char>::assign(const basic_string&, size_t,
// size_t).
VA_COMPGEN(0x00404860, 0x210, BASIC_STRING_ASSIGN_STR, char)

VA_COMPGEN(0x00404bc0, 0x06, BASIC_STRING_MAX_SIZE, char)

// COMDAT pairing: basic_string<char>::_Split - the reference-count split that
// assign/_Freeze reach.
VA_COMPGEN(0x00404ce0, 0xD8, BASIC_STRING_SPLIT, char)
