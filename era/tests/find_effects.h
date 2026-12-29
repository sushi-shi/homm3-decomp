// Observe requests at the sound, clock and drawing boundaries.
#include "border.h"
#include "button.h"
#include "combatwindow.h"
#include "era_picker.h"
#include "era_window.h"
#include "struct.h"

namespace EffectChecks {

static std::string cue, sequence;
static int channel, timeout, sounds, pauses, elapsed, pictures;

static void play(const char* name, int maximum, int where)
{
    ++sounds;
    cue = name;
    channel = where;
    timeout = maximum;
    sequence += 's';
}

static void delay(int interval)
{
    ++pauses;
    elapsed += interval;
}

static widget* picture(int, int, int, int, int, const char*)
{
    ++pictures;
    return NULL;
}

struct BattleBar : heroWindow {
    int draws;
    BattleBar() : heroWindow(0, 0, 800, 600, BACKDROP), draws(0) {}
    virtual void DrawWindow(bool, int, int)
    {
        ++draws;
    }
};

static void shot(combatManager& battle, army& archers)
{
    BattleBar window;
    TCombatWindow* prior = battle.mainWindow;
    battle.mainWindow = reinterpret_cast<TCombatWindow*>(&window);
    // A mod may use the id of GEM's unregistered picture.
    border other(30, 40, 50, 60, 20202, widget::BORDER);
    window.AddWidget(&other, APPEND_PRIORITY);
    // Seed 10 rolls zero in four, then picks the second defending stack.
    int hex = 97;
    SRand(10);
    Era::festivalAction(battle, &archers, true, false, hex);
    Era::endFestivalAction();
    check(hex == 114 && sounds == 0 && window.draws == 0,
          "a quick battle redirects the shot silently");

    gConfig.QuickCombat = 0;
    army& cavalry = battle.Armies[1][1];
    const int rear = cavalry.get_second_grid_index();
    check(rear != cavalry.gridIndex && battle.cell[rear].get_army() == &cavalry,
          "the Cavalier occupies both target hexes");
    hex = rear;
    SRand(10);
    Era::festivalAction(battle, &archers, true, false, hex);
    Era::endFestivalAction();
    check(hex == rear && sounds == 0 && !window.draws && !pictures && other.width == 50,
          "drawing the same Cavalier keeps a rear-hex shot in place without the April cue");

    hex = 97;
    SRand(10);
    Era::festivalAction(battle, &archers, true, false, hex);
    Era::endFestivalAction();
    check(hex == 114 && sounds == 1 && cue == "gemToast.wav" && channel == 3 && timeout == -1 && pauses == 0,
          "the visible April shot launches gemToast on effects channel 3 without a pause");
    Era::RandomStream expected(10);
    expected.between(0,3);
    expected.between(0,1);
    expected.between(0,14);
    check(!pictures && !window.draws && window.GetWidget(20202) == &other && other.x == 30 && other.width == 50 &&
          Random(0, 10000) == expected.between(0, 10000),
          "the April sound consumes no extra draw and leaves other widgets untouched");
    window.RemoveWidget(&other);
    battle.mainWindow = prior;
}

static void spell(combatManager& battle, const army& stack)
{
    int hex = stack.gridIndex;
    int health = stack.get_total_hit_points(false);
    // The first draw with seed 18 is zero in fifteen.
    SRand(18);
    Era::festivalAction(battle, NULL, false, true, hex);
    Era::festivalSpell(stack, health - 1);
    check(sounds == 1 && pauses == 0, "a surviving stack does not trigger the April spell sound");
    Era::festivalSpell(stack, health);
    check(sounds == 2 && cue == "gemNani.wav" && channel == 2 && timeout == -1 && pauses == 1 && elapsed == 3000,
          "a lethal April spell plays gemNani on channel 2 and pauses once for 3000 ms");
    Era::endFestivalAction();
    Era::festivalSpell(stack, health);
    check(sounds == 2 && pauses == 1, "the next action does not inherit the April spell cue");
}

static std::string logLine;
static army* target;
static int effect;

struct BattleView {
    void message(const char* line, bool keep, bool)
    {
        if (keep) {
            logLine = line;
            sequence += 'm';
        }
    }

    void animate(int animation, army* stack, int time, bool)
    {
        target = stack;
        effect = animation;
        if (time == combatManager::DEFAULT_FRAME_DELAY)
            sequence += 'v';
    }
};

static bool presented(const char* words, const char* sound, int animation, army& stack)
{
    return sequence == "msv" && logLine.find(words) != std::string::npos && cue == sound &&
        channel == 3 && timeout == -1 && effect == animation && target == &stack;
}

static void battleEffects()
{
    TestBattle context;
    combatManager& battle = *context.battle;
    battle.Heroes[0] = gpGame->GetHero(eHeroGem);
    battle.Heroes[1] = gpGame->GetHero(eHeroSolmyr);
    battle.Heroes[0]->playerOwner = 0;
    battle.Heroes[1]->playerOwner = battle.iPlayer[1] = 1;
    battle.IsLocalHuman[0] = true;
    battle.currArmyGroup = battle.currControl = COMBAT_ATTACKER;
    battle.currArmyIndex = 0;
    battle.bBattleOver = 0;
    army& boars = battle.Armies[0][0];
    army& pikes = battle.Armies[1][0];
    boars.Init(eCreatureBoar, 20, battle.Heroes[0], COMBAT_ATTACKER, 0, 87, 0);
    pikes.Init(eCreaturePikeman, 2, battle.Heroes[1], COMBAT_DEFENDER, 0, 88, 0);

    BattleView view;
    void (combatManager::*spell)(int, army*, int, bool) = &combatManager::SpellEffect;
    replaceMember(&TCombatWindow::combat_message, &BattleView::message);
    replaceMember(spell, &BattleView::animate);
    battle.mainWindow = reinterpret_cast<TCombatWindow*>(&view);
    gConfig.QuickCombat = 0;
    sequence = "";
    pikes.numTroops = 1;
    Era::afterHit(&boars, &pikes, false);
    check(pikes.Is(creatureDone) && presented("stunned the enemy", "Disruptr.wav", 49, pikes) &&
          logLine.find(std::string(boars.GetName()) + " stunned") != std::string::npos,
          "many Boars stun one Pikeman and the flash belongs to the victim");
    pikes.sMonInfo.attributes &= ~creatureDone;
    pikes.numTroops = 2;
    boars.numTroops = 1;
    const int hp = boars.sMonInfo.hitPoints;
    boars.sMonInfo.hitPoints = 2 * pikes.sMonInfo.hitPoints;
    sequence = "";
    Era::afterHit(&boars, &pikes, false);
    check(pikes.Is(creatureDone) && presented("stunned the enemy", "Disruptr.wav", 49, pikes) &&
          logLine.find(std::string(boars.GetName()) + " stunned") != std::string::npos,
          "one Boar uses its own singular name even against several Pikemen");
    boars.numTroops = 20;
    boars.sMonInfo.hitPoints = hp;

    // ES 760 rolls 0..99 for each attack. Seed 14 yields zero, enough
    // even for the first rank of Slayer (1%) or Defender (5%).
    Era::store(Era::Achievements, eHeroSolmyr * 16 + Era::Slayer, 2);
    for (int quick = 1; quick >= 0; --quick) {
        sequence = "";
        gConfig.QuickCombat = quick;
        boars.sMonInfo.attributes &= ~creatureDone;
        battle.giNextAction = COMBAT_ACTION_ARMY_MELEE_ATTACK;
        battle.giNextActionGridIndex = pikes.gridIndex;
        SRand(14);
        Era::actionScripts(battle);
        check(boars.Is(creatureDone) && battle.giNextActionGridIndex == combatManager::INVALID_HEX_INDEX &&
              (quick ? sequence.empty() : presented("in fear of the enemy hero", "FEAR.wav", 15, boars)),
              quick ? "Slayer cancels the blow silently in quick combat" :
                      "Slayer cancels the blow and shows Fear on the acting stack in a visible battle");
        Era::clearRounds();
    }
    sequence = "";
    Era::store(Era::Achievements, eHeroSolmyr * 16 + Era::Defender, 1);
    SRand(14);
    Era::towerHit(&boars);
    check(boars.get_spell_time(eSpellPoison) == 1 && presented("poison the troops", "POISON.wav", 67, boars),
          "Defender poisons the stack struck by the tower and shows the matching sound and animation");
    battle.mainWindow = NULL;
}

static void april()
{
    TestBattle context;
    combatManager& battle = *context.battle;
    battle.IsLocalHuman[0] = true;
    battle.currControl = COMBAT_ATTACKER;
    battle.numArmies[1] = 2;
    battle.Armies[0][0].Init(eCreatureLightCrossbowman, 12, NULL, COMBAT_ATTACKER, 0, 88, 0);
    battle.Armies[1][0].Init(eCreaturePikeman, 20, NULL, COMBAT_DEFENDER, 0, 97, 0);
    battle.Armies[1][1].Init(eCreatureCavalier, 5, NULL, COMBAT_DEFENDER, 1, 114, 1);
    Era::store(Era::FestivalSeed, 2, 0);
    check(Era::mixFestival(false), "start GEM's April combat rules");
    shot(battle, battle.Armies[0][0]);
    spell(battle, battle.Armies[1][0]);
    Era::endFestival();
    int hex = 97;
    SRand(10);
    Era::festivalAction(battle, &battle.Armies[0][0], true, false, hex);
    Era::endFestivalAction();
    check(hex == 97 && sounds == 2 && !pictures && Random(0, 3) == 0,
          "ordinary battles consume no prank roll and show no April effects");
}

// Both native plugins ask for the configured click, even when the automatic
// button sound is temporarily off. Leave the host silent and supply only
// the sample header. MemorySample returns immediately with sound disabled.
static void buttons()
{
    soundManager silent;
    soundManager* previous = gpSoundManager;
    gpSoundManager = &silent;
    sample* saved = button::click_sample;
    char empty[] = "";
    sample selected("BUTTON0.wav", empty, 0, 0, 0, 0);
    button::click_sample = &selected;
    heroWindow window(0, 0, 800, 600, heroWindow::BACKDROP);
    hero* who = gpGame->GetHero(eHeroGem);
    int owner = who->playerOwner;
    who->playerOwner = gpGame->GetLocalPlayerGamePos();
    sequence = "";
    check(Era::pickArtifact(window, 0, who, eArtifactSlotHead) == Era::PickerSame &&
          selected.memSample.memCindex == 3 && selected.memSample.memVolume == 64 &&
          selected.memSample.memLooping == MILES_PLAY_ONCE && !silent.m_playSounds && sequence.empty(),
          "the artifact picker uses the selected button sound even when the backpack is empty");
    who->playerOwner = owner;

    heroWindowManager windows;
    heroWindowManager* previousWindows = gpWindowManager;
    u32 previousTimeout = giDialogTimeout;
    gpWindowManager = &windows;
    selected.memSample.memVolume = 0;
    int chosen = DIALOG_RETURN_CHOICE_1;
    Era::PictureBox box = {2, NULL, GameTime::Get() - 300};
    Era::PictureBox* old = Era::enterPictures(box, NORMAL_DIALOG_CHOOSE, chosen);
    message click;
    click.id = MESSAGE_WIDGET;
    click.codeX = widget::WIDGET_SELECT;
    click.codeY = chosen;
    check(Era::pictureInput(click, chosen) == MESSAGE_DISPATCH_CONSUME && !selected.memSample.memVolume,
          "a single click on a dialog picture makes no confirmation sound");
    check(Era::pictureInput(click, chosen) == MESSAGE_DISPATCH_FORWARD && windows.dialogReturn == chosen &&
          selected.memSample.memVolume == 64 && !silent.m_playSounds && sequence.empty(),
          "a double click confirms the picture with the selected button sound");
    Era::leavePictures(old);
    giDialogTimeout = previousTimeout;
    gpWindowManager = previousWindows;
    button::click_sample = saved;
    gpSoundManager = previous;
}
} // namespace EffectChecks

static void checkFindEffects()
{
    Headless::replace(launch_sample, EffectChecks::play);
    Headless::replace(GameTime::Delay, EffectChecks::delay);
    Headless::replace(Era::newPicture, EffectChecks::picture);
    EffectChecks::april();
    EffectChecks::battleEffects();
    EffectChecks::buttons();
}
