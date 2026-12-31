#include "platform.h"
#include "terrain.h"
#include "includes.h"
#include "game.h"
#include "global.h"
#include "hero.h"
#include "army.h"
#include "cmbtmgr.h"
#include "advmgr.h"
#include "combatwindow.h"
#include "creaturetype.h"
#include "font.h"
#include "textwdgt.h"
#include "button.h"
#include "canvas.h"
#include "widget.h"
#include "winmgr.h"
#include "era.h"
#include "era_attack_choice.h"
#include "era_enhancement.h"
#include "csprite.h"
#include "resourcemanager.h"
#include "era_frame.h"
#include "era_language.h"
#include "era_gifts.h"
#include "era_creatures.h"
#include "era_modes.h"
#include "era_rules.h"
#include "era_repairs.h"
#include "era_skills.h"
#include "era_battle_hooks.h"
#include "bridge.h"

#include <string.h>

namespace Era {
static AttackChoice s_choice, s_offers[8];
static int s_offered, s_selected;
enum { FramesPerChoice = 3 };       // in the sheet of the button
enum { ReturnRow = 0 };             // the first label of AttackOrderRows::Return
// The choice of each hero for the stack with a spell from a rule, until the
// game is closed.
static unsigned char s_choices[kNumHeroes];

// A stack's right-click order lasts for this battle. Keyboard choices
// override the order for the current action only.
struct AttackOrder {
    AttackChoice preferred;
    bool stay;
};
static AttackOrder s_orders[combatManager::NUM_SIDES][combatManager::MAX_COMBAT_ARMIES + 1];

void clearAttackOrders()
{
    memset(s_orders, 0, sizeof(s_orders));
    s_choice = AnyAttack;
    s_offered = s_selected = 0;
}

bool staysAfterAttack(const army& stack)
{
    if (s_choice == StrikeAndReturn)
        return false;
    return s_choice == StrikeAndStay || s_orders[stack.group][stack.index].stay;
}

AttackOrderRows::AttackOrderRows(int type, bool talent, bool casts) : kind(None), count(0)
{
    if (unsigned(type) >= kNumCreatureAndSiegeWeaponTypes)
        return;
    // The weapon type of a figure is independent of the chosen order.
    if (akCreatureTypeTraits[type].attributes & creatureShootingArmy) {
        kind = Weapon;
        labels[count++] = Wog::Melee;
        if (talent)
            labels[count++] = Wog::MeleeAndReturn;
        labels[count++] = Wog::Shoot;
    } else if (fliesBack(type) || talent) {
        kind = Return;
        labels[count++] = Wog::StrikeAndReturn;
        labels[count++] = Wog::StrikeAndStay;
    } else if (casts) {
        kind = Spell;
        labels[count++] = Wog::Melee;
        labels[count++] = Wog::CastSpell;
    }
}

int AttackOrderRows::row(int buttonId) const
{
    return buttonId >= First && buttonId < First + count ? buttonId - First : -1;
}

// ShowRadio (wog native dialogs.era 0x1000FA10) anchors the window above
// the controls. Clicking an option applies it immediately.
//     +------------------------+
//     | Choose an Attack type  |
//     | ( ) Melee              |
//     | ( ) Ranged             |
//     +------------------------+
//    ... [Spell] [Wait] [Defend]
class AttackOrderWindow : public FrameWindow {
    enum { Row = 27, TitleId = 3, OutlineId = 4, LabelId = 7 };
    const AttackOrderRows& m_rows;
    int m_choice;

public:
    explicit AttackOrderWindow(const AttackOrderRows& rows)
        : FrameWindow(gScreen.battleX + 485, gScreen.battleY + 530 - (83 + Row * rows.count), 300,
                      83 + Row * rows.count),
          m_rows(rows), m_choice(-1)
    {
        frame(gpGame->GetLocalPlayerGamePos(), false);
        append(new textWidget(20, 20, width - 40, 46, wogText(Wog::ChooseAttackOrder), "medfont2.fnt", font::PRIMARY, TitleId,
                              font::CENTER_JUSTIFIED | font::VERT_CENTER_JUSTIFIED));
        for (int i = 0; i < rows.count; ++i) {
            const int top = 70 + Row * i;
            outline(18, top - 4, width - 36, 24, OutlineId + i, yellow());
            const std::string label = std::string("{") + wogText(rows.labels[i]) + "}";
            append(new textWidget(44, top, width - 66, 16, label.c_str(), "smalfont2.fnt", font::PRIMARY,
                                  LabelId + i, font::VERT_CENTER_JUSTIFIED));
            append(new button(22, top, width - 44, 18, AttackOrderRows::First + i, "radiobttn.def",
                              button::eButtonNormal, button::eButtonHighlighted));
        }
    }

    virtual int handle_message(message& msg)
    {
        if (msg.id == MESSAGE_WIDGET && msg.codeX == widget::WIDGET_DESELECT) {
            m_choice = m_rows.row(msg.codeY);
            if (m_choice >= 0)
                return finish(msg, msg.codeY);
        }
        return MESSAGE_DISPATCH_CONSUME;
    }

    int choose()
    {
        show();
        return m_choice;
    }
};

void chooseAttackOrder(combatManager& battle)
{
    const int type = selectedUnit(battle);
    if (unsigned(type) >= kNumCreatureAndSiegeWeaponTypes || battle.autoCombatOn ||
        unsigned(battle.currControl) >= combatManager::NUM_SIDES)
        return;
    hero* lead = battle.Heroes[battle.currControl];
    if (!lead || battle.currControl != battle.currArmyGroup || !gpGame->IsLocalHuman(lead->playerOwner))
        return;
    army& stack = *battle.get_current_army();
    AttackOrder& order = s_orders[stack.group][stack.index];
    const bool talent = marked(&stack, TraitReturns);
    const AttackOrderRows rows(type, talent, stack.sMonInfo.m_numSpells != 0);
    if (!rows.count)
        return;
    const int chosen = AttackOrderWindow(rows).choose();
    if (chosen < 0 || selectedUnit(battle) != type || battle.get_current_army() != &stack)
        return;
    if (rows.kind == AttackOrderRows::Weapon) {
        order.stay = talent && !chosen;
        order.preferred = chosen == rows.count - 1 ? RangedAttack : MeleeAttack;
    } else if (rows.kind == AttackOrderRows::Return) {
        order.stay = chosen != ReturnRow;
        order.preferred = order.stay ? StrikeAndStay : StrikeAndReturn;
    } else {
        order.preferred = chosen ? CastAttack : MeleeAttack;
    }
    offerAttacks(battle);
    battle.ResetMouse();
}

AttackChoice attackChoice()
{
    return s_choice;
}

static void offer(AttackChoice first, AttackChoice second)
{
    if (s_choice == AnyAttack)
        s_choice = first;
    const AttackChoice both[] = {first, second};
    for (int i = 0; i < 2; ++i) {
        bool known = both[i] == AnyAttack;
        for (int k = 0; k < s_offered; ++k)
            known = known || s_offers[k] == both[i];
        if (!known)
            s_offers[s_offered++] = both[i];
    }
}

const char* attackChoiceText(bool explain)
{
    // ChooseAttack.dll spells the Move key "moove" in both sections.
    static const char* const keys[] = {"none", "melee", "shoot", "cast", "moove", "return", "no_return"};
    std::string key = explain ? "choose_attack_type.rmc." : "choose_attack_type.hint.";
    if (const char* text = findModText(key + keys[s_choice]))
        return text;
    // A profile can enable these controls without installing GEM's Lang folder.
    static const char* const texts[][2] = {
        {"Switch to alternate actions", "{Alternate actions}\n\nThis button allows you to change the action mode during the turn of units that have multiple action modes."},
        {"Melee", "{Melee}\n\nCurrent unit attack type - Melee"},
        {"Ranged", "{Ranged}\n\nCurrent unit attack type - Ranged"},
        {"Cast Spell", "{Cast Spell}\n\nCurrent unit attack type - Casting Spell"},
        {"Move", "{Move}\n\nUnit will now move to the specified position, instead of raising the dead from it"},
        {"Attack and Return", "{Attack and Return}\n\nUnit will now be returning to its original position after the attack"},
        {"Attack and Stay", "{Attack and Stay}\n\nUnit will remain close to the enemy after the attack"}
    };
    return texts[s_choice][explain];
}

// The buttons of the plugin "ChooseAttack" are narrower.
const char* battleButton(const char* usual, const char* narrow)
{
    return attackButton() && havePicture("of the battle", narrow, true) ? narrow : usual;
}

// ChooseAttack.dll reads the name at 0x10002CB0 and passes it to the
// 44 by 36 button at 0x10002C26. FrameNow uses frame zero for a short sheet.
const char* attackChoiceIcon()
{
    if (!attackButton())
        return "icm003.def";
    const char* name = findModText("choose_attack_type.name");
    CSprite* sprite = gemSprite(name, RType_interface, 44, 36);
    if (!sprite)
        return battleButton("icm003.def", "icmAltq.def");
    ResourceManager::Dispose(sprite);
    return name;
}

static void show(combatManager& battle, bool refresh)
{
    widget* icon = battle.mainWindow ? battle.mainWindow->GetWidget(TCombatWindow::COMBAT_ATTACK_CHOICE_ID) : NULL;
    if (icon) {
        static_cast<button*>(icon)->SetFrames(FramesPerChoice * s_choice, FramesPerChoice * s_choice + 1);
        icon->send_message(s_choice ? widget::WIDGET_CLEAR_STATUS : widget::WIDGET_SET_STATUS, widget::WIDGET_DIMMED);
        icon->set_help_text(attackChoiceText(false), attackChoiceText(true), true);
    }
    if (refresh && battle.mainWindow) {
        battle.UpdateGrid(false, true);
        battle.mainWindow->DrawWindow(false);
        UpdateBattle(0, 0, LAYOUT_WIDTH, gScreen.battleHeight);
        battle.ResetMouse();
        battle.mainWindow->combat_message(attackChoiceText(false), false, true);
    }
}

void showAttackChoice(combatManager& battle) { show(battle, false); }

// Hypnotize changes control, never the physical slot. A temporary
// controller cannot read or overwrite another hero's preference.
static const army* choiceStack(const combatManager& battle)
{
    if (unsigned(battle.currControl) >= combatManager::NUM_SIDES || selectedUnit(battle) < 0)
        return NULL;
    return battle.get_current_army();
}

static const hero* choiceOwner(const combatManager& battle)
{
    if (battle.currControl != battle.currArmyGroup ||
        unsigned(battle.currArmyGroup) >= combatManager::NUM_SIDES)
        return NULL;
    const hero* lead = battle.Heroes[battle.currArmyGroup];
    return lead && unsigned(lead->id) < kNumHeroes ? lead : NULL;
}

static bool selectAttack(AttackChoice choice)
{
    for (int i = 0; i < s_offered; ++i)
        if (s_offers[i] == choice) {
            s_choice = choice;
            s_selected = i;
            return true;
        }
    return false;
}

// GetControl and a hero's spell both rebuild the list of available actions.
// Check eligibility before applying a choice. Neither the cursor nor the
// Defend menu should alter ammunition, spell charges or creature flags.
void offerAttacks(combatManager& battle, bool afterSpell)
{
    const AttackChoice previous = s_choice;
    s_choice = AnyAttack;
    s_offered = s_selected = 0;
    const army* who = choiceStack(battle);
    const AttackChoice preference = who && battle.currControl == battle.currArmyGroup ?
        s_orders[battle.currArmyGroup][battle.currArmyIndex].preferred : AnyAttack;
    const bool cycling = attackButton();
    if ((cycling || preference != AnyAttack || setting(World::SettingAttackDigits)) &&
        !battle.InPlacementPhase && !battle.autoCombatOn && !gbGoSolo && who &&
        battle.IsLocalHuman[battle.currControl] && unsigned(who->armyType) < kNumCreatureAndSiegeWeaponTypes &&
        !Catalog::creatureSiege(who->armyType) &&
        !battle.is_computer_action(who)) {
        const int type = who->armyType;
        bool target = false;
        if (who->sMonInfo.m_numSpells)
            for (int hex = 0; hex < COMBAT_GRID_CELLS && !target; ++hex)
                target = who->can_cast_spell(hex);
        if (target) {
            // A movement alternative can replace ordinary melee in the
            // cycle. An explicit melee binding or a stack order keeps it.
            const bool move = cycling && definitionOf(type).walksOverCorpse && who->can_cast_resurrect();
            if (move)
                offer(CastAttack, MoveOnly);
            if (!move || preference != AnyAttack || setting(World::SettingAttackDigits))
                offer(CastAttack, who->can_shoot(NULL) ? AnyAttack : MeleeAttack);
        }
        if (who->can_shoot(NULL))
            offer(RangedAttack, MeleeAttack);
        if ((cycling || preference != AnyAttack) && (fliesBack(type) || marked(who, TraitReturns)))
            offer(StrikeAndReturn, StrikeAndStay);
        const hero* lead = choiceOwner(battle);
        if (!cycling)
            s_choice = AnyAttack;
        else if (lead && Catalog::creatureCommander(type))
            selectAttack(AttackChoice(s_choices[lead->id]));
        selectAttack(preference);
        if (afterSpell)
            selectAttack(previous);
    }
    // Without a choice to show the line of the spell stays.
    show(battle, afterSpell && s_offered > 0);
}

// The choices of switchMode().
static bool chosenByDigit(AttackChoice choice) { return choice >= MeleeAttack && choice <= CastAttack; }

void restoreMode(combatManager&)
{
    if (chosenByDigit(s_choice)) {
        s_choice = AnyAttack;
        s_offered = s_selected = 0;
    }
}

bool switchMode(combatManager& battle, int digit)
{
    enum { MeleeDigit = 1, ShotDigit, SpellDigit };
    const army* who = choiceStack(battle);
    const int key = digit == MeleeDigit ? MeleeAttack : digit == ShotDigit ? RangedAttack : CastAttack;
    if (!setting(World::SettingAttackDigits) || digit < MeleeDigit || digit > SpellDigit || !who ||
        // The last figure of each side, the Astral Spirit, has no other attack.
        who->armyType == TCreatureType(CatalogCreatureAstralSpiritA) ||
        who->armyType == TCreatureType(CatalogCreatureAstralSpiritD) ||
        !battle.IsLocalHuman[battle.currControl] || !selectAttack(AttackChoice(key)))
        return false;
    show(battle, true);
    return true;
}

void nextAttack(combatManager& battle)
{
    if (s_choice == AnyAttack || !s_offered)
        return;
    s_selected = (s_selected + 1) % s_offered;
    s_choice = s_offers[s_selected];
    const hero* lead = choiceOwner(battle);
    const army* who = choiceStack(battle);
    if (lead && who && Catalog::creatureCommander(who->armyType))
        s_choices[lead->id] = static_cast<unsigned char>(s_choice);
    show(battle, true);
}

bool creatureMayCast(const combatManager& battle)
{
    const army* who = choiceStack(battle);
    return (who && who->armyType == eCreatureEnchanter) ||
        (s_choice != MeleeAttack && s_choice != RangedAttack && s_choice != MoveOnly);
}
}
