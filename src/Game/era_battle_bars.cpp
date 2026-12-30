// H3.ERA.BattleQueue.dll and BattleSpellsPanel.dll. Their backgrounds are
// outside the 800 x 600 battlefield, so actions can redraw just the changed bar.
#include "platform.h"
#include "terrain.h"
#include "includes.h"
#include "advmgr.h"
#include "army.h"
#include "bitmap16.h"
#include "bitmap816.h"
#include "cmbtmgr.h"
#include "csprite.h"
#include "era.h"
#include "era_none.h"
#include "era_battle_bars.h"
#include "era_display.h"
#include "era_language.h"
#include "era_marked_spells.h"
#include "era_rules.h"
#include "bridge.h"
#include "era_pixels.h"
#include "era_settings.h"
#include "era_turns.h"
#include "font.h"
#include "game.h"
#include "global.h"
#include "inputmgr.h"
#include "message.h"
#include "resourceptr.h"
#include "wingraph.h"

#include <stdio.h>

namespace Era {
namespace {
enum {
    BarTop = -4, BarHeight = 630,
    QueueLeft = 803, QueueWidth = 54, CellLeft = 809, CellWidth = 42, CellHeight = 50, Step = 52,
    AttackDigits = 3        // 1 to 3 choose how the stack attacks, see switchMode
};

static void panelGround(Bitmap16Bit& image, const char* name)
{
    TResourcePtr<Bitmap816> leather(ResourceManager::GetBitmap816(name));
    if (!leather.get())
        image.FillRect(0, 0, image.GetWidth(), BarHeight, 0);
    for (int y = 0; leather.get() && y < BarHeight; y += 256)
        leather->Draw(0, 0, image.GetWidth(), min(256, BarHeight - y), &image, 0, y, false);
    drawPanelEdge(image);
}

static void clearBar(int x, int width)
{
    if (Bitmap16Bit* screen = battleDisplay()) {
        screen->FillRect(fieldLeft() + x, fieldTop() + BarTop, width, BarHeight, 0);
        updateMargin(x, BarTop, width, BarHeight);
    }
}

static void drawIcon(CSprite& sprite, int frame, Bitmap16Bit& image, int x, int y)
{
    sprite.Draw(0, sprite.HasFrame(0, frame) ? frame : 0, 0, 0, sprite.GetWidth(), sprite.GetHeight(),
                &image, x, y, false, true);
}

static const char* turretName(int index)
{
    const char* key = index == combatManager::UPPER_TOWER_GRIDINDEX ? "BattleQueue.top_turret"
        : index == combatManager::LOWER_TOWER_DRAW_GRIDINDEX ? "BattleQueue.bottom_turret" : "BattleQueue.keep";
    return modText(key);
}

//        x 803       809                 851
//           |  round  +-------------------+  y = 52*i
//           |         |      portrait     |
//           |         |        count      |
//           |         +-------------------+  y + 50
//            <----------- 54 -------------->
class TurnBar {
    BattleTurn turns[QueueSize];
    int count, selected;
    army* outlined;
    Bitmap16Bit ground, image;
    TResourcePtr<CSprite> frames, portraits;
    TResourcePtr<Bitmap816> turret;
    TResourcePtr<font> tiny, numbers;

    void present() const
    {
        Bitmap16Bit* screen = battleDisplay();
        if (!screen)
            return;
        image.Draw(0, 0, QueueWidth, BarHeight, screen, fieldLeft() + QueueLeft, fieldTop() + BarTop, false);
        if (selected >= 0) {
            unsigned short color = static_cast<unsigned short>(selected ? RGBto16(0, 255, 255) : RGBto16(255, 255, 0));
            for (int i = 0; i < 2; ++i)
                screen->FrameRect(fieldLeft() + CellLeft + i, fieldTop() + Step * selected + i,
                                  CellWidth - 2 * i, CellHeight - 2 * i, color);
        }
        updateMargin(QueueLeft, BarTop, QueueWidth, BarHeight);
    }

    void drawCell(const combatManager& battle, int i)
    {
        const int x = CellLeft - QueueLeft;
        const int y = Step * i - BarTop;
        const army* stack = at(i);
        int player = stack ? battle.iPlayer[stack->group] : NO_PLAYER;
        drawIcon(*frames, unsigned(player) < kNumPlayers ? player : kNumPlayers, image, x, y);
        bool tower = stack && stack->armyType == eCreatureArrowTower;
        if (tower && turret.get())
            turret->Draw(0, 0, 32, 32, &image, x + 5, y + 4, false);
        else
            drawIcon(*portraits, stack && !tower ? stack->armyType + CREATURE_PORTRAIT_FIRST_FRAME : 0, image, x + 5, y + 4);
        if (!stack)
            return;
        char troops[16];
        turnCount(stack->numTroops, troops);
        tiny->DrawBoundedString(tower ? turretName(stack->gridIndex) : troops, &image,
                                x + 1, y + 34, 41, 15, font::PRIMARY,
                                font::CENTER_JUSTIFIED | font::BOTTOM_JUSTIFIED);
        if (!i || turns[i].round != turns[i - 1].round) {
            char round[16];
            i32 first = battle.turn_number + 1;
            if (!battle.InPlacementPhase && battle.BattleTacticsAdvantage)
                --first;
            sprintf(round, "%d", first + turns[i].round);
            numbers->DrawBoundedString(battle.InPlacementPhase ? "*" : round, &image,
                                       0, y - 1, 46, 32, font::PRIMARY, font::RIGHT_JUSTIFIED);
        }
    }

public:
    TurnBar()
        : count(0), selected(NoRow), outlined(NULL), ground(QueueWidth, BarHeight), image(QueueWidth, BarHeight),
          frames(ResourceManager::GetSprite("BQframes.def")), portraits(ResourceManager::GetSprite("cprsmall.def")),
          turret(ResourceManager::PointToBitmapResource("BQTurret.pcx")
                     ? ResourceManager::GetBitmap816("BQTurret.pcx") : NULL),
          tiny(ResourceManager::GetFont("tiny.fnt")), numbers(ResourceManager::GetFont("Verd10B.fnt"))
    {
        panelGround(ground, "DlgBluBk.pcx");
    }

    ~TurnBar()
    {
        if (outlined)
            outlined->set_queue_outline(false);
    }

    void remap(int oldGreenBits)
    {
        ground.Remap(oldGreenBits);
        image.Remap(oldGreenBits);
    }

    army* at(int index) const { return index >= 0 && index < count ? turns[index].stack : NULL; }

    int first(army* who) const
    {
        for (int i = 0; i < count; ++i)
            if (turns[i].stack == who)
                return i;
        return NoRow;
    }

    void mark(combatManager& battle, int index, bool fromQueue)
    {
        army* who = fromQueue ? at(index) : NULL;
        if (who == battle.m_selectorArmy)
            who = NULL;
        if (who != outlined) {
            if (outlined)
                outlined->set_queue_outline(false);
            outlined = who && !who->is_in_area_highlight() ? who : NULL;
            if (outlined)
                outlined->set_queue_outline(true);
            battle.DrawFrame();
        }
        if (index != selected) {
            selected = index;
            present();
        }
    }

    void refresh(combatManager& battle)
    {
        if (outlined) {
            outlined->set_queue_outline(false);
            outlined = NULL;
        }
        selected = NoRow;
        count = upcomingTurns(battle, battle.is_in_second_phase(), turns);
        ground.Draw(0, 0, QueueWidth, BarHeight, &image, 0, 0, false);
        for (int i = 0; i < QueueSize; ++i)
            drawCell(battle, i);
        present();
    }
};

TurnBar* s_queue;
bool s_wideBattle;
int s_spellSide = CatalogSideNone;
int s_pressedSlot = NoRow;

bool enabled(const combatManager& battle)
{
    return plugins() && roomForPanels(displayWidth(), displayHeight()) && battleDisplay()
        && !battle.IsQuickCombat() && !gbGoSolo && !battle.bBattleOver;
}

bool withQueue() { return settings().battleQueue && queueInstalled(); }

int spellSide(const combatManager& battle)
{
    return spellPanelSide(battle, gpGame->GetLocalPlayerGamePos());
}

void drawSpells(const combatManager& battle)
{
    Bitmap16Bit image(SpellWidth, BarHeight);
    panelGround(image, "DiBoxBck.pcx");
    TResourcePtr<CSprite> pictures(ResourceManager::GetSprite("spellint.def"));
    TResourcePtr<font> numbers(ResourceManager::GetFont("Verd10B.fnt"));
    for (int i = 0; i < SpellSlots; ++i) {
        int y = SpellFirstY + SpellStep * i - BarTop;
        int spell = markedSpell(battle.iPlayer[s_spellSide], i);
        drawIcon(*pictures, spell + ACTIVE_SPELL_FIRST_FRAME, image, 6, y);
        char key[2] = { char('0' + (i + 1) % SpellSlots), 0 };
        numbers->DrawBoundedString(key, &image, 7, y, 47, 36, font::PRIMARY,
                                   font::RIGHT_JUSTIFIED | font::BOTTOM_JUSTIFIED);
    }
    image.Draw(0, 0, SpellWidth, BarHeight, battleDisplay(), fieldLeft() + SpellBarLeft, fieldTop() + BarTop, false);
    updateMargin(SpellBarLeft, BarTop, SpellWidth, BarHeight);
}
}

int queueCellAt(int x, int y)
{
    if (x < CellLeft || x >= CellLeft + CellWidth || y < 0 || y >= Step * QueueSize || y % Step >= CellHeight)
        return NoRow;
    return y / Step;
}

// On a wide screen the hero and creature windows start six pixels outside
// the field. The spells move the left pair 59 pixels, the queue the right 52.
void battleInfoPositions(int& left, int& right)
{
    if (!gpCombatManager || !enabled(*gpCombatManager))
        return;
    left = -78 - 6 - (spellSide(*gpCombatManager) >= 0 ? 59 : 0);
    right = SCREEN_WIDTH + 6 + (withQueue() ? 52 : 0);
}

void closeBattleBars()
{
    delete s_queue;
    s_queue = NULL;
    if (s_wideBattle) {
        // A popup can still be open when the last unit dies or the player quits.
        clearBar(-fieldLeft(), fieldLeft());
        clearBar(SCREEN_WIDTH, fieldLeft());
        s_wideBattle = false;
    }
    s_spellSide = s_pressedSlot = NoRow;
}

void openBattleBars(combatManager& battle)
{
    closeBattleBars();
    if (!battle.mainWindow || !enabled(battle))
        return;
    s_wideBattle = true;
    if (withQueue()) {
        s_queue = new TurnBar;
        s_queue->refresh(battle);
    }
    s_spellSide = spellSide(battle);
    if (s_spellSide >= 0)
        drawSpells(battle);
}

void refreshBattleBars(combatManager& battle)
{
    if (!s_wideBattle)
        return;
    if (battle.bBattleOver || gbGoSolo || battle.IsQuickCombat())
        closeBattleBars();
    else if (s_queue)
        s_queue->refresh(battle);
}

void remapBattleBars(int oldGreenBits)
{
    // Unlike the spell strip, the queue retains two pictures between actions.
    if (s_queue)
        s_queue->remap(oldGreenBits);
}

void pointAtBar(combatManager& battle, int x, int y)
{
    if (s_queue)
        s_queue->mark(battle, queueCellAt(x, y), true);
    if (s_spellSide >= 0) {
        int slot = spellSlotAt(x, y);
        if (slot >= 0)
            markedSpellHint(battle, s_spellSide, slot);
    }
}

void markQueueStack(combatManager& battle, int hex, SpellID spell)
{
    if (!s_queue)
        return;
    army* stack = NULL;
    if (combatManager::ValidHex(hex) && !combatManager::InInvisibleColumn(hex)) {
        if (spell == eSpellResurrection || spell == eSpellAnimateDead)
            stack = battle.find_resurrection_target(spell, battle.currControl, hex, combatManager::eCasterHero);
        else if (battle.cell[hex].HasArmy())
            stack = battle.cell[hex].get_army();
    }
    s_queue->mark(battle, s_queue->first(stack), false);
}

bool battleBarInput(combatManager& battle, const message& msg)
{
    if (s_spellSide >= 0 && s_spellSide == battle.currControl) {
        if (msg.id == MESSAGE_KEY_DOWN) {
            // Pinned spells use keyboard order (1 through 0). Bindings are
            // indexed by the digit printed on the key.
            const int slot = msg.codeX - KEYCODE_1;
            const bool mode = (msg.qualifier & MESSAGE_MODIFIER_SHIFT_KEYS) && unsigned(slot) < SpellSlots &&
                slot < AttackDigits && setting(World::SettingAttackDigits);
            if (!mode && markedSpellKey(battle, s_spellSide, msg.codeX))
                return true;
        }
        if (msg.id == MESSAGE_LEFT_BUTTON_DOWN) {
            s_pressedSlot = spellSlotAt(msg.mouseX, msg.mouseY);
            if (s_pressedSlot >= 0)
                return true;
        }
        if (msg.id == MESSAGE_LEFT_BUTTON_UP || msg.id == MESSAGE_RIGHT_BUTTON_DOWN) {
            const int slot = spellSlotAt(msg.mouseX, msg.mouseY);
            const bool clicked = msg.id == MESSAGE_RIGHT_BUTTON_DOWN || s_pressedSlot == slot;
            s_pressedSlot = NoRow;
            if (slot >= 0 && clicked) {
                if (markedSpellClick(battle, s_spellSide, slot, msg) && s_spellSide >= 0)
                    drawSpells(battle);
                return true;
            }
        }
    }
    if (!s_queue || msg.id != MESSAGE_RIGHT_BUTTON_DOWN)
        return false;
    army* stack = s_queue->at(queueCellAt(msg.mouseX, msg.mouseY));
    if (!stack || !combatManager::ValidHex(stack->gridIndex))
        return false;
    battle.ViewArmy(stack, true);
    battle.ResetMouse();
    return true;
}
}
