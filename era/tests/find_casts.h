// Observe the combat window, sample and animation requests while the original
// battle entry points apply each change to the affected stacks.
#include "combatwindow.h"
#include "csprite.h"
#include "spelleffect_flags.h"

namespace FindCasts {

struct Flash {
    int effect, hex, attack, defense, speed;
};
static Flash flashes[4];
static int count;
static std::string sequence;

struct BattleView {
    int grid(int clean, int setup)
    {
        const int speed = gpCombatManager->Armies[0][0].sMonInfo.speed;
        check(!clean && setup && (speed == 5 || speed == 7),
              "Aura of Command recomputes reach at the ally's current speed");
        sequence += speed == 5 ? '5' : '7';
        return 1;
    }

    void message(const char* line, bool keep, bool)
    {
        check(keep && strstr(line, count ? "4/4/1!" : "2/2/1!"),
              "Each Crushing Blow reports only its own changes");
        sequence += 'M';
    }

    void animation(int effect, army* stack, int delay, bool wince)
    {
        check(delay == 100 && !wince && count < 4, "BM:V uses delay 100 and no wince");
        if (count < 4) {
            Flash& f = flashes[count++];
            f.effect = effect;
            f.hex = stack->gridIndex;
            f.attack = stack->sMonInfo.attackSkill;
            f.defense = stack->sMonInfo.defenseSkill;
            f.speed = stack->sMonInfo.speed;
        }
        sequence += 'V';
    }
};

static void play(const char* name, int timeout, int channel)
{
    if (!strcmp(name, "SUMNELM.wav")) {
        const army& called = gpCombatManager->Armies[0][2];
        check(timeout == -1 && channel == 3 && called.Is(creatureSummoned) &&
              called.spellInfluence[eSpellFireShield] == 99,
              "The summon cue follows the new elemental's flag and Fire Shield");
        sequence += 'P';
        return;
    }
    check(!strcmp(name, "DWRFDFND.wav") && timeout == -1 && channel == 3,
          "The crushing sound starts on the effects channel without a timeout");
    sequence += 'P';
}

// 11035, 17306. Give the Shaman a roll that weakens all three stats,
// followed by a successful roll for the Axe of Smashing.
static void blows()
{
    TestBattle context;
    combatManager& b = *context.battle;
    hero h;
    h.initialize(eHeroHalon);
    h.playerOwner = 0;
    b.Heroes[0] = &h;
    b.currControl = b.currArmyGroup = COMBAT_ATTACKER;
    b.currArmyIndex = 0;
    Era::resetCareer(h.id);
    Era::beginOfficers();
    Era::beginHits();
    Era::setCareerValue(h.id, Era::CommanderPath, 1);
    Era::Commander npc = {0};
    npc.status = 1;
    npc.faction = 7;
    npc.level = 7;
    Era::CommanderStatsResult stats = {0};
    Era::Officer officer = {0};
    check(Era::commanderNumbers(&h, npc, false, stats, Era::commanderBattle, &officer),
          "Prepare the Commander for the animation test");
    army& shaman = b.Armies[0][0];
    shaman.Init(TCreatureType(eCreatureCommanderAttacker + 7), 1, &h, COMBAT_ATTACKER, 0, 87, -1);
    Era::joinOfficer(&shaman, &h, officer, stats);
    army& foe = b.Armies[1][0];
    foe.Init(eCreaturePikeman, 10, NULL, COMBAT_DEFENDER, 0, 88, 0);
    int seed;
    for (seed = 0; seed < 10000; ++seed) {
        SRand(seed);
        if (Random(0, 99) < 20 && Random(0, 6) == 6 && Random(0, 99) < 10)
            break;
    }
    check(seed < 10000, "Both weakening rolls can succeed for one hit");
    BattleView view;
    for (int pass = 0; pass < 3; ++pass) {
        if (pass == 1)
            check(h.equip_artifact(eArtifactAxeOfSmashing, eArtifactSlotRightHand),
                  "The Shaman's hero equips the Axe of Smashing");
        foe.sMonInfo.attackSkill = 12;
        foe.sMonInfo.defenseSkill = 13;
        foe.sMonInfo.speed = 9;
        count = 0;
        sequence = "";
        b.mainWindow = reinterpret_cast<TCombatWindow*>(&view);
        gConfig.QuickCombat = pass == 2;
        SRand(seed);
        Era::afterHit(&shaman, &foe, false);
        b.mainWindow = NULL;
        check(foe.sMonInfo.attackSkill == (pass ? 6 : 10) && foe.sMonInfo.defenseSkill == (pass ? 7 : 11) &&
              foe.sMonInfo.speed == (pass ? 7 : 8), "Both effects also apply in quick combat");
        if (pass == 2) {
            check(sequence.empty(), "Quick combat skips the whole display sequence");
            continue;
        }
        const Flash& first = flashes[0];
        check(count == pass + 1 && sequence == (pass ? "MPVMPV" : "MPV") &&
              first.effect == 14 && first.hex == 88 && first.attack == 10 && first.defense == 11 && first.speed == 8,
              "The Shaman's message, sound and flash finish before the weapon changes any stats");
        if (pass)
            check(flashes[1].effect == 14 && flashes[1].hex == 88 && flashes[1].attack == 6 &&
                  flashes[1].defense == 7 && flashes[1].speed == 7, "The axe flashes again on the same victim");
    }
    Era::beginOfficers();
    Era::resetCareer(h.id);
}

// 32489, 32529. The cart at 18 and Ballista at 51 (aura centered
// on 52) both reach hex 35. Slot one at 19 receives the first flash.
static void auras()
{
    TestBattle context;
    combatManager& b = *context.battle;
    hero h;
    h.initialize(eHeroHalon);
    h.playerOwner = 0;
    b.Heroes[0] = &h;
    b.currControl = b.currArmyGroup = COMBAT_ATTACKER;
    b.currArmyIndex = 0;
    b.turn_number = 1;
    Era::resetCareer(h.id);
    Era::setCareerValue(h.id, Era::MachineUpgrades + 23, 3);
    b.numArmies[0] = 4;
    b.Armies[0][0].Init(eCreaturePikeman, 5, &h, COMBAT_ATTACKER, 0, 35, 0);
    b.Armies[0][1].Init(eCreaturePikeman, 5, &h, COMBAT_ATTACKER, 1, 19, 1);
    b.Armies[0][2].Init(eCreatureAmmoCart, 1, &h, COMBAT_ATTACKER, 2, 18, -1);
    b.Armies[0][3].Init(eCreatureBallista, 1, &h, COMBAT_ATTACKER, 3, 51, -1);
    b.Armies[1][0].Init(eCreaturePikeman, 5, NULL, COMBAT_DEFENDER, 0, 97, 0);
    b.gAdjacentIndex[18][COMBAT_DIRECTION_EAST] = 19;
    b.gAdjacentIndex[18][COMBAT_DIRECTION_SOUTHEAST] = 35;
    b.gAdjacentIndex[52][COMBAT_DIRECTION_NORTHEAST] = 35;
    BattleView view;
    count = 0;
    sequence = "";
    gConfig.QuickCombat = 0;
    b.mainWindow = reinterpret_cast<TCombatWindow*>(&view);
    trainFirst(b);
    b.mainWindow = NULL;
    check(sequence == "VVV" && count == 3 && flashes[0].hex == 19 && flashes[1].hex == 35 && flashes[2].hex == 35 &&
          flashes[0].effect == 20 && flashes[1].effect == 20 && flashes[2].effect == 20,
          "The machine aura flashes in neighbouring hex order and repeats at the shared hex");
    check(flashes[1].attack == flashes[0].attack && flashes[1].defense == flashes[0].defense &&
          flashes[2].attack == flashes[1].attack + 4 && flashes[2].defense == flashes[1].defense + 4,
          "Each aura flash follows the attack and defense bonus from its own machine");
    Era::clearTraining();
    Era::resetCareer(h.id);
}

// 18031, 18056. An allied Pikeman stands next to a Leader.
static void commandGrid()
{
    TestBattle context;
    combatManager& b = *context.battle;
    hero h;
    h.initialize(eHeroHalon);
    h.playerOwner = 0;
    b.Heroes[0] = &h;
    b.currControl = b.currArmyGroup = COMBAT_ATTACKER;
    b.currArmyIndex = 0;
    b.numArmies[0] = 2;
    Era::resetCareer(h.id);
    Era::beginOfficers();
    Era::setCareerValue(h.id, Era::CommanderPath, 6);
    Era::Commander npc = {0};
    npc.status = 1;
    npc.level = 7;
    Era::CommanderStatsResult stats = {0};
    Era::Officer officer = {0};
    check(Era::commanderNumbers(&h, npc, false, stats, Era::commanderBattle, &officer),
          "Prepare the Commander for the animation test");
    army& ally = b.Armies[0][0];
    ally.Init(eCreaturePikeman, 5, &h, COMBAT_ATTACKER, 0, 87, 0);
    army& captain = b.Armies[0][1];
    captain.Init(eCreatureCommanderAttacker, 1, &h, COMBAT_ATTACKER, 1, 88, -1);
    Era::joinOfficer(&captain, &h, officer, stats);
    ally.sMonInfo.speed = 5;
    b.numArmies[0] = 3;
    army& rear = b.Armies[0][2];
    rear.Init(eCreaturePikeman, 5, &h, COMBAT_ATTACKER, 2, 89, 1);
    const int attack = rear.sMonInfo.attackSkill;
    const int speed = rear.sMonInfo.speed;

    replaceMember(&combatManager::UpdateGrid, &BattleView::grid);
    gConfig.QuickCombat = 0;
    sequence = "";
    count = 0;
    Era::officerAuras(b, true);
    check(sequence == "5VV7" && count == 2 && flashes[0].effect == 20 && flashes[0].hex == 87 &&
          flashes[0].speed == 7 && flashes[1].hex == 89 && rear.sMonInfo.speed == speed+2 &&
          rear.sMonInfo.attackSkill == attack+4, "The opening aura reaches stacks before and after the Leader");
    sequence = "";
    b.currControl = COMBAT_DEFENDER;
    Era::officerAuras(b, false);
    check(sequence == "57" && rear.sMonInfo.attackSkill == attack+4 && rear.sMonInfo.speed == speed+2,
          "Selecting the opponent neither stacks the bonus nor repeats the flash");
    rear.gridIndex = 95;
    Era::officerAuras(b, false);
    check(rear.sMonInfo.attackSkill == attack && rear.sMonInfo.speed == speed,
          "A stack outside command range loses the exact bonus before the opponent acts");
    rear.gridIndex = 89;
    Era::officerAuras(b, false);
    check(rear.sMonInfo.speed == speed+2, "Returning to the Leader grants one bonus");
    rear.Init(eCreaturePikeman, 2, &h, COMBAT_ATTACKER, 2, 89, -1);
    captain.numTroops = 0;
    sequence = "";
    Era::officerAuras(b, false);
    check(sequence == "5" && ally.sMonInfo.speed == 5 && rear.sMonInfo.speed == speed,
          "Losing the Leader removes the bonus once and leaves replacement troops alone");
    Era::beginOfficers();
    Era::resetCareer(h.id);
}

// 27411, 32265. Run AddArmy with a known sprite extent and observe the
// save, redraw and fade at the window boundary.
struct SummonView {
    void load() {}
    void extent() { gpCombatManager->Extent = SLimitData(20, 40, 69, 99); }

    void save(int x, int y, int w, int h)
    {
        check(x == 20 && y == 40 && w == 50 && h == 60, "Save the old pixels under the elemental");
        sequence += 'S';
    }

    void frame(bool update, bool, bool, int, bool, bool)
    {
        check(!update, "Draw the new pixels off screen before fading");
        sequence += 'D';
    }

    void fade(int x, int y, int w, int h, int delay)
    {
        const army& a = gpCombatManager->Armies[0][2];
        check(x == 20 && y == 40 && w == 50 && h == 60 && delay == 75 &&
              a.armyType == eCreatureFireElemental && !a.Is(creatureSummoned) && !a.spellInfluence[eSpellFireShield],
              "The elemental fades in before the commander marks and enchants it");
        sequence += 'F';
    }
};

static void summons()
{
    TestBattle context;
    combatManager& b = *context.battle;
    hero h;
    h.initialize(eHeroHalon);
    h.playerOwner = 0;
    b.Heroes[0] = &h;
    b.currControl = b.currArmyGroup = COMBAT_ATTACKER;
    b.currArmyIndex = 0;
    b.EventCell = NULL;
    b.IsSurrounded = false;
    b.IsHuman[0] = true;
    Era::beginHits();
    Era::resetCareer(h.id);
    Era::setCareerValue(h.id, Era::MachineUpgrades + 11, 1);
    check(h.equip_artifact(eArtifactAmmoCart, eArtifactSlotWarMachine2), "Equip a cart for Versatility");
    army& captain = b.Armies[0][0];
    captain.Init(eCreatureCommanderAttacker, 1, &h, COMBAT_ATTACKER, 0, 87, -1);
    b.Armies[1][0].Init(eCreaturePikeman, 5, NULL, COMBAT_DEFENDER, 0, 97, 0);

    void (heroWindowManager::*save)(int,int,int,int) = &heroWindowManager::SaveFizzleSourceX;
    void (heroWindowManager::*fade)(int,int,int,int,int) = &heroWindowManager::FizzleForwardX;
    replaceMember(&army::LoadResources, &SummonView::load);
    replaceMember(&combatManager::ComputeMaxExtent, &SummonView::extent);
    replaceMember(&combatManager::DrawFrame, &SummonView::frame);
    replaceMember(save, &SummonView::save);
    replaceMember(fade, &SummonView::fade);
    heroWindowManager windows;
    heroWindowManager* previous = gpWindowManager;
    gpWindowManager = &windows;
    BattleView view;
    b.mainWindow = reinterpret_cast<TCombatWindow*>(&view);
    const int speed = gConfig.iCombatSpeed;
    gConfig.iCombatSpeed = 0;
    gConfig.QuickCombat = 0;
    sequence = "";
    Era::fieldDeployment(b);
    check(b.Armies[0][1].armyType == eCreatureAmmoCart && b.Armies[0][1].gridIndex == 18 && sequence.empty(),
          "Versatility immediately places an Ammo Cart without a fade");
    check(Era::officerCall(captain, eSpellSummonFireElemental) && sequence == "SDFP",
          "A commander's elemental fades in before the sound");
    gConfig.QuickCombat = 1;
    sequence = "";
    check(Era::officerCall(captain, eSpellSummonFireElemental) && sequence.empty() &&
          b.Armies[0][3].Is(creatureSummoned) && b.Armies[0][3].spellInfluence[eSpellFireShield] == 99,
          "Quick combat still marks and enchants the elemental without a fade or sound");
    gConfig.iCombatSpeed = speed;
    b.mainWindow = NULL;
    gpWindowManager = previous;
    Era::resetCareer(h.id);
}

// 38169, 38195. Capture the frame calls without a display or sprite archive.
struct CloudView {
    void frame(bool update, bool, bool, int delay, bool, bool)
    {
        check(delay == 100, "The Lich cloud and Prayer use delay 100");
        sequence += update ? 'R' : 'D';
    }

    void update() { sequence += 'U'; }

    void draw(int, int frame, int, int, int width, int height, unsigned short*, int x, int y,
              int, int, int, bool flip, bool alpha) const
    {
        const bool prayer = gpCombatManager->gCurLoadedSpellEffect == eSpellEffectPrayer;
        check(frame == count++ && width == 64 && height == 50 && !flip && x == 269 &&
              (prayer ? alpha && y == 232 : !alpha && y == 177),
              "The commander centers the opaque cloud while Prayer stays bottom aligned and blended");
        sequence += 'C';
    }
};

static void cloud()
{
    TestBattle context;
    combatManager& b = *context.battle;
    void (combatManager::*update)() = &combatManager::UpdateCombatArea;
    void (CSprite::*draw)(int,int,int,int,int,int,unsigned short*,int,int,int,int,int,bool,bool) const =
        &CSprite::DrawSpellEffect;
    replaceMember(&combatManager::DrawFrame, &CloudView::frame);
    replaceMember(update, &CloudView::update);
    replaceMember(draw, &CloudView::draw);
    CSprite sprite(NULL, RType_sprite, 64, 50);
    sprite.AllocateSeq(0, 2);
    sprite.AddFrame(0, static_cast<CSpriteFrame*>(NULL));
    sprite.AddFrame(0, static_cast<CSpriteFrame*>(NULL));
    Bitmap16Bit screen(1, 1);
    heroWindowManager windows;
    heroWindowManager* previous = gpWindowManager;
    gpWindowManager = &windows;
    windows.screenBitmap = &screen;
    gConfig.QuickCombat = 0;
    b.cell[88].refX = 301;
    b.cell[88].refY = 239;
    b.cell[88].hexULY = 230;
    for (int pass = 0; pass < 2; ++pass) {
        count = 0;
        sequence = "";
        b.gCurLoadedSpellIcon = &sprite;
        b.gCurLoadedSpellEffect = pass ? eSpellEffectPrayer : eSpellEffectDeathCloud;
        if (!pass) {
            Era::showLichCloud(b, 88);
            check(!b.gCurLoadedSpellIcon && b.gCurLoadedSpellEffect == eSpellEffectNone &&
                  (akSpellEffectTraits[eSpellEffectDeathCloud].m_flags & SPELL_EFFECT_PLACEMENT_MASK) == SPELL_EFFECT_PLACE_MANUAL,
                  "The commander releases its sprite and leaves ordinary Death Cloud placement alone");
        } else {
            b.SpellEffect(eSpellEffectPrayer, 88, 100, false);
            b.LoadSpellEffect(eSpellEffectNone);
        }
        check(count == 2 && sequence == "DCUDCUR", "Every cloud frame updates the display before the final redraw");
    }
    windows.screenBitmap = NULL;
    gpWindowManager = previous;
}

static void checkAnimations()
{
    void (combatManager::*spell)(int, army*, int, bool) = &combatManager::SpellEffect;
    replaceMember(&TCombatWindow::combat_message, &BattleView::message);
    replaceMember(spell, &BattleView::animation);
    Headless::replace(launch_sample, play);
    blows();
    auras();
    commandGrid();
    summons();
    cloud();
}

} // namespace FindCasts
