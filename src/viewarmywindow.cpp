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

// The Faerie Dragon's in-combat cast button handler, retail 0x5f5030:
// 48 bytes sitting in this TU's own band that
// config/retail/functions.tsv has NO row for (the 0x5f4850 row's 2007
// bytes end at 0x5f5027 and the next row is 0x5f5060 - a carve defect,
// reported not fixed). The body is
// `if (msg->codeX == 13 && !(msg->qualifier & 0x200)) { msg->id =
// MESSAGE_WIDGET; msg->codeX = 10; msg->codeY = OK_ID; return
// MESSAGE_DISPATCH_FORWARD; } return 0;`. DECLARED ONLY - defining it
// would put an unpaired function in this object.
int viewArmyCastSpellHandler(message& msg);

// The shooter bit, byte-proven by initialize_creatures and consumed here
// by create_shots_widget's single `test byte [traits+0x10], 4` guard.
// TU-local for the reason ai_combat.cpp keeps its own copy: the shared
// header stays as small as its own consumers need.
const unsigned int g_ctaShooter = 0x4;

// The two rows of convertID2HelpID's compact 0..15 domain that
// WindowHandler builds text for instead of reading HELP.TXT.
const int g_moraleHelpIndex = 9;
const int g_luckHelpIndex = 10;

// initializeHelpText fills fifteen rows at 0x6a7458. g_mineDescriptions
// begins immediately afterward at 0x6a74d0. Retail's OK_ID -> 15 mapping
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
// E:\gamedcs\viewarmywindow.cpp:55
VA(0x005f3360, 0x7B5)
DC_ADDRESS(0x190abc, 0x3bc)
MAC_ADDRESS(0x1ff748, 0x650)  // direct caller + CrStkPU.pcx
TViewArmyWindow::TViewArmyWindow(const army* thisArmy, int x0, int y0,
                                 bool showOk)
    : CAdvPopup(x0, y0, 298, 311, 0x12),
      m_armyType(thisArmy->m_creatureType),
      m_armySize(thisArmy->m_numTroops),
      m_showingUpgradeButton(0),
      m_showingDismissButton(0),
      m_showingOkButton(showOk)
{
    // The stack's OWN traits row is the copy embedded in army at +0x74
    // (army.h's sMonInfo slice); the table row is the unmodified one.
    const TCreatureTypeTraits* stackTraits = &thisArmy->m_monInfo;
    const TCreatureTypeTraits& typeTraits =
        akCreatureTypeTraits[thisArmy->m_creatureType];

    // 97.20%: 67/67 blocks exact, every reloc and call agrees, and the
    // sole residual is one stack slot - retail spills the shooting-attack
    // max to [ebp-0x1c] where we use [ebp-0x18]. Everything stored before
    // it matches; that offset alone does not prove another source local.
    // Unsuccessful isolated probes: hoisting `side`'s declaration (no change -
    // VC6 slots by first use, not declaration), `int shooting` (96.73,
    // and the divergence moves earlier), and an added early int (folded
    // away). DC types the traits local as a reference, which is adopted
    // above and is byte-neutral.
    // Complete adds this shooting predicate. Infer bool from canShoot
    // and the independently proven bool getAdjustedAttack formal, rather
    // than materializing an unsigned byte and normalizing it again at
    // the call. VC6 restores the retail call prefix (97.01 -> 97.20).
    bool shooting = thisArmy->canShoot(NULL);
    int attack = thisArmy->getAdjustedAttack(NULL, shooting);
    int defense = thisArmy->getAdjustedDefense(NULL, true);
    if (shooting) {
        attack = max(attack, thisArmy->getAdjustedAttack(NULL, false));
    }

    m_widgets.reserve(NWIDGETS);

    createBackgroundWidget(thisArmy->getController());

    // DC line 70 calls army::GetName; its canonical inline definition owns
    // the singular/plural lookup and invalid-type fallback.
    createNameWidget(thisArmy->getName());

    createPortraitWidget(stackTraits->m_sprite_name,
                           static_cast<TTownType>(stackTraits->townType), thisArmy->m_numTroops); /* HOMM3_ENUM_CAST_REVISION_BOUNDARY */
    createAttackWidget(typeTraits.attackSkill, attack);
    createDefenseWidget(typeTraits.defenseSkill, defense);
    createShotsWidget(*stackTraits, typeTraits.numShots,
                        stackTraits->numShots);
    createDamageWidget(*stackTraits, thisArmy->getController());
    createHitpointsWidget(typeTraits.hitPoints, stackTraits->hitPoints);
    createHitpointsLeftWidget(stackTraits->hitPoints
                                 - thisArmy->m_topCreatureDamage);
    createSpeedWidget(typeTraits.speed, thisArmy->getSpeed());

    createMoraleWidget(thisArmy->getMorale(0));

    int side = thisArmy->getOwningSide();
    hero* thisHero = thisArmy->getOwner();
    const town* ourTown = NULL;
    hero* enemyHero = g_combatManager->m_heroes[1 - side];
    armyGroup* group = g_combatManager->m_armyGroups[side];
    armyGroup* enemies = g_combatManager->m_armyGroups[1 - side];
    unsigned char groupAlignments = g_combatManager->m_hasAngelicAlliance[side];
    if (side == 1)
        ourTown = g_combatManager->m_defendingTown;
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
    // morale description then read m_morale directly: retail holds that value
    // as an inlined getter's result (docs/vc6/regalloc.md, 3a-1), and with
    // getMorale() there the DC order is 98.57 and the branch-first order
    // 98.40. createLuckWidget reads the luck through getLuck() for its limit
    // (98.57 -> 99.02).
    // Measured and rejected at that state: getLuck() as the luck
    // description's argument (94.92), a luck or magic-terrain local before
    // that call (98.47, 98.69), getMorale() or the parameter inside
    // createMoraleWidget (98.38..98.54), the parameter inside
    // createLuckWidget (98.79).
    // Residual: retail loads m_luck into EAX before the luck description's
    // other arguments, and the luck limit's three temporaries are stored in
    // another order.
    // DC lines 98/107 append the returned strings, and retail retains the
    // append calls. Complete reloads ArmyType for each added creature arg.
    m_moraleHelp += group->getMoraleDescription(
        m_armyType, getMorale(), thisHero, ourTown,
        enemyHero, enemies, g_combatManager->m_magicTerrain,
        groupAlignments);

    createLuckWidget(thisArmy->getLuck(0));
    m_luckHelp += group->getLuckDescription(
        m_armyType, m_luck, thisHero, ourTown,
        enemyHero, enemies, g_combatManager->m_magicTerrain);

    createSpellInfluenceWidgets(thisArmy);
    if (showOk)
        createOkWidget();

    // Complete places the rollover before the Faerie Dragon action slot;
    // retail calls this builder before the button/blurb branch. The older
    // DC rows 113/114 instead put its blurb before create_rollover_widget.
    // WindowHandler retains this widget to retarget its text.
    createRolloverWidget();

    // The bottom-left action slot: the Faerie Dragon's own cast button
    // when it is this side's turn and the stack still has its spell,
    // otherwise the creature's special-ability blurb.
    if (showOk
            && thisArmy->getControllingSide()
                   == g_combatManager->m_currentSide
            && thisArmy->m_creatureType == CREATURE_FAERIE_DRAGON
            && stackTraits->m_hasSpell > 0
            && !g_combatManager->m_creaturePlacement) {
        m_widgets.push_back(new bitmapBorder(
            74, 236, 48, 34, -1,
            "Box46x32.pcx",  // pooled with create_upgrade_widget's 0x68c664
            0x800));
        m_widgets.push_back(new type_func_button(
            75, 237, 48, 36, OK_ID,
            DATA_COMPGEN(0x0066ffd4, viewArmyCastButton, "icm005.def"),
            viewArmyCastSpellHandler, 0, 1));
    } else if (stackTraits->special_ability) {
        m_widgets.push_back(new textWidget(
            20, 232, 192, 41, stackTraits->special_ability, "smalfont.fnt",
            font::WHITE, -1, 0, 0, 8));
    }

    for (widget** it = m_widgets.begin(); it != m_widgets.end(); ++it) {
        if (*it)
            addWidget(*it, -1);
        else
            memError();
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
// E:\gamedcs\viewarmywindow.cpp:140
VA(0x005f3b50, 0x6B2)
DC_ADDRESS(0x190e78, 0x614)
MAC_ADDRESS(0x1ffd98, 0x4f8)  // vtable-store + builder call set + describer pair
TViewArmyWindow::TViewArmyWindow(armyGroup* group, int iarmy,
                                 const hero* thisHero, const town* thisTown,
                                 int x0, int y0, int upgrade,
                                 unsigned char showDismiss,
                                 unsigned char showOk,
                                 unsigned char groupAlignments)
    : CAdvPopup(x0, y0, 298, 311,
                WINDOW_FLAG_SAVE_BACKGROUND | WINDOW_FLAG_SHADOWED),
      m_armyType(group->m_armyTypes[iarmy]),
      m_armySize(group->m_numTroops[iarmy]),
      m_showingOkButton(showOk)
{
    if (!showOk) {
        upgrade = -1;
        showDismiss = 0;
    }
    m_upgrade = upgrade;

    const TCreatureTypeTraits* typeTraits = &akCreatureTypeTraits[m_armyType];
    TCreatureTypeTraits traits = *typeTraits;

    m_widgets.reserve(NWIDGETS);

    createBackgroundWidget(thisHero);

    // DC line 159 passes the literal 2 to GetArmyName for a plural name.
    createNameWidget(getArmyName(m_armyType, 2));

    int townType = g_game->getAlignment(m_armyType);
    createPortraitWidget(traits.m_sprite_name, static_cast<TTownType>(townType), /* HOMM3_ENUM_CAST_REVISION_BOUNDARY */
                           group->m_numTroops[iarmy]);

    if (thisHero)
        thisHero->applyCreatureStatBonuses(m_armyType, &traits);

    createAttackWidget(typeTraits->attackSkill, traits.attackSkill);
    createDefenseWidget(typeTraits->defenseSkill, traits.defenseSkill);
    createShotsWidget(traits, traits.numShots, traits.numShots);
    createDamageWidget(traits, thisHero);
    createHitpointsWidget(typeTraits->hitPoints, traits.hitPoints);
    createSpeedWidget(typeTraits->speed, traits.speed);

    createMoraleWidget(group->getArmyMorale(
        iarmy, thisHero, thisTown, -1, groupAlignments, 0));
    m_moraleHelp = group->getMoraleDescription(
        m_armyType, m_morale, thisHero, thisTown,
        NULL, NULL, -1, groupAlignments);

    createLuckWidget(group->getArmyLuck(iarmy, thisHero, thisTown, -1, 1));
    m_luckHelp = group->getLuckDescription(
        m_armyType, m_luck, thisHero, thisTown,
        NULL, NULL, -1);

    if (showOk)
        createOkWidget();

    if (upgrade != -1) {
        createUpgradeWidget();
        m_showingUpgradeButton = 1;
    }
    if (showDismiss) {
        createDismissWidget();
        m_showingDismissButton = 1;
    } else if (upgrade == -1 && traits.special_ability) {
        m_widgets.push_back(new textWidget(
            20, 232, 192, 41, traits.special_ability, "smalfont.fnt",
            font::WHITE, -1, font::LEFT_JUSTIFIED, 0, 8));
    }

    createRolloverWidget();

    MEMSET_LOCAL(m_influence, -1, sizeof(m_influence), 3, i);

    for (widget** it = m_widgets.begin(); it != m_widgets.end(); ++it) {
        if (*it)
            addWidget(*it, -1);
        else
            memError();
    }

    // The upgrade button greys itself out when the player cannot pay.
    if (upgrade != -1) {
        long cost[NUM_RESOURCES];
        getUpgradeCost(m_armyType,
                         TCreatureType(upgrade), m_armySize, cost);
        for (int i = 0; i < NUM_RESOURCES; i++) {
            if (g_currentPlayer->m_resources[i] < cost[i]) {
                widgetSetStatus(UPGRADE_ID, widget::WIDGET_DIMMED);
                break;
            }
        }
    }
}

VA(0x005f4210, 0x3C1)
DC_ADDRESS(0x19148c, 0x1d2)
MAC_ADDRESS(0x200290, 0x2a4)
TViewArmyWindow::TViewArmyWindow(int armyType, int x0, int y0,
                                 unsigned char showOk)
    : CAdvPopup(x0, y0, 298, 311,
                WINDOW_FLAG_SAVE_BACKGROUND | WINDOW_FLAG_SHADOWED),
      m_armyType(TCreatureType(armyType)),
      m_showingUpgradeButton(0),
      m_showingDismissButton(0),
      m_showingOkButton(showOk)
{
    const TCreatureTypeTraits* traits = &akCreatureTypeTraits[armyType];

    m_widgets.reserve(NWIDGETS);

    // No hero owns a bare creature type, so the plate takes the local
    // player's colours unconditionally.
    createBackgroundWidget(NULL);
    createNameWidget(traits->m_plural_name);

    int townType = g_game->getAlignment(armyType);
    createPortraitWidget(traits->m_sprite_name, static_cast<TTownType>(townType), 0); /* HOMM3_ENUM_CAST_REVISION_BOUNDARY */

    createAttackWidget(traits->attackSkill, traits->attackSkill);
    createDefenseWidget(traits->defenseSkill, traits->defenseSkill);
    createShotsWidget(*traits, traits->numShots, traits->numShots);
    createDamageWidget(*traits, NULL);
    createHitpointsWidget(traits->hitPoints, traits->hitPoints);
    createSpeedWidget(traits->speed, traits->speed);

    if (showOk)
        createOkWidget();

    if (traits->special_ability) {
        m_widgets.push_back(new textWidget(
            20, 232, 192, 41, traits->special_ability, "smalfont.fnt",
            font::WHITE, -1, font::LEFT_JUSTIFIED, 0, 8));
    }

    createRolloverWidget();

    int i;
    MEMSET(m_influence, -1, sizeof(m_influence), i);

    for (widget** it = m_widgets.begin(); it != m_widgets.end(); ++it) {
        if (*it)
            addWidget(*it, -1);
        else
            memError();
    }
}

VA(0x005f45e0, 0xD5)
DC_ADDRESS(0x191660, 0x72)
MAC_ADDRESS(0x200534, 0xc4)
TViewArmyWindow::~TViewArmyWindow()
{
    for (widget** it = m_widgets.begin(); it != m_widgets.end(); ++it) {
        if (*it)
            delete *it;
    }
}

VA(0x005f46c0, 0x12C)
DC_ADDRESS(0x1916d4, 0x8e)
MAC_ADDRESS(0x2005f8, 0x198)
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
    case SPEED_LABEL_ID: return 7;  // Original bug: SPEED_ID's row is 8.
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

// Original: TViewArmyWindow::QuickView; viewarmywindow.cpp:366
// HillFortWindow's right-click path invokes the common quick-view wrapper.
DC_ADDRESS(0x191764, 0x40)
MAC_ADDRESS(0x200790, 0x2c)
void TViewArmyWindow::quickView()
{
    g_windowManager->doQuickView(this);
}

VA(0x005f47f0, 0x5C)
DC_ADDRESS(0x1917a4, 0x60)
MAC_ADDRESS(0x2007bc, 0xa8)
void TViewArmyWindow::doModal()
{
    g_timers[GLOBAL_ADVENTURE_ANIMATION_TIMER_SLOT] =
        GameTime::get() + VIEW_ARMY_DELAY;

    if (!g_currentPlayer->isLocalHuman()) {
        widget* action = getWidget(UPGRADE_ID);
        if (action)
            action->enable(0);
        action = getWidget(DISMISS_ID);
        if (action)
            action->enable(0);
    }
    heroWindow::doModal(false);
}

// The widget id the rollover strip was last built for, so a mouse move
// that stays inside one widget costs nothing. This TU's own .data cell,
// sitting immediately in front of its string literal pool (0x68c664 is
// "Box46x32.pcx") and initialised to -1 in the image.
DATA(0x0068c660) static int g_lastViewArmyHoverId = -1;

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
// m_influence slot, and the dialog/rollover texts call GetText directly
// (the Dreamcast build uses operator=, TTextResource::operator[] and a
// copied spell value).
// E:\gamedcs\viewarmywindow.cpp:404
VA(0x005f4850, 0x7D7)
DC_ADDRESS(0x191804, 0x604)
MAC_ADDRESS(0x200864, 0x814)  // direct caller + convertID2HelpID + help table
int TViewArmyWindow::windowHandler(message& msg)
{
    unsigned char exitFlag;
    pollSound();

    int result = CAdvPopup::windowHandler(msg);
    if (result)
        return result;

    exitFlag = 0;
    if (msg.m_qualifier & MESSAGE_MODIFIER_RIGHT) {
        if (msg.m_codeX == widget::WIDGET_SELECT
            || msg.m_codeX == widget::WIDGET_RIGHT_SELECT) {
            int helpID = convertID2HelpID(msg.m_codeY);
            int resType = -1;
            std::string text;
            switch (helpID) {
            case g_moraleHelpIndex:
                if (m_morale > 0) {
                    text.assign(formatString(g_moraleInfo[3], g_moraleInfo[0]));
                    resType = RES_GOOD_MORALE;
                } else if (m_morale == 0) {
                    text.assign(formatString(g_moraleInfo[3], g_moraleInfo[1]));
                    resType = RES_NEUTRAL_MORALE;
                } else {
                    text.assign(formatString(g_moraleInfo[3], g_moraleInfo[2]));
                    resType = RES_BAD_MORALE;
                }
                if (m_moraleHelp.length() == 0)
                    text += g_moraleInfo[23];
                else
                    text += m_moraleHelp;
                break;
            case g_luckHelpIndex:
                if (m_luck > 0) {
                    text.assign(formatString(g_luckInfo[3], g_luckInfo[0]));
                    resType = RES_GOOD_LUCK;
                } else if (m_luck == 0) {
                    text.assign(formatString(g_luckInfo[3], g_luckInfo[1]));
                    resType = RES_NEUTRAL_LUCK;
                } else {
                    text.assign(formatString(g_luckInfo[3], g_luckInfo[2]));
                    resType = RES_BAD_LUCK;
                }
                if (m_luckHelp.length() == 0)
                    text += g_luckInfo[18];
                else
                    text += m_luckHelp;
                break;
            default:
                if (helpID >= 0)
                    text.assign(g_viewArmyHelp[helpID].m_rclick);
                break;
            }
            if (text.length() > 0)
                normalDialog(text.c_str(), NORMAL_DIALOG_POPUP, -1, -1,
                             resType, 0, -1, 0, -1, 0, -1, 0);
        }
    } else if (msg.m_id == MESSAGE_WIDGET) {
        if (msg.m_codeX == widget::WIDGET_DESELECT) {
            switch (msg.m_codeY) {
            case UPGRADE_ID: {
                long cost[NUM_RESOURCES];
                int amount;
                amount = 0;
                int upgradeType;
                upgradeType = m_upgrade;
                getUpgradeCost(m_armyType, TCreatureType(upgradeType),
                                 m_armySize, cost);
                int resource;
                for (resource = 5; resource >= 0; resource--) {
                    if (cost[resource] > 0)
                        break;
                }
                if (resource >= 0)
                    amount = cost[resource];
                normalDialog(g_generalText->GetText(GENERAL_TEXT_UPGRADE_ARMY_PROMPT),
                             NORMAL_DIALOG_YESNO, -1, -1, GOLD, cost[GOLD],
                             resource, amount, -1, 0, -1, 0);
                if (g_windowManager->m_dialogReturn == DIALOG_RETURN_ACCEPT)
                    exitFlag = 1;
                break;
            }
            case DISMISS_ID:
                normalDialog(g_generalText->GetText(GENERAL_TEXT_DISMISS_ARMY_PROMPT),
                             NORMAL_DIALOG_YESNO, -1, -1, -1, 0, -1, 0, -1, 0, -1, 0);
                if (g_windowManager->m_dialogReturn == DIALOG_RETURN_ACCEPT)
                    exitFlag = 1;
                break;
            case ACCEPT_ID:
                exitFlag = 1;
                break;
            }
        }
    } else if (msg.m_id == MESSAGE_MOUSE_MOVE) {
        int hoverID = findWidget(msg.m_mouseX, msg.m_mouseY);
        if (hoverID != g_lastViewArmyHoverId) {
            const char* rollover = "";
            g_lastViewArmyHoverId = hoverID;
            if (hoverID != -1) {
                g_mouseManager->setPointer(1, mouseManager::DEFAULT_SET);
                int helpID = convertID2HelpID(hoverID);
                if (helpID >= 0) {
                    if (hoverID >= AFFECTING_SPELLS_0_ID
                        && hoverID <= AFFECTING_SPELLS_2_ID
                        && m_influence[hoverID - AFFECTING_SPELLS_0_ID] != -1) {
                        const int& spell =
                            m_influence[hoverID - AFFECTING_SPELLS_0_ID];
                        if (spell == SPELL_BIND)
                            sprintf(g_text,
                                    g_generalText->GetText(GENERAL_TEXT_ARMY_SPELL_FOREVER_FORMAT),
                                    akSpellTraits[spell].m_name,
                                    g_generalText->GetText(GENERAL_TEXT_ARMY_SPELL_BIND));
                        else if (spell == SPELL_BERSERK)
                            sprintf(g_text,
                                    g_generalText->GetText(GENERAL_TEXT_ARMY_SPELL_FOREVER_FORMAT),
                                    akSpellTraits[spell].m_name,
                                    g_generalText->GetText(GENERAL_TEXT_ARMY_SPELL_BERSERK));
                        else if (spell == SPELL_DISRUPTING_RAY)
                            sprintf(g_text,
                                    g_generalText->GetText(GENERAL_TEXT_ARMY_SPELL_FOREVER_FORMAT),
                                    akSpellTraits[spell].m_name,
                                    g_generalText->GetText(GENERAL_TEXT_ARMY_SPELL_DISRUPTING_RAY));
                        else
                            sprintf(g_text,
                                    g_generalText->GetText(GENERAL_TEXT_ARMY_SPELL_ROUNDS_FORMAT),
                                    akSpellTraits[spell].m_name,
                                    m_duration[hoverID - AFFECTING_SPELLS_0_ID]);
                        rollover = g_text;
                    } else {
                        rollover = g_viewArmyHelp[helpID].m_text;
                    }
                }
            } else {
                g_mouseManager->setPointer(0, mouseManager::DEFAULT_SET);
            }
            m_rolloverWidget->setText(rollover);
            drawWindow(false, ROLLOVER_ID, ROLLOVER_ID);
            g_windowManager->updateScreen(m_x + m_rolloverWidget->m_x,
                                          m_y + m_rolloverWidget->m_y,
                                          m_rolloverWidget->m_width,
                                          m_rolloverWidget->m_height);
        }
    }

    if (exitFlag) {
        msg.m_id = MESSAGE_WIDGET;
        g_windowManager->m_dialogReturn = msg.m_codeY;
        msg.m_codeY = widget::WIDGET_END_DIALOG;
        msg.m_codeX = widget::WIDGET_END_DIALOG;
        return MESSAGE_DISPATCH_FORWARD;
    }

    if (GameTime::isPast(g_timers[GLOBAL_ADVENTURE_ANIMATION_TIMER_SLOT])) {
        if (IsSiegeWeapon(m_armyType)) {
            m_spriteWidget->nextRandomSiegeEngineFrame();
        } else {
            m_spriteWidget->nextRandomFrame();
        }
        drawWindow(true, WINDOW_ALL_WIDGETS_LOW, WINDOW_ALL_WIDGETS_HIGH);
        g_timers[GLOBAL_ADVENTURE_ANIMATION_TIMER_SLOT] =
            GameTime::nextFrameTime(
                g_timers[GLOBAL_ADVENTURE_ANIMATION_TIMER_SLOT],
                VIEW_ARMY_DELAY);
    }
    return MESSAGE_DISPATCH_CONSUME;
}

// Complete-only Faerie Dragon cast-button callback, the battle
// constructor's handler.
VA(0x005f5030, 0x2B)
MAC_ADDRESS(0x201078, 0x40)  // Complete-only callback: address taken by battle constructor
int viewArmyCastSpellHandler(message& msg)
{
    if (msg.m_codeX == widget::WIDGET_DESELECT
            && !(msg.m_qualifier & MESSAGE_MODIFIER_RIGHT)) {
        msg.m_id = MESSAGE_WIDGET;
        msg.m_codeX = widget::WIDGET_END_DIALOG;
        msg.m_codeY = TViewArmyWindow::OK_ID;
        return MESSAGE_DISPATCH_FORWARD;
    }
    return 0;
}

// DC records five separate helpers here at rows 617/635, 809/823 and 917;
// Mac retains calls to them in this order. All five are inlined in the
// constructors.
DC_ADDRESS(0x191e08, 0xc2)
MAC_ADDRESS(0x2010b8, 0x118)
void TViewArmyWindow::createBackgroundWidget(const hero* thisHero)
{
    bitmapBorder* plate = new bitmapBorder(
        0, 0, 298, 311, BACKGROUND_ID,
        DATA_COMPGEN(0x0068c698, viewArmyPlate, "CrStkPU.pcx"),
        0x800);
    // DC rows 620/622/623 give the two palette-call arms; SH4 merges the
    // final call. In the battle constructor, the shared ternary-call probe
    // changes the following widget insert/GetName schedules. These original
    // arms recover their retail instructions under VC6.
    if (thisHero != NULL && thisHero->m_owner >= 0) {
        plate->setPlayerPaletteColors(thisHero->m_owner);
    } else {
        plate->setPlayerPaletteColors(g_game->getLocalPlayerGamePos());
    }
    m_widgets.push_back(plate);
}

DC_ADDRESS(0x191ecc, 0x60)
MAC_ADDRESS(0x2011d0, 0xfc)
void TViewArmyWindow::createNameWidget(const char* name)
{
    m_widgets.push_back(new textWidget(
        20, 21, 258, 19, name, "smalfont.fnt",
        font::HEADING, NAME_ID,
        font::CENTER_JUSTIFIED | font::VERT_CENTER_JUSTIFIED, 0, 8));
}

// The creature portrait: the town-alignment backdrop, the creature's own
// animated sprite kept in SpriteWidget, and the stack size printed under
// them in the popup's one Verd10B row. The count line is suppressed for an
// empty slot.
// Original public create_portrait_widget encodes W4TTownType; the DC
// formal independently names TTownType town_type. Keep caller integer
// domains separate and convert at this recovered helper boundary.
// E:\gamedcs\viewarmywindow.cpp:646
VA(0x005f5060, 0x2D6)
DC_ADDRESS(0x191f2c, 0x154)
MAC_ADDRESS(0x2012cc, 0x27c)  // ctor call set + CrBkg table + Verd10B.fnt
void TViewArmyWindow::createPortraitWidget(const char* spriteName,
                                             TTownType townType, int count)
{
    m_widgets.push_back(new bitmapBorder(
        21, 48, 100, 130, SPRITE_BACKGROUND_ID,
        g_creatureBackgroundNames[townType + 1],
        0x800));

    m_spriteWidget = new iconWidget(
        21, 48, 100, 130, SPRITE_ID, spriteName, 0, 2, false, 0,
        iconWidget::ICON_STYLE_CREATURE);
    m_widgets.push_back(m_spriteWidget);

    if (count > 0) {
        sprintf(g_text, "%d", count);
        m_widgets.push_back(new textWidget(
            21, 160, 100, 20, g_text,
            DATA_COMPGEN(0x006700b4, viewArmyCountFont, "Verd10B.fnt"),
            font::WHITE, NUMBER_ID,
            font::RIGHT_JUSTIFIED | font::BOTTOM_JUSTIFIED, 0, 8));
    }
}

VA(0x005f5340, 0x28E)
DC_ADDRESS(0x192080, 0xde)
MAC_ADDRESS(0x201548, 0x1f0)  // widget IDs + primary-skill table + format literals
void TViewArmyWindow::createAttackWidget(int normalAttackSkill,
                                           int currentAttackSkill)
{
    m_widgets.push_back(new textWidget(
        154, 48, 122, 17, g_statNames[0], "smalfont.fnt",
        font::PRIMARY, ATTACK_LABEL_ID, font::VERT_CENTER_JUSTIFIED, 0, 8));

    if (normalAttackSkill == currentAttackSkill)
        sprintf(g_text, "%d", normalAttackSkill);
    else
        sprintf(g_text, "%d(%d)", normalAttackSkill, currentAttackSkill);

    m_widgets.push_back(new textWidget(
        154, 48, 122, 17, g_text, "smalfont.fnt",
        font::PRIMARY, ATTACK_ID,
        font::RIGHT_JUSTIFIED | font::VERT_CENTER_JUSTIFIED, 0, 8));
}

VA(0x005f55d0, 0x28E)
DC_ADDRESS(0x192160, 0x10c)
MAC_ADDRESS(0x201738, 0x1f0)  // widget IDs + primary-skill table + format literals
void TViewArmyWindow::createDefenseWidget(int normalDefenseSkill,
                                            int currentDefenseSkill)
{
    m_widgets.push_back(new textWidget(
        154, 66, 122, 17, g_statNames[1], "smalfont.fnt",
        font::PRIMARY, DEFENSE_LABEL_ID, font::VERT_CENTER_JUSTIFIED, 0, 8));

    if (normalDefenseSkill == currentDefenseSkill)
        sprintf(g_text, "%d", normalDefenseSkill);
    else
        sprintf(g_text, "%d(%d)", normalDefenseSkill,
                currentDefenseSkill);

    m_widgets.push_back(new textWidget(
        154, 66, 122, 17, g_text, "smalfont.fnt",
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
// E:\gamedcs\viewarmywindow.cpp:707
VA(0x005f5860, 0x2C2)
DC_ADDRESS(0x19226c, 0x154)
MAC_ADDRESS(0x201928, 0x270)  // widget IDs + text-record field + "%d - %d"
void TViewArmyWindow::createDamageWidget(const TCreatureTypeTraits& traits,
                                           const hero* ourHero)
{
    m_widgets.push_back(new textWidget(
        154, 104, 122, 17,
        (*g_generalText)[GENERAL_TEXT_VIEW_ARMY_DAMAGE],
        "smalfont.fnt", font::PRIMARY, DAMAGE_LABEL_ID,
        font::VERT_CENTER_JUSTIFIED, 0, 8));

    int low = traits.damageLowBound;
    int high = traits.damageHighBound;
    if (ourHero != NULL && m_armyType == CREATURE_BALLISTA) {
        low *= ourHero->getPrimarySkill(ePriSkillAttack) + 1;
        high *= ourHero->getPrimarySkill(ePriSkillAttack) + 1;
    }

    if (low == high)
        sprintf(g_text, "%d", low);
    else
        sprintf(g_text, DATA_COMPGEN(0x0068c6a4, viewArmyDamageRangeFormat,
                                    "%d - %d"),
                low, high);

    m_widgets.push_back(new textWidget(
        154, 103, 122, 17, g_text, "smalfont.fnt",
        font::PRIMARY, DAMAGE_ID,
        font::RIGHT_JUSTIFIED | font::VERT_CENTER_JUSTIFIED, 0, 8));
}

// The ammunition row exists only for a shooter: a melee stack gets neither
// the label nor the count. Inside, the base/modified pair is the same
// presentation the primary skills use, on one shared y.
// E:\gamedcs\viewarmywindow.cpp:735
VA(0x005f5b30, 0x29D)
DC_ADDRESS(0x1923c0, 0xf0)
MAC_ADDRESS(0x201b98, 0x210)  // widget IDs + text-record field + format literals
void TViewArmyWindow::createShotsWidget(const TCreatureTypeTraits& traits,
                                          int normalShots, int currentShots)
{
    if (traits.attributes & g_ctaShooter) {
        m_widgets.push_back(new textWidget(
            154, 85, 122, 17,
            (*g_generalText)[GENERAL_TEXT_VIEW_ARMY_SHOTS],
            "smalfont.fnt", font::PRIMARY, SHOTS_LABEL_ID,
            font::VERT_CENTER_JUSTIFIED, 0, 8));

        if (normalShots == currentShots)
            sprintf(g_text, "%d", normalShots);
        else
            sprintf(g_text, "%d(%d)", normalShots, currentShots);

        m_widgets.push_back(new textWidget(
            154, 85, 122, 17, g_text, "smalfont.fnt",
            font::PRIMARY, SHOTS_ID,
            font::RIGHT_JUSTIFIED | font::VERT_CENTER_JUSTIFIED, 0, 8));
    }
}

VA(0x005f5dd0, 0x297)
DC_ADDRESS(0x1924b0, 0x122)
MAC_ADDRESS(0x201da8, 0x204)  // widget IDs + text-record field + format literals
void TViewArmyWindow::createHitpointsWidget(int normalHitpoints,
                                              int currentHitpoints)
{
    m_widgets.push_back(new textWidget(
        154, 123, 122, 17,
        (*g_generalText)[GENERAL_TEXT_VIEW_ARMY_HEALTH],
        "smalfont.fnt", font::PRIMARY, HEALTH_LABEL_ID,
        font::VERT_CENTER_JUSTIFIED, 0, 8));

    if (normalHitpoints == currentHitpoints)
        sprintf(g_text, "%d", normalHitpoints);
    else
        sprintf(g_text, "%d(%d)", normalHitpoints, currentHitpoints);

    m_widgets.push_back(new textWidget(
        154, 123, 122, 17, g_text, "smalfont.fnt",
        font::PRIMARY, HEALTH_ID,
        font::RIGHT_JUSTIFIED | font::VERT_CENTER_JUSTIFIED, 0, 8));
}

VA(0x005f6070, 0x27D)
DC_ADDRESS(0x1925d4, 0x100)
MAC_ADDRESS(0x201fac, 0x1e0)  // widget IDs + text-record field + integer format
void TViewArmyWindow::createHitpointsLeftWidget(int hitpointsLeft)
{
    m_widgets.push_back(new textWidget(
        154, 142, 122, 17,
        (*g_generalText)[GENERAL_TEXT_VIEW_ARMY_HEALTH_REMAINING],
        "smalfont.fnt", font::PRIMARY, HEALTH_REMAINING_LABEL_ID,
        font::VERT_CENTER_JUSTIFIED, 0, 8));

    sprintf(g_text, "%d", hitpointsLeft);

    m_widgets.push_back(new textWidget(
        154, 142, 122, 17, g_text, "smalfont.fnt",
        font::PRIMARY, HEALTH_REMAINING_ID,
        font::RIGHT_JUSTIFIED | font::VERT_CENTER_JUSTIFIED, 0, 8));
}

VA(0x005f62f0, 0x2BE)
DC_ADDRESS(0x1926d4, 0x100)
MAC_ADDRESS(0x20218c, 0x240)  // widget IDs + text-record field + clamped formats
void TViewArmyWindow::createSpeedWidget(int normalSpeed,
                                          int currentSpeed)
{
    m_widgets.push_back(new textWidget(
        154, 161, 122, 17,
        (*g_generalText)[GENERAL_TEXT_VIEW_ARMY_SPEED],
        "smalfont.fnt", font::PRIMARY, SPEED_LABEL_ID,
        font::VERT_CENTER_JUSTIFIED, 0, 8));

    normalSpeed = max(0, normalSpeed);
    currentSpeed = max(0, currentSpeed);
    if (normalSpeed == currentSpeed)
        sprintf(g_text, "%d", normalSpeed);
    else
        sprintf(g_text, "%d(%d)", normalSpeed, currentSpeed);

    m_widgets.push_back(new textWidget(
        154, 161, 122, 17, g_text, "smalfont.fnt",
        font::PRIMARY, SPEED_ID,
        font::RIGHT_JUSTIFIED | font::VERT_CENTER_JUSTIFIED, 0, 8));
}

// DC stores the member before allocation and reloads it for limit; the
// helper owns this store. The group constructor uses the same canonical
// helper.
DC_ADDRESS(0x1927d4, 0xb8)
MAC_ADDRESS(0x2023cc, 0x130)
void TViewArmyWindow::createMoraleWidget(int newMorale)
{
    m_morale = newMorale;
    m_widgets.push_back(new iconWidget(
        23, 189, 42, 38, MORALE_ID,
        DATA_COMPGEN(0x0068c68c, viewArmyMoraleIcons, "imrl42.def"),
        limit(-3, m_morale, 3) + 3, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));
}

// DC shows the same store-then-reload ownership as createMoraleWidget.
DC_ADDRESS(0x19288c, 0x74)
MAC_ADDRESS(0x2024fc, 0x130)
void TViewArmyWindow::createLuckWidget(int newLuck)
{
    m_luck = newLuck;
    m_widgets.push_back(new iconWidget(
        77, 189, 42, 38, LUCK_ID,
        DATA_COMPGEN(0x0068c680, viewArmyLuckIcons, "ilck42.def"),
        limit(-3, getLuck(), 3) + 3, 0, false, 0,
        iconWidget::ICON_STYLE_PLAIN));
}

// DC lines 849--862 prove an xp-controlled three-slot loop, natural deque
// subscripting and separate advances of the widget id, queue index and x.
// E:\gamedcs\viewarmywindow.cpp:837
VA(0x005f65b0, 0x2B5)
DC_ADDRESS(0x192900, 0x128)
MAC_ADDRESS(0x20262c, 0x1b0)  // queue iterator arithmetic + SpellInt.def + widget ids
void TViewArmyWindow::createSpellInfluenceWidgets(const army* thisArmy)
{
    int x = 127;
    int widgetId = AFFECTING_SPELLS_0_ID;
    // DC 0x19292e calls includes.h's by-value max.
    unsigned int spell = max(
        0, static_cast<int>(thisArmy->m_spellInfluenceQueue.size()) - NSPELLS);

    for (int xp = 0; xp < NSPELLS; ++xp) {
        if (spell < thisArmy->m_spellInfluenceQueue.size()) {
            m_influence[xp] = thisArmy->m_spellInfluenceQueue[spell];
            m_duration[xp] = thisArmy->getSpellTime(m_influence[xp]);
            m_widgets.push_back(new iconWidget(
                x, 186, 48, 36, widgetId,
                DATA_COMPGEN(0x006700a4, viewArmySpellIcons, "spellint.def"),
                m_influence[xp] + 1, 0, false, 0,
                iconWidget::ICON_STYLE_PLAIN));
        } else {
            m_influence[xp] = -1;
        }
        ++widgetId;
        ++spell;
        x += 52;
    }
}

VA(0x005f6870, 0x264)
DC_ADDRESS(0x192a28, 0xae)
MAC_ADDRESS(0x2027dc, 0x1c4)
void TViewArmyWindow::createOkWidget()
{
    m_widgets.push_back(new bitmapBorder(
        215, 237, 66, 32, OK_BORDER_ID,
        DATA_COMPGEN(0x0067016c, viewArmyOkBorder, "Box64x30.pcx"),
        0x800));

    button* accept = new button(
        216, 238, 64, 30, ACCEPT_ID,
        DATA_COMPGEN(0x0068c6ac, viewArmyOkButton, "iOKAY.def"),
        0, 1, false, 0, 2);
    accept->setHotkey(1);
    accept->setHotkey(28);
    m_widgets.push_back(accept);
}

VA(0x005f6ae0, 0x265)
DC_ADDRESS(0x192ad8, 0x66)
MAC_ADDRESS(0x2029a0, 0x1ac)
void TViewArmyWindow::createUpgradeWidget()
{
    m_widgets.push_back(new bitmapBorder(
        74, 236, 48, 34, -1,
        DATA_COMPGEN(0x0068c664, viewArmySmallActionBorder, "Box46x32.pcx"),
        0x800));

    button* upgrade = new button(
        75, 237, 46, 32, UPGRADE_ID,
        DATA_COMPGEN(0x00660134, viewArmyUpgradeButton, "iViewCr.def"),
        0, 1, false, 0, 2);
    upgrade->setHotkey(22);
    m_widgets.push_back(upgrade);
}

VA(0x005f6d50, 0x265)
DC_ADDRESS(0x192b40, 0x9c)
MAC_ADDRESS(0x202b4c, 0x1ac)
void TViewArmyWindow::createDismissWidget()
{
    m_widgets.push_back(new bitmapBorder(
        19, 236, 48, 34, -1,
        "Box46x32.pcx",
        0x800));

    button* dismiss = new button(
        20, 237, 46, 32, DISMISS_ID,
        DATA_COMPGEN(0x00660124, viewArmyDismissButton, "iViewCr2.def"),
        0, 1, false, 0, 2);
    dismiss->setHotkey(32);
    m_widgets.push_back(dismiss);
}

DC_ADDRESS(0x192bdc, 0x78)
MAC_ADDRESS(0x202cf8, 0xec)
void TViewArmyWindow::createRolloverWidget()
{
    m_rolloverWidget = new bitmapBackedTextWidget(
        7, 285, 284, 19, NULL, "smalfont.fnt",
        DATA_COMPGEN(0x0068c674, viewArmyRolloverBack, "VARBack.pcx"),
        font::PRIMARY, ROLLOVER_ID, 1, 8);
    m_widgets.push_back(m_rolloverWidget);
}

// COMDAT pairing: basic_string<char>::assign(const basic_string&, size_t,
// size_t).
VA_COMPGEN(0x00404860, 0x210, BASIC_STRING_ASSIGN_STR, char)

VA_COMPGEN(0x00404bc0, 0x06, BASIC_STRING_MAX_SIZE, char)

// COMDAT pairing: basic_string<char>::_Split - the reference-count split that
// assign/_Freeze reach.
VA_COMPGEN(0x00404ce0, 0xD8, BASIC_STRING_SPLIT, char)
