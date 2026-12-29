// The Game Enhancement Mod's BattleSpellsPanel.dll, "igrik.BattleSpellsPanel".
// Ten slots belong to each player. They follow all of that player's heroes for
// one map and survive saving and loading through the ordinary ERA state trailer.
#include "platform.h"
#include "terrain.h"
#include "includes.h"
#include "army.h"
#include "cmbtmgr.h"
#include "combatwindow.h"
#include "era_display.h"
#include "era_magic.h"
#include "era_actor.h"
#include "era_buttons.h"
#include "bridge.h"
#include "era_marked_spells.h"
#include "game.h"
#include "global.h"
#include "hero.h"
#include "inputmgr.h"
#include "kb.h"
#include "misc.h"
#include "spellbookwindow.h"
#include "text.h"
#include "textresource.h"
#include "textwdgt.h"
#include "era_frame.h"
#include "state.h"

namespace Era {
int spellSlotAt(int x, int y)
{
    // Only the 47 x 36 key label above the icon takes input.
    if (x < SpellLeft + 7 || x >= SpellLeft + 54 || y < SpellFirstY || y >= SpellFirstY + SpellSlots * SpellStep)
        return -1;
    const int row = y - SpellFirstY;
    return row % SpellStep < 36 ? row / SpellStep : -1;
}

// The combat strip is drawn in the margin. A command goes only to the
// listener that declared this strip, even if several modules provide one.
static bool spellBar(int player,Listener& owner)
{
    ScreenControls e={0};
    e.screen=BattleMarginScreen;
    e.player=player;
    e.width=SpellWidth;
    e.height=SpellSlots*SpellStep;
    for (bool more=firstListener(onScreenControls,owner);more;more=nextListener(owner)) {
        ScreenControlsResult r={0};
        if (!emitOne(owner,e,r))
            continue;
        if (r.count || (r.spellBar && !subscribed(onScreenCommand,owner.module))) {
            rejectRequest(owner,"the spell bar needs a command handler and no window buttons");
            continue;
        }
        if (r.spellBar)
            return true;
    }
    return false;
}

int spellPanelSide(const combatManager& battle, int player)
{
    if (unsigned(player) >= kNumPlayers || (!battle.IsHuman[0] && !battle.IsHuman[1])
        || (battle.IsLocalHuman[0] && battle.IsLocalHuman[1]))
        return -1;
    Listener owner;
    for (int side = 0; side < 2; ++side)
        if (battle.IsLocalHuman[side] && battle.iPlayer[side] == player && battle.Heroes[side]
            && battle.can_cast_spells(ECombatSide(side), true) && spellBar(player,owner))
            return side;
    return -1;
}

SpellID markedSpell(int player, int slot)
{
    if (unsigned(player) >= kNumPlayers || unsigned(slot) >= SpellSlots)
        return eSpellNone;
    int spell = read(BattleBookmark, player * SpellSlots + slot);
    return spell < eSpellFirstCombatSpell || spell >= kNumSpells ? eSpellNone : SpellID(spell);
}

void markSpell(int player, int slot, SpellID spell)
{
    if (unsigned(player) >= kNumPlayers || unsigned(slot) >= SpellSlots)
        return;
    if (spell == eSpellNone || (spell >= eSpellFirstCombatSpell && spell < kNumSpells))
        store(BattleBookmark, player * SpellSlots + slot, spell == eSpellNone ? 0 : int(spell));
}

int spellChoices(const hero& who, SpellID (&spells)[kNumCombatSpells])
{
    int count = 0;
    for (int id = eSpellFirstCombatSpell; id < kNumSpells; ++id)
        if (spellVisible(who,id,false))
            spells[count++] = SpellID(id);
    return count;
}

static int markAction(const combatManager& battle, int side, int slot, const message* msg, Listener& who)
{
    if (unsigned(side)>=2 || side!=battle.currControl || !battle.IsLocalHuman[side] ||
        !battle.Heroes[side] || unsigned(slot)>=SpellSlots || unsigned(battle.iPlayer[side])>=kNumPlayers)
        return RequestNone;
    Listener controls;
    if (!spellBar(battle.iPlayer[side],controls))
        return RequestNone;
    ScreenCommand e={0};
    e.screen=BattleMarginScreen;
    e.role=TargetMarkedSpell;
    e.player=battle.iPlayer[side];
    e.hero=battle.Heroes[side]->id;
    e.slot=slot;
    e.spell=markedSpell(e.player,slot);
    e.localSide=true;
    e.tactics=battle.InPlacementPhase;
    e.cast=battle.bSpellsCast[side]!=0;
    e.unlimited=battle.DebugNoSpellLimit;
    if (!msg) {
        e.device=InputKeyboard;
        screenKey(e,'0'+(slot+1)%SpellSlots);
        e.down=true;
    } else {
        e.device=msg->id==MESSAGE_RIGHT_BUTTON_DOWN ? InputRight : InputLeft;
        e.down=msg->id!=MESSAGE_LEFT_BUTTON_UP;
        e.digit=-1;
        screenModifiers(e,msg->qualifier);
    }
    ScreenCommandResult r={0};
    return screenCommand(e,r,who,&controls) ? r.action : RequestNone;
}

SpellID spellOnKey(const combatManager& battle, int side, int key)
{
    if (key < KEYCODE_1 || key >= KEYCODE_1 + SpellSlots)
        return eSpellNone;
    const int slot=key-KEYCODE_1;
    Listener who;
    if (markAction(battle,side,slot,NULL,who)!=RequestCast || battle.InPlacementPhase ||
        (battle.bSpellsCast[side] && !battle.DebugNoSpellLimit))
        return eSpellNone;
    return markedSpell(battle.iPlayer[side],slot);
}

// Use the same signed balance, terrain and opposing army as the spellbook
// and the actual cast. A pending order can outlive its original quote.
bool canPayBattleSpell(const combatManager& battle, int side, SpellID spell)
{
    if (unsigned(side) >= 2 || !battle.Heroes[side] || spell < eSpellFirstCombatSpell || spell >= kNumSpells)
        return false;
    const hero* caster = battle.Heroes[side];
    const SpellQuote quote=spellQuote(*caster,spell,battle.ArmyGroups[1-side],battle.m_magicTerrain,false);
    if (quote.affordable)
        return true;
    std::string points = format_string((*GameText)[GENERAL_TEXT_SPELL_POINTS_INSUFFICIENT_FORMAT],
                                       quote.cost, int(caster->mana));
    std::string text = format_string("{%s} \n\n %s", akSpellTraits[spell].m_name, points.c_str());
    NormalDialog(text.c_str(), NORMAL_DIALOG_DEFAULT, DIALOG_CENTER, DIALOG_CENTER, RES_SPELL, spell);
    return false;
}

bool markedSpellKey(combatManager& battle, int side, int key)
{
    SpellID spell = spellOnKey(battle, side, key);
    if (spell == eSpellNone)
        return false;
    const hero* caster = battle.Heroes[side];
    if (!spellVisible(*caster,spell,false)) {
        NormalDialog((*GameText)[GENERAL_TEXT_NO_ACTIVE_SPELLS], NORMAL_DIALOG_DEFAULT);
        return true;
    }
    if (!canPayBattleSpell(battle, side, spell))
        return true;
    battle.InitiateSpell(spell, combatManager::eCasterHero);
    battle.ResetMouse();
    return true;
}

void markedSpellHint(combatManager& battle, int side, int slot)
{
    SpellID spell = markedSpell(battle.iPlayer[side], slot);
    const char* name = spell == eSpellNone ? (*GameText)[GENERAL_TEXT_EMPTY] : akSpellTraits[spell].m_name;
    ScreenHint hint={HintMarkedSpell};
    hint.screen=BattleMarginScreen;
    hint.player=battle.iPlayer[side];
    hint.slot=slot;
    strncpy(hint.name,name,sizeof(hint.name)-1);
    strcpy(hint.original,hint.name);
    const std::string text=screenHint(hint);
    // The slot hint takes priority even during the combat log's hold time.
    battle.mainWindow->combat_message(text.c_str(), false, true);
}

namespace {
void description(const combatManager& battle, int side, SpellID spell, int x, int y)
{
    std::string text = TSpellbookWindow::get_spell_description(spell, battle.Heroes[side], false,
                                                              battle.m_magicTerrain);
    MarginPopup popup;
    NormalDialog(text.c_str(), NORMAL_DIALOG_POPUP, x, y, RES_SPELL, spell);
}

// Up to eight 48 x 36 pictures per row. The original leaves room for an
// extra row when the last row is exactly full.
//   +-------------------------------+
//   | [ ] [ ] [ ] [ ] [ ] [ ] [ ] [ ] |
//   | [ ] [ ] [ ]                   |
//   |         spell name            |
//   +-------------------------------+
class SpellChooser : public FrameWindow {
    const combatManager& m_battle;
    int m_side;
    textWidget* m_hint;
    int m_hovered;
    SpellID m_choice;

public:
    SpellChooser(const combatManager& battle, int side, int left, int top, const SpellID* spells, int count)
        : FrameWindow(0, 0, 38 + 50 * min(count, 8), 96 + 38 * (count / 8)),
          m_battle(battle), m_side(side), m_hovered(NO_WIDGET_ID), m_choice(eSpellNone)
    {
        x = left;
        y = min(top, SCREEN_HEIGHT + fieldTop() - height - 16);
        frame(battle.iPlayer[side], false);
        // The released WoG archives have no HD_TStat.pcx. Keep the line on the
        // dialog's own leather when that optional picture is absent.
        if (ResourceManager::PointToBitmapResource("HD_TStat.pcx"))
            append(new bitmapBorder(8, height - 26, width - 16, 18, NO_WIDGET_ID,
                                    "HD_TStat.pcx", widget::BITMAP_BORDER));
        m_hint = new textWidget(8, height - 26, width - 16, 18, "", "smalfont.fnt", font::PRIMARY, 4,
                                font::CENTER_JUSTIFIED | font::VERT_CENTER_JUSTIFIED);
        append(m_hint);
        for (int i = 0; i < count; ++i)
            append(new iconWidget(20 + 50 * (i % 8), 20 + 38 * (i / 8), 48, 36, spells[i],
                                  "spellint.def", spells[i] + 1));
    }

    virtual int handle_message(message& msg)
    {
        if ((msg.id == MESSAGE_KEY_DOWN && msg.codeX == KEYCODE_ESCAPE)
            || (msg.id == MESSAGE_LEFT_BUTTON_DOWN &&
                (msg.mouseX < x || msg.mouseX >= x + width || msg.mouseY < y || msg.mouseY >= y + height)))
            return finish(msg, DIALOG_RETURN_CANCEL);
        if (msg.id == MESSAGE_MOUSE_MOVE) {
            int item = findWidget(msg.mouseX, msg.mouseY);
            if (item != m_hovered) {
                m_hovered = item;
                m_hint->SetText(item >= eSpellFirstCombatSpell && item < kNumSpells ? akSpellTraits[item].m_name : "");
                DrawWindow(true);
            }
        } else if (msg.id == MESSAGE_WIDGET && msg.codeY >= eSpellFirstCombatSpell && msg.codeY < kNumSpells) {
            SpellID spell = SpellID(msg.codeY);
            if (msg.codeX == widget::WIDGET_RIGHT_SELECT)
                description(m_battle, m_side, spell, DIALOG_CENTER, DIALOG_CENTER);
            if (msg.codeX == widget::WIDGET_DESELECT) {
                m_choice = spell;
                return finish(msg, spell);
            }
        }
        return MESSAGE_DISPATCH_CONSUME;
    }

    SpellID choose()
    {
        MarginPopup popup;
        show();
        return m_choice;
    }
};
}

bool markedSpellClick(combatManager& battle, int side, int slot, const message& msg)
{
    Listener who;
    const int action=markAction(battle,side,slot,&msg,who);
    if (action!=RequestInspect && action!=RequestAssign && action!=RequestClear)
        return false;
    const int player=battle.iPlayer[side];
    if (action==RequestInspect) {
        SpellID spell = markedSpell(player, slot);
        if (spell != eSpellNone)
            description(battle, side, spell, msg.mouseX, msg.mouseY);
        return false;
    }
    SpellID choice = eSpellNone;
    if (action==RequestAssign) {
        SpellID spells[kNumCombatSpells];
        int count = spellChoices(*battle.Heroes[side], spells);
        if (!count)
            return false;
        const MemoryActor actor=MemoryActor::forMap();
        const hero* caster=battle.Heroes[side];
        const SpellID old=markedSpell(player,slot);
        SpellChooser chooser(battle, side, msg.mouseX, msg.mouseY, spells, count);
        choice = chooser.choose();
        if (choice==eSpellNone || !actor.current() || !activeListener(who) || gpCombatManager!=&battle ||
            battle.currControl!=side || battle.iPlayer[side]!=player || battle.Heroes[side]!=caster ||
            !battle.IsLocalHuman[side] || markedSpell(player,slot)!=old || !spellVisible(*caster,choice,false))
            return false;
    }
    markSpell(player, slot, choice);
    return true;
}
}
