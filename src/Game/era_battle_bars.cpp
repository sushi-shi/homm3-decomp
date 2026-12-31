// H3.ERA.BattleQueue.dll and BattleSpellsPanel.dll. Their bars stand beside
// the battle window, so actions can redraw just the changed bar.
#include "platform.h"
#include "terrain.h"
#include "includes.h"
#include "advmgr.h"
#include "army.h"
#include "bitmap16.h"
#include "bitmap816.h"
#include "canvas.h"
#include "cmbtmgr.h"
#include "combatwindow.h"
#include "csprite.h"
#include "era.h"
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
#include "screengeometry.h"
#include "wingraph.h"
#include "winmgr.h"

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

// The place of a bar, relative to the battle window, and what was on the
// screen there. It returns with the end of the bar.
class BarPlace {
    int m_left;
    Bitmap16Bit m_behind;
    BarPlace(const BarPlace&);
    void operator=(const BarPlace&);

public:
    BarPlace(int left, int width) : m_left(left), m_behind(width, BarHeight)
    {
        m_behind.Grab(gpWindowManager->screenBitmap, gScreen.battleX + left, gScreen.battleY + BarTop);
    }
    ~BarPlace()
    {
        draw(m_behind);
        update();
    }
    void draw(const Bitmap16Bit& image) const
    {
        image.Draw(0, 0, image.GetWidth(), BarHeight, gpWindowManager->screenBitmap,
                   gScreen.battleX + m_left, gScreen.battleY + BarTop, false);
    }
    void update() const { UpdateBattle(m_left, BarTop, m_behind.GetWidth(), BarHeight); }
};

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
    BarPlace place;
    BattleTurn turns[QueueSize];
    int count, selected;
    army* outlined;
    Bitmap16Bit ground, image;
    TResourcePtr<CSprite> frames, portraits;
    TResourcePtr<Bitmap816> turret;
    TResourcePtr<font> tiny, numbers;

    void present() const
    {
        place.draw(image);
        if (selected >= 0) {
            unsigned short color = static_cast<unsigned short>(selected ? RGBto16(0, 255, 255) : RGBto16(255, 255, 0));
            for (int i = 0; i < 2; ++i)
                gpWindowManager->screenBitmap->FrameRect(gScreen.battleX + CellLeft + i,
                                                         gScreen.battleY + Step * selected + i,
                                                         CellWidth - 2 * i, CellHeight - 2 * i, color);
        }
        place.update();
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
        : place(QueueLeft, QueueWidth), count(0), selected(-1), outlined(NULL), ground(QueueWidth, BarHeight), image(QueueWidth, BarHeight),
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

    army* at(int index) const { return index >= 0 && index < count ? turns[index].stack : NULL; }

    int first(army* who) const
    {
        for (int i = 0; i < count; ++i)
            if (turns[i].stack == who)
                return i;
        return -1;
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
        selected = -1;
        count = upcomingTurns(battle, battle.is_in_second_phase(), turns, QueueSize);
        ground.Draw(0, 0, QueueWidth, BarHeight, &image, 0, 0, false);
        for (int i = 0; i < QueueSize; ++i)
            drawCell(battle, i);
        present();
    }
};

TurnBar* s_queue;
BarPlace* s_spells;
int s_spellSide = -1;
int s_pressedSlot = -1;

bool enabled(const combatManager& battle)
{
    return plugins() && roomForPanels() && !battle.IsQuickCombat() && !gbGoSolo && !battle.bBattleOver;
}

// The queue of the HD edition under the battlefield shows the same turns.
bool queueUnderField() { return TCombatWindow::ChooseLayout() == COMBAT_PANEL_QUEUE; }
bool withQueue() { return settings().battleQueue && queueInstalled() && !queueUnderField(); }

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
    s_spells->draw(image);
    s_spells->update();
}
}

int queueCellAt(int x, int y)
{
    if (x < CellLeft || x >= CellLeft + CellWidth || y < 0 || y >= Step * QueueSize || y % Step >= CellHeight)
        return -1;
    return y / Step;
}

// With the bars the hero and creature windows start six pixels outside the
// field, if they are not there anyway. The spells move the left pair 59 pixels
// further, the queue the right 52.
void battleInfoPositions(int& left, int& right)
{
    if (!gpCombatManager || !enabled(*gpCombatManager))
        return;
    if (left >= 0) {
        left = -78 - 6;
        right = LAYOUT_WIDTH + 6;
    }
    if (spellSide(*gpCombatManager) >= 0)
        left -= 59;
    if (withQueue())
        right += 52;
}

void closeBattleBars()
{
    delete s_queue;
    s_queue = NULL;
    delete s_spells;
    s_spells = NULL;
    s_spellSide = s_pressedSlot = -1;
}

void openBattleBars(combatManager& battle)
{
    closeBattleBars();
    if (!battle.mainWindow || !enabled(battle))
        return;
    if (withQueue()) {
        s_queue = new TurnBar;
        s_queue->refresh(battle);
    }
    s_spellSide = spellSide(battle);
    if (s_spellSide >= 0) {
        s_spells = new BarPlace(SpellBarLeft, SpellWidth);
        drawSpells(battle);
    }
}

void refreshBattleBars(combatManager& battle)
{
    if (battle.bBattleOver || gbGoSolo || battle.IsQuickCombat())
        closeBattleBars();
    else if (s_queue)
        s_queue->refresh(battle);
    else if (plugins() && battle.mainWindow && queueUnderField())
        battle.mainWindow->UpdateBattleQueue();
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
    // Relative to the battle window, as the bars are.
    const int pointerX = msg.mouseX - gScreen.battleX, pointerY = msg.mouseY - gScreen.battleY;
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
            s_pressedSlot = spellSlotAt(pointerX, pointerY);
            if (s_pressedSlot >= 0)
                return true;
        }
        if (msg.id == MESSAGE_LEFT_BUTTON_UP || msg.id == MESSAGE_RIGHT_BUTTON_DOWN) {
            const int slot = spellSlotAt(pointerX, pointerY);
            const bool clicked = msg.id == MESSAGE_RIGHT_BUTTON_DOWN || s_pressedSlot == slot;
            s_pressedSlot = -1;
            if (slot >= 0 && clicked) {
                if (markedSpellClick(battle, s_spellSide, slot, msg) && s_spellSide >= 0)
                    drawSpells(battle);
                return true;
            }
        }
    }
    if (!s_queue || msg.id != MESSAGE_RIGHT_BUTTON_DOWN)
        return false;
    army* stack = s_queue->at(queueCellAt(pointerX, pointerY));
    if (!stack || !combatManager::ValidHex(stack->gridIndex))
        return false;
    battle.ViewArmy(stack, true);
    battle.ResetMouse();
    return true;
}
}
