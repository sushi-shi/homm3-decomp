// Port-only exercise of the real wide display. See ../wide_battle.py. The regular
// picture oracle stays at the original 800 x 600 and never requests these commands.
#include "map_drag.h"

static int g_wideChecks;

// Exercise the registry path in the sandbox's private Wine prefix. ReadPrefs
// clears gConfig first, so an omitted or rejected value cannot pass by chance.
static void checkCombatSpeeds()
{
    const configStruct before = gConfig;
    gConfig.soundOn = 7;
    gConfig.MoveReminder = 1;
    WritePrefs();
    HKEY key;
    if (openPreferences(&key) != ERROR_SUCCESS)
        fail("cannot reach the game's preferences");
    LONG music = RegDeleteValueA(key, "Music Volume");
    LONG speed = RegDeleteValueA(key, "Combat Speed");
    RegCloseKey(key);
    if (music != ERROR_SUCCESS || speed != ERROR_SUCCESS)
        fail("cannot prepare a partially populated preferences key");
    ReadPrefs();
    if (gConfig.soundOn != 7 || !gConfig.MoveReminder || gConfig.musicOn != 1 ||
        gConfig.iCombatSpeed != COMBAT_SPEED_FAST)
        fail("missing music and speed values should take ERA defaults while other preferences survive");

    const float factors[] = { 1.f, .63f, .4f, .3f, .2f, .1f, .075f, .05f, .025f, .01f };
    if (COMBAT_SPEED_COUNT != sizeof(factors) / sizeof(*factors))
        fail("there must be ten combat speeds");
    for (int level = 0; level < COMBAT_SPEED_COUNT; ++level) {
        gConfig.iCombatSpeed = level;
        WritePrefs();
        ReadPrefs();
        if (gConfig.iCombatSpeed != level || combatManager::CombatSpeedMod[level] != factors[level])
            fail("combat speed %d did not survive reloading the preferences", level);
        Era::checkSpeed();
        if (gConfig.iCombatSpeed != level)
            fail("the adventure map changed combat speed %d after the reload", level);
    }
    gConfig.iCombatSpeed = COMBAT_SPEED_COUNT;
    WritePrefs();
    ReadPrefs();
    if (gConfig.iCombatSpeed != COMBAT_SPEED_SLOW)
        fail("an invalid combat speed survived reloading");
    gConfig = before;
    WritePrefs();
}

// Draw a real stack's number box over a known place on the back buffer.
// The first row of the three-pixel strip is at y - 4 + 1.
static void checkHealthBar(combatManager& battle)
{
    army& stack = *battle.get_current_army();
    const int damage = stack.residualDamage;
    const bool hurt = stack.bSomeUnitsDamaged;
    const Era::Settings before = Era::settings();
    Bitmap16Bit* screen = gpWindowManager->screenBitmap;
    Bitmap16Bit saved(32, 32);
    screen->Draw(340, 296, 32, 32, &saved, 0, 0, false);
    screen->FillRect(340, 296, 32, 32, 0);
    Era::settings().healthBar = 0;
    Era::settings().barHeld = 0;
    Era::settings().barShift = 4;
    Era::settings().barProgressive = 1;
    Era::healthBar(stack, 340, 300);
    if (*screen->GetMap(341, 297))
        fail("a disabled health bar wrote to the battlefield");
    Era::settings().healthBar = 1;
    Era::settings().barHeld = 1;
    Era::settings().barKey = VK_SHIFT;
    hold(0);
    Era::healthBar(stack, 340, 300);
    if (*screen->GetMap(341, 297))
        fail("a hold-to-show health bar appeared without its key");
    hold(MESSAGE_MODIFIER_SHIFT);
    Era::healthBar(stack, 340, 300);
    hold(0);
    if (!*screen->GetMap(341, 297))
        fail("holding the configured health key did not reveal the bar");
    Era::settings().barHeld = 0;
    screen->FillRect(340, 296, 32, 32, 0);
    stack.residualDamage = stack.sMonInfo.hitPoints / 2;
    stack.bSomeUnitsDamaged = true;
    Era::woundTaken(stack, true, 0);
    Era::healthBar(stack, 340, 300);
    Era::Rgb green = Era::splitColor(*screen->GetMap(368, 297));
    if (green.green <= green.red || green.green <= green.blue)
        fail("health changed before the target reacted to a blow");
    stack.bSomeUnitsDamaged = false;
    Era::woundSeen(stack);
    Era::healthBar(stack, 340, 300);
    Era::Rgb yellow = Era::splitColor(*screen->GetMap(341, 297));
    Era::Rgb lost = Era::splitColor(*screen->GetMap(368, 297));
    if (yellow.red < 240 || yellow.green < 120 || yellow.blue > 20 ||
        lost.red > 40 || lost.green > 40 || lost.blue > 40)
        fail("the strip did not show the creature's remaining and lost health");
    stack.residualDamage = stack.sMonInfo.hitPoints * 7 / 8;
    Era::healthBar(stack, 340, 300);
    Era::Rgb red = Era::splitColor(*screen->GetMap(341, 297));
    if (red.red < 190 || red.green > 80 || red.blue > 80)
        fail("the creature's last eighth of health should be red");
    saved.Draw(0, 0, 32, 32, screen, 340, 296, false);
    stack.residualDamage = damage;
    stack.bSomeUnitsDamaged = hurt;
    Era::settings() = before;
}

static int marginPixels(int left, int top, int width, int height)
{
    Bitmap16Bit* display = Era::battleDisplay();
    int count = 0;
    for (int y = 0; y < height; ++y) {
        const unsigned short* row = display->GetMap(Era::fieldLeft() + left, Era::fieldTop() + top + y);
        for (int x = 0; x < width; ++x)
            if (row[x])
                ++count;
    }
    return count;
}

static void checkWideDisplay()
{
    Bitmap16Bit* display = Era::battleDisplay();
    if (!display || display->GetWidth() != 1280 || display->GetHeight() != 720 ||
        gpWindowManager->screenBitmap->GetPitch() != 1600)
        fail("wide battle needs a 1280 x 720 display with the game's 800-pixel stride");
    POINT origin = { 0, 0 };
    if (!ClientToScreen(hwndApp, &origin) || origin.x + Era::fieldLeft() < 150 ||
        origin.x + Era::fieldLeft() + 950 > GetSystemMetrics(SM_CXSCREEN))
        fail("wide battle panels would be outside the desktop");
}

enum WideFight { WideClosed, WideNormal, WideQueueOff, WideNoBook, WideTactics, WideRetry, WideEscape };

// On the town screen the guild asks how many buildings the player owns.
// The den on the map always reveals everything, but reports the same count.
static void checkWideGuild()
{
    const int owned = gpGame->GetNumThievesGuilds(gpGame->GetLocalPlayerGamePos());
    const std::string expected = format_string("Displayed thieves guild information: %d of 5",
                                               __max(0, __min(owned, 5)));
    for (int i = 0; i < 2; ++i) {
        TThievesGuildWindow guild(i ? 99 : -1);
        if (textsOf(&guild).find(expected) == std::string::npos)
            fail("the wide %s lacked the player's guild count", i ? "den of thieves" : "thieves guild");
    }
    record("wide\tguild");
}

static void prepareWideBattle(int test)
{
    // Both F4 and the Combat settings page write preferences before the
    // final registry round trips. Check the sandbox before the first fight.
    char sandbox[2];
    if (GetEnvironmentVariableA("H3ERA_ORACLE_PRIVATE_PREFIX", sandbox, sizeof(sandbox)) != 1 || sandbox[0] != '1')
        fail("wide battle checks need the sandbox's private Wine prefix");
    checkWideDisplay();
    if (g_wideChecks == WideRetry)
        fail("the results button did not start a rematch");
    if (g_wideChecks == WideEscape)
        fail("Escape on the results screen did not start a rematch");
    if (test < WideClosed || test > WideTactics)
        fail("unknown wide battle check %d", test);
    if (g_wideChecks || marginPixels(-150, -4, 150, 630) || marginPixels(800, -4, 150, 630))
        fail("a battle bar stayed visible outside its battle");
    if (!test) {
        checkMapDrag();
        checkWideGuild();
        checkCombatSpeeds();
        record("wide\tclosed");
        return;
    }
    hero* caster = gpGame->GetCurrHero();
    if (!caster)
        fail("wide battle needs a hero");
    if (test == WideNoBook) {
        if (gConfig.QuickCombat || !gConfig.AutoSpells)
            fail("Q altered the preferences for the next fight");
        caster->remove_artifact(eArtifactSlotSpellbook);
    } else if (!caster->IsWieldingArtifact(eArtifactSpellbook) &&
               !caster->equip_artifact(eArtifactSpellbook, eArtifactSlotSpellbook))
        fail("the hero could not take a spellbook");
    caster->SetSpellAccess(eSpellQuicksand, true, true);
    caster->mana = 100;
    caster->heroArmy.Initialize();
    caster->heroArmy.armies[0] = eCreatureArchangel;
    caster->heroArmy.numTroops[0] = 15;
    if (test == WideTactics) {
        caster->SetSS(eSecSkillBattleTactics, eMasteryExpert);
        caster->formation |= hero::PlacementFormation;
    }
    gConfig.AutoSpells = test == WideQueueOff;
    Era::settings().battleQueue = test != WideQueueOff;
    Era::settings().quickCombatType = Era::ManualCombat;
    g_wideChecks = test;
}

static void wideMouse(unsigned button, int x, int y, int modifiers = 0)
{
    movePointer(x + Era::fieldLeft(), y + Era::fieldTop());
    gpInputManager->Flush();
    hold(modifiers);
    SendMessageA(hwndApp, button, 0, MAKELPARAM(x + Era::fieldLeft(), y + Era::fieldTop()));
    message msg = gpInputManager->GetEvent();
    if (msg.id == MESSAGE_NONE || msg.mouseX != x || msg.mouseY != y)
        fail("the wide display did not translate mouse coordinates at %d,%d", x, y);
    // The executive skips the window manager only for pointer motion.
    if (msg.id != MESSAGE_MOUSE_MOVE && gpWindowManager->Main(msg) == MESSAGE_DISPATCH_CONSUME)
        fail("the battle window swallowed a bar click at %d,%d", x, y);
    gpCombatManager->Main(msg);
    hold(0);
}

static Click wideClick(int x, int y, int keys = 0)
{
    return Click(MAKELPARAM(x, y), POSITION | keys);
}

// A targeted spell from the bar runs the game's ordinary mouse dialog on
// the battlefield. Hover over the enemy and cancel once, then hit that hex.
static void checkAimedSpell(combatManager& battle, int player, hero& caster)
{
    caster.SetSpellAccess(eSpellMagicBolt, true, true);
    SpellID spells[kNumCombatSpells];
    int count = Era::spellChoices(caster, spells);
    int at = 0;
    while (at < count && spells[at] != eSpellMagicBolt)
        ++at;
    if (at == count)
        fail("Magic Arrow missing from the spell picker");
    g_windowClicks.push_back(std::vector<Click>(1, wideClick(-10 + 50 * (at % 8), 83 + 38 * (at / 8))));
    wideMouse(WM_LBUTTONDOWN, -54, 45);
    wideMouse(WM_LBUTTONUP, -54, 45);
    if (Era::markedSpell(player, 0) != eSpellMagicBolt)
        fail("the first key did not select Magic Arrow");

    army& enemy = battle.Armies[1][0];
    if (!combatManager::ValidHex(enemy.gridIndex))
        fail("the defending stack has no target hex");
    const hexcell& cell = battle.cell[enemy.gridIndex];
    const int x = cell.refX, y = cell.hexULY + 22;
    const int mana = caster.mana;
    const int life = enemy.numTroops * enemy.sMonInfo.hitPoints - enemy.residualDamage;
    std::vector<Click> aim;
    aim.push_back(wideClick(x, y, HOVER));
    aim.push_back(Click(KEYCODE_ESCAPE, KEYBOARD));
    g_windowClicks.push_back(aim);
    pressKey(Click(KEYCODE_1, KEYBOARD), &battle);
    if (g_nextWindow != g_windowClicks.size() || caster.mana != mana || battle.bSpellsCast[battle.currControl])
        fail("Escape should cancel a marked spell before spending mana");
    if (*Era::battleDisplay()->GetMap(Era::fieldLeft() + 809, Era::fieldTop() + 52) != RGBto16(0, 255, 255))
        fail("aiming at the defending stack did not highlight its next turn");
    aim[1] = wideClick(x, y);
    g_windowClicks.push_back(aim);
    pressKey(Click(KEYCODE_1, KEYBOARD), &battle);
    if (g_nextWindow != g_windowClicks.size() || caster.mana >= mana ||
        enemy.numTroops * enemy.sMonInfo.hitPoints - enemy.residualDamage >= life)
        fail("the aimed spell did not reach the defending stack");
}

static void checkCombatOptions(combatManager& battle)
{
    // The Combat page opens at (159, 56). Its queue switch is locked while
    // the battle is open. The health switch and tenth speed are usable.
    const int health = Era::settings().healthBar;
    gConfig.iCombatSpeed = COMBAT_SPEED_FAST;
    std::vector<Click> page;
    page.push_back(wideClick(596, 250));
    page.push_back(wideClick(596, 280));
    page.push_back(wideClick(371, 493));
    page.push_back(Click(KEYCODE_ESCAPE, KEYBOARD));
    g_windowClicks.push_back(page);
    battle.CombatSystemOptions();
    if (!Era::settings().battleQueue || Era::settings().healthBar == health ||
        gConfig.iCombatSpeed != COMBAT_SPEED_ERA_FASTEST)
        fail("the combat options should change health and speed but leave the battle queue alone");
}

static void checkWideBattle()
{
    const WideFight test = WideFight(g_wideChecks);
    g_wideChecks = WideClosed;
    combatManager& battle = *gpCombatManager;
    if (battle.IsQuickCombat() || (battle.InPlacementPhase != 0) != (test == WideTactics) ||
        battle.is_computer_action())
        fail("the player should have the first turn of a manual battle");
    int left = marginPixels(-63, -4, 60, 630);
    int right = marginPixels(803, -4, 54, 630);
    if (test == WideNoBook) {
        if (left || right < 1000)
            fail("a hero without a spellbook should see only the queue");
        wideMouse(WM_MOUSEMOVE, 18, 65);
        if (marginPixels(-84, 135, 78, 202) < 1000)
            fail("without the spell strip the hero pane belongs beside the field");
        wideMouse(WM_MOUSEMOVE, -24, 45);
        record("wide\tno spellbook");
        return;
    }
    if (left < 1000)
        fail("no spell panel beside the battlefield");
    if (test == WideQueueOff) {
        if (right)
            fail("the disabled queue was drawn");
        checkHealthBar(battle);
        g_answers.push_back(DIALOG_RETURN_CANCEL);
        pressKey(Click(KEYCODE_Q, KEYBOARD), &battle);
        if (battle.IsQuickCombat() || !gConfig.AutoSpells || marginPixels(-63, -4, 60, 630) != left)
            fail("cancelling Q should leave the player in control");
        g_answers.push_back(DIALOG_RETURN_ACCEPT);
        pressKey(Click(KEYCODE_Q, KEYBOARD), &battle);
        if (!battle.IsQuickCombat() || gConfig.AutoSpells || marginPixels(-63, -4, 60, 630))
            fail("accepting Q should finish without the spell panel or automatic casts");
        record("wide\tqueue off");
        return;
    }
    if (right < 1000)
        fail("no queue beside the battlefield");

    int player = battle.iPlayer[battle.currControl];
    hero* caster = battle.Heroes[battle.currControl];
    if (test == WideTactics) {
        // The only friendly stack takes every place in the preview until
        // the end of tactics. The second place then belongs to the enemy.
        if (Era::markedSpell(player, 9) != eSpellQuicksand)
            fail("the player lost a marked spell between battles");
        pressKey(Click(KEYCODE_1 + 9, KEYBOARD), &battle);
        if (!battle.InPlacementPhase || caster->mana != 100 || battle.bSpellsCast[battle.currControl])
            fail("0 cast a spell during tactics");
        wideMouse(WM_MOUSEMOVE, 827, 71);
        if (battle.Armies[1][0].is_in_area_highlight())
            fail("the queue showed a turn for the other side during placement");
        combatMain(MESSAGE_WIDGET, 493, 578, TCombatWindow::COMBAT_END_PLACEMENT_ID, 0,
                   widget::WIDGET_DESELECT);
        if (battle.InPlacementPhase)
            fail("the End Tactics button left the player in placement");
        wideMouse(WM_MOUSEMOVE, 823, 18);
        wideMouse(WM_MOUSEMOVE, 827, 71);
        if (!battle.Armies[1][0].is_in_area_highlight())
            fail("the queue did not include the enemy after placement");
        wideMouse(WM_MOUSEMOVE, -24, 45);
        if (Era::spellOnKey(battle, battle.currControl, KEYCODE_1 + 9) != eSpellQuicksand)
            fail("the marked spell stayed locked after tactics");
        checkAimedSpell(battle, player, *caster);
        record("wide\ttactics");
        return;
    }
    if (test == WideRetry || test == WideEscape) {
        if (!Era::rematchRuns() || caster->mana != 100 || battle.bSpellsCast[battle.currControl] ||
            battle.Armies[1][0].numTroops != 10)
            fail("the rematch did not restore the hero and the opposing army");
        if (Era::markedSpell(player, 0) != eSpellNone || Era::markedSpell(player, 9) != eSpellQuicksand)
            fail("the rematch lost the player's changes to the first and last slots");
        pressKey(Click(KEYCODE_1 + 9, KEYBOARD), &battle); // 0
        if (caster->mana >= 100)
            fail("0 did not cast the spell kept across the rematch");
        // Try the same battle once more by keyboard. Both buttons bind
        // Escape, but the replay button receives it first. Enter still ends it.
        if (test == WideRetry) {
            g_windowClicks.push_back(std::vector<Click>(1, Click(KEYCODE_ESCAPE, KEYBOARD)));
            g_wideChecks = WideEscape;
        } else {
            g_windowClicks.push_back(std::vector<Click>(1, Click(KEYCODE_ENTER, KEYBOARD)));
            record("wide\trematch");
        }
        return;
    }

    wideMouse(WM_MOUSEMOVE, 823, 18);
    if (*Era::battleDisplay()->GetMap(Era::fieldLeft() + 809, Era::fieldTop()) != RGBto16(255, 255, 0))
        fail("the first cell was not marked in yellow");
    Era::BattleTurn turns[Era::QueueSize];
    if (Era::upcomingTurns(battle, battle.is_in_second_phase(), turns) < 2)
        fail("the queue had no opponent");
    wideMouse(WM_MOUSEMOVE, 827, 71);
    if (*Era::battleDisplay()->GetMap(Era::fieldLeft() + 809, Era::fieldTop() + 52) != RGBto16(0, 255, 255) ||
        !turns[1].stack->is_in_area_highlight())
        fail("the next cell or its stack was not marked");
    int pictures = g_pictureCount;
    wideMouse(WM_RBUTTONDOWN, 827, 71);
    wideMouse(WM_RBUTTONUP, 827, 71);
    if (g_pictureCount == pictures)
        fail("right-clicking a queue cell did not show the creature");
    wideMouse(WM_MOUSEMOVE, -24, 45);
    if (turns[1].stack->is_in_area_highlight())
        fail("the outline was not cleared when leaving the queue");
    if (!combatManager::ValidHex(turns[1].stack->gridIndex))
        fail("the second turn needs a stack on the battlefield");
    const hexcell& position = battle.cell[turns[1].stack->gridIndex];
    wideMouse(WM_MOUSEMOVE, position.refX, position.hexULY + 22);
    if (*Era::battleDisplay()->GetMap(Era::fieldLeft() + 809, Era::fieldTop() + 52) != RGBto16(0, 255, 255))
        fail("pointing at a stack did not mark its first queued turn");
    if (marginPixels(858, 429, 78, 126) < 1000)
        fail("the defender's compact information did not open beyond the queue");
    wideMouse(WM_MOUSEMOVE, 18, 65);
    if (marginPixels(858, 429, 78, 126) || marginPixels(-143, 135, 78, 202) < 1000)
        fail("the attacking hero's information did not replace the defender's pane");
    // F4 replaces the DirectDraw surfaces. The pointer has not moved so the
    // already-open information window will not receive another Show().
    const int mode = gConfig.wc.bFullScreen;
    for (int change = 0; change < 2; ++change) {
        const int to = change ? mode : !mode;
        if (!SetFullScreenStatus(to) || gConfig.wc.bFullScreen != to)
            fail("could not change the wide display to full screen = %d", to);
        checkWideDisplay();
        if (marginPixels(-143, 135, 78, 202) < 1000 || marginPixels(-63, -4, 60, 630) < 1000 ||
            marginPixels(803, -4, 54, 630) < 1000)
            fail("changing the display lost the hero pane or a battle bar");
    }
    wideMouse(WM_MOUSEMOVE, -24, 45);
    if (marginPixels(-143, 135, 78, 202))
        fail("the attacking hero's pane stayed open over the spell picker");

    if (Era::markedSpell(player, 0) != eSpellNone)
        fail("a spell was marked without the player's choice");
    // The first icon is centred at (44,38) in a picker at (-54,45). Test
    // the mouse path even when that icon is outside the central field.
    std::vector<Click> choose;
    choose.push_back(wideClick(-10, 83, HOVER));
    choose.push_back(wideClick(-10, 83, MESSAGE_MODIFIER_RIGHT));
    choose.push_back(wideClick(-10, 83));
    g_windowClicks.push_back(choose);
    pictures = g_pictureCount;
    wideMouse(WM_LBUTTONDOWN, -54, 45);
    wideMouse(WM_LBUTTONUP, -54, 45);
    if (Era::markedSpell(player, 0) != eSpellQuicksand || g_pictureCount < pictures + 3)
        fail("a spell picker in the left margin should show the description and accept the choice");
    g_windowClicks.push_back(std::vector<Click>(1, Click(KEYCODE_ESCAPE, KEYBOARD)));
    wideMouse(WM_LBUTTONDOWN, -24, 45);
    wideMouse(WM_LBUTTONUP, -24, 45);
    if (Era::markedSpell(player, 0) != eSpellQuicksand)
        fail("Escape replaced an existing spell in the picker");
    // A recent combat message normally prevents a hint for three seconds.
    // The spell panel passes priority at BattleSpellsPanel 0x10001F8D.
    const int recent = battle.mainWindow->m_recentMessageLines;
    const unsigned long recentTime = battle.mainWindow->m_combatMessageTime;
    battle.mainWindow->set_rollover("");
    battle.mainWindow->m_recentMessageLines = 1;
    battle.mainWindow->m_combatMessageTime = GameTime::Get();
    wideMouse(WM_MOUSEMOVE, -24, 45);
    textWidget* rollover = static_cast<textWidget*>(battle.mainWindow->GetWidget(TCombatWindow::COMBAT_ROLLOVER_ID));
    if (!rollover || rollover->Text.find("{1:} ") != 0 || rollover->Text.size() <= 5)
        fail("a recent combat message hid the marked spell's key and name");
    battle.mainWindow->m_recentMessageLines = recent;
    battle.mainWindow->m_combatMessageTime = recentTime;
    pictures = g_pictureCount;
    wideMouse(WM_RBUTTONDOWN, -24, 45);
    wideMouse(WM_RBUTTONUP, -24, 45);
    if (g_pictureCount == pictures)
        fail("right-clicking a marked spell did not show its description");

    Bitmap16Bit* display = Era::battleDisplay();
    FILE* out = fopen(HERE "wide.raw", "wb");
    if (!out)
        fail("cannot save the wide battle picture");
    for (int row = 0; row < display->GetHeight(); ++row)
        fwrite(display->GetMap(0, row), 2, display->GetWidth(), out);
    fclose(out);

    int mana = caster->mana;
    caster->SetSpellAccess(eSpellQuicksand, false, false);
    pictures = g_pictureCount;
    pressKey(Click(KEYCODE_1, KEYBOARD), &battle);
    if (g_pictureCount == pictures || caster->mana != mana || battle.bSpellsCast[battle.currControl])
        fail("a marked spell no longer known to the hero needs a warning instead of a cast");
    caster->SetSpellAccess(eSpellQuicksand, true, true);
    caster->mana = 0;
    pictures = g_pictureCount;
    pressKey(Click(KEYCODE_1, KEYBOARD), &battle);
    if (g_pictureCount == pictures || caster->mana || battle.bSpellsCast[battle.currControl])
        fail("insufficient mana should show the cost and leave the hero's turn available");
    // At 0x1000214C the panel checks the caster's army for a Pegasus.
    // The ordinary spell then charges the price against the opponent.
    const int side = battle.currControl;
    armyGroup* original = battle.ArmyGroups[side];
    armyGroup withPegasus = *original;
    withPegasus.Add(eCreaturePegasus, 1);
    const int cost = caster->GetManaCost(eSpellQuicksand, battle.ArmyGroups[1 - side], battle.m_magicTerrain);
    if (caster->GetManaCost(eSpellQuicksand, &withPegasus, battle.m_magicTerrain) != cost + 2)
        fail("the Pegasus needs to make the two mana costs distinct");
    battle.ArmyGroups[side] = &withPegasus;
    caster->mana = cost;
    pictures = g_pictureCount;
    pressKey(Click(KEYCODE_1, KEYBOARD), &battle);
    if (g_pictureCount == pictures || caster->mana != cost || battle.bSpellsCast[side])
        fail("an allied Pegasus should increase the panel's preview price");
    caster->mana = mana;
    pressKey(Click(KEYCODE_1, KEYBOARD), &battle);
    battle.ArmyGroups[side] = original;
    if (caster->mana != mana - cost)
        fail("the marked spell should charge only the opposing army's price");
    mana = caster->mana;
    pressKey(Click(KEYCODE_1, KEYBOARD), &battle);
    if (caster->mana != mana)
        fail("the number key cast twice in one turn");
    wideMouse(WM_LBUTTONDOWN, -24, 45, MESSAGE_MODIFIER_CONTROL);
    wideMouse(WM_LBUTTONUP, -24, 45, MESSAGE_MODIFIER_CONTROL);
    if (Era::markedSpell(player, 0) != eSpellNone)
        fail("Ctrl-click did not clear the marked spell");
    // The tenth slot opens the picker so near the bottom that its top has
    // to move up to y=548. This choice should survive the retry.
    g_windowClicks.push_back(std::vector<Click>(1, wideClick(-10, 586)));
    wideMouse(WM_LBUTTONDOWN, -54, 581);
    wideMouse(WM_LBUTTONUP, -54, 581);
    if (Era::markedSpell(player, 9) != eSpellQuicksand)
        fail("the last slot's picker did not move above the edge of the display");
    checkCombatOptions(battle);
    // Click the left button in TCombatResultsWindow, centred at (218,541).
    g_windowClicks.push_back(std::vector<Click>(1, wideClick(218, 541)));
    g_wideChecks = WideRetry;
    record("wide\tqueue and spells");
}
