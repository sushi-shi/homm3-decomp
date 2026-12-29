// The same window drivers handle clicks in the game. Stop at the point
// where the template would be drawn and supply the player's choices.
#include "combatwindow.h"
#include "era_bonus_table.h"
#include "era_window.h"

namespace MasteryChecks {

static bool commanderWindow(int kind, Era::WindowState& state, Era::WindowDriver* driver)
{
    if (!driver || (kind != Era::WindowKindCommanderPromotion && kind != Era::WindowKindCommanderSpells &&
                    kind != Era::WindowKindBonusTable))
        return false;
    Era::Window e = {0};
    static Era::WindowResult r;
    memset(&r,0,sizeof(r));
    e.window = kind;
    e.action = Era::WindowActionOpen;
    driver->answer(e,r);
    if (kind == Era::WindowKindBonusTable) {
        bool cure = false;
        for (int i = 0; i < r.count; ++i)
            if (r.changes[i].item == 10 && r.changes[i].op == Era::WindowChangeText &&
                strstr(r.changes[i].text, akSpellTraits[eSpellCure].m_name))
                cure = true;
        check(cure, "The bonus table names the Paladin's new default spell");
        e.action = Era::WindowActionRelease;
    } else if (kind == Era::WindowKindCommanderPromotion) {
        // DL276 pairs Arch Mage and Warden in places six and seven.
        bool offered = false;
        for (int i = 0; i < r.count; ++i)
            if (r.changes[i].item == 47 && r.changes[i].op == Era::WindowChangeSet)
                offered = true;
        check(offered, "A Caster can promote to Warden");
        e.action = Era::WindowActionRelease;
        e.item = 47;
        driver->answer(e,r);
    } else {
        const int known = Era::SpellPurchase + eSpellSummonFireElemental;
        const int before = Era::careerValue(state.subject,Era::OfficerSpellId);
        i32& gold = gpGame->player[state.player].resources[GOLD];
        // DL278. The last picture buys Fire Elementals, its box selects them.
        e.action = Era::WindowActionRelease;
        e.item = 14;
        Headless::silence();
        driver->answer(e,r);
        check(gold == 14999 && !Era::careerValue(state.subject,known) && Headless::heard("Not enough gold"),
              "The Warden cannot buy a fourth-level spell one gold short");
        ++gold;
        driver->answer(e,r);
        check(!gold && Era::careerValue(state.subject,known) && Era::careerValue(state.subject,Era::OfficerSpellId) == before,
              "Buying the spell leaves the original cast selected");
        e.item = 53;
        driver->answer(e,r);
        check(!gold && Era::careerValue(state.subject,Era::OfficerSpellId) == eSpellSummonFireElemental + 1,
              "Selecting the learned spell needs no more gold");
    }
    e.item = 30722;
    driver->answer(e,r);
    return r.close == Era::WindowCloseAccept;
}

static int heldKeys, troopViews;
struct OfficerMouse {
    int modifiers() { return heldKeys; }
    int inspect(int) { ++troopViews; return 0; }
};

static void warden(hero* who)
{
    bool (*show)(int, Era::WindowState&, Era::WindowDriver*) = Era::showWindow;
    Headless::replace(show, commanderWindow);
    Era::Commander npc = {0};
    if (!Era::commanderState(who,npc) || npc.status != 1) {
        check(false, "The hero starts with a Commander");
        return;
    }
    npc.level = 9;
    npc.experience = 14700;
    npc.skills[0] = npc.skills[1] = npc.skills[4] = npc.resistanceRank = 3;
    Era::saveCommander(who->id,npc);
    Era::setCareerValue(who->id,Era::CommanderPath,4);
    Era::setCareerValue(who->id,Era::CommanderKills,29);
    for (int fight = 0; fight < 2; ++fight) {
        // By the second battle the promoted Commander has the thirty kills
        // required to study a fourth-level spell.
        if (fight)
            Era::setCareerValue(who->id,Era::CommanderKills,30);
        TestBattle match;
        combatManager& b = *match.battle;
        b.EventCell = NULL;
        b.mainWindow = NULL;
        b.OnAntiMagicGarrison = false;
        b.Heroes[0] = who;
        b.currControl = b.currArmyGroup = COMBAT_ATTACKER;
        b.currArmyIndex = 1;
        b.SummonedElemental[0] = eCreatureNone;
        b.Armies[0][0].Init(eCreaturePikeman,10,who,COMBAT_ATTACKER,0,87,0);
        b.Armies[1][0].Init(eCreaturePikeman,10,NULL,COMBAT_DEFENDER,0,97,0);
        Era::beginCommanders();
        b.numArmies[0] += Era::putCommander(b,0,1,false);
        if (b.numArmies[0] != 2) {
            check(false, "The Commander takes the second place in the battle");
            return;
        }
        if (!fight) {
            gConfig.QuickCombat = 0;
            Era::officerCredit(0);
            gConfig.QuickCombat = 1;
            check(Era::careerValue(who->id,Era::CommanderPath) == 24 &&
                  !Era::careerValue(who->id,Era::CommanderKills),
                  "The thirtieth defeated stack opens the promotion and resets the Warden's count");
        } else {
            army& captain = b.Armies[0][1];
            check(!Era::careerValue(who->id,Era::OfficerSpellId) && Era::commanderSpell(captain)==eSpellCure,
                  "The Warden begins with its free spell without recording a purchase");
            gpGame->player[0].resources[GOLD] = 14999;
            gConfig.QuickCombat = 0;
            replaceMember(&inputManager::GetCurrQuals, &OfficerMouse::modifiers);
            replaceMember(&combatManager::RightClick, &OfficerMouse::inspect);
            message msg;
            msg.id = MESSAGE_WIDGET;
            msg.codeX = widget::WIDGET_RIGHT_SELECT;
            msg.codeY = TCombatWindow::COMBAT_FIELD_ID;
            msg.qualifier = MESSAGE_MODIFIER_RIGHT;
            msg.mouseX = msg.mouseY = 0;
            b.lastCellIndex = captain.gridIndex;
            b.IsLocalHuman[0] = true;
            b.gbThisNetHasControl = 1;
            heldKeys = troopViews = 0;
            b.ProcessCombatMsg(msg);
            heldKeys = MESSAGE_MODIFIER_CONTROL;
            b.gbThisNetHasControl = 0;
            b.ProcessCombatMsg(msg);
            b.gbThisNetHasControl = 1;
            b.lastCellIndex = b.Armies[0][0].gridIndex;
            b.ProcessCombatMsg(msg);
            check(troopViews == 3 && gpGame->player[0].resources[GOLD] == 14999,
                  "Plain right-click, a spectator and another stack all keep the troop view");
            b.lastCellIndex = captain.gridIndex;
            b.ProcessCombatMsg(msg);
            heldKeys = 0;
            check(troopViews == 3 && Era::commanderSpell(captain) == eSpellSummonFireElemental,
                  "Ctrl-right-click on the active Warden changes the spell and consumes the click");
            // Skip the cast animation in the headless game.
            gConfig.QuickCombat = 1;
            const int casts = captain.sMonInfo.m_numSpells;
            if (Era::commanderSpell(captain) == eSpellSummonFireElemental)
                captain.cast_spell(captain.gridIndex);
            const army& called = b.Armies[0][2];
            check(captain.sMonInfo.m_numSpells == casts - 1 && b.numArmies[0] == 3 &&
                  called.armyType == eCreatureFireElemental && called.numTroops == 8 &&
                  called.Is(creatureSummoned) && called.spellInfluence[eSpellFireShield] == 99 &&
                  (called.gridIndex % 17 == 1 || called.gridIndex % 17 == 2),
                  "Magic three summons eight shielded Fire Elementals into the rear two columns");
        }
        recordCommanders(b).settleCommanders();
    }
}

static void factionSpell(hero* who)
{
    Era::EditDialogResult edit = {0};
    edit.command = Era::EditCommandClass;
    edit.value = eTownRampart;
    char text[700];
    check(Era::trainerAction(who,NULL,NULL,edit,false) &&
          Era::officerNote(who,-1,5,text) && strstr(text,akSpellTraits[eSpellSummonFireElemental].m_name),
          "A Warden keeps a purchased spell after the trainer changes its faction");

    Era::setCareerValue(who->id,Era::OfficerSpellId,eSpellShield+1);
    check(!Era::careerValue(who->id,Era::SpellPurchase+eSpellShield) &&
          Era::officerNote(who,-1,5,text) && strstr(text,akSpellTraits[eSpellShield].m_name) &&
          Era::careerValue(who->id,Era::OfficerSpellId) == eSpellShield+1,
          "The Hierophant keeps its own Shield without buying it");
    edit.value = eTownCastle;
    Era::CommanderStatsResult stats;
    check(Era::trainerAction(who,NULL,NULL,edit,false) && !Era::careerValue(who->id,Era::OfficerSpellId) &&
          Era::commanderStats(who,stats,Era::commanderBattle) && stats.spell == eSpellCure,
          "The new faction changes its free spell before the first battle");
    check(Era::bonusTable(who) && !Era::careerValue(who->id,Era::OfficerSpellId) &&
          Era::commanderStats(who,stats,Era::commanderBattle) && stats.spell == eSpellCure,
          "Opening the bonus table leaves the current spell alone");

    edit.value = eTownTower;
    Era::setCareerValue(who->id,Era::CommanderPath,4);
    check(Era::trainerAction(who,NULL,NULL,edit,false) && Era::officerNote(who,-1,5,text) &&
          !Era::careerValue(who->id,Era::OfficerSpellId),
          "A basic Caster description leaves the spell alone");
    Era::setCareerValue(who->id,Era::CommanderPath,14);
    // Previous saves could retain an unpurchased spell from an earlier town.
    Era::setCareerValue(who->id,Era::OfficerSpellId,eSpellShield+1);
    check(Era::officerNote(who,-1,5,text) && strstr(text,akSpellTraits[eSpellLightningBolt].m_name) &&
          Era::commanderStats(who,stats,Era::commanderBattle) && stats.spell == eSpellLightningBolt &&
          Era::careerValue(who->id,Era::OfficerSpellId) == eSpellShield+1,
          "An old free spell cannot override the current faction or change on inspection");
}

// AC 18547 and 18565. A revival keeps the Warden's training. Only a
// completed new hire clears the Opals visited since dismissal.
static void recruit(hero* who)
{
    const int id = who->id;
    Era::Commander npc = {0};
    if (!Era::commanderState(who,npc)) {
        check(false, "Read the Warden before revival");
        return;
    }
    CommanderStop stop(who);
    town& city = stop.city();
    city.townType = eTownCastle;
    city.playerOwner = who->playerOwner;
    city.mageLevel = 3;
    i32& gold = gpGame->player[city.playerOwner].resources[GOLD];
    gold = 10000;
    Era::setCareerValue(id,Era::InheritedPath,7);
    Era::setCareerValue(id,Era::SecondPassive,32);
    npc.status = 2;
    Era::saveCommander(id,npc);
    check(Era::commanderTown(who,&city,false) &&
          Era::commanderState(who,npc) && npc.status == 1 &&
          Era::careerValue(id,Era::CommanderPath) == 24 &&
          Era::careerValue(id,Era::OfficerSpellId) == eSpellSummonFireElemental + 1,
          "Reviving the Warden keeps the class and selected spell");
    check(Era::careerValue(id,Era::InheritedPath) == 7 && Era::careerValue(id,Era::SecondPassive) == 32,
          "Revival preserves the inherited class and second passive");
    factionSpell(who);

    npc.status = 0;
    Era::saveCommander(id,npc);
    check(!Era::careerValue(id,Era::InheritedPath) && !Era::careerValue(id,Era::SecondPassive),
          "Dismissal clears both the inherited class and the second passive");
    // A save from before the fix may still contain these assignments.
    Era::setCareerValue(id,Era::InheritedPath,7);
    Era::setCareerValue(id,Era::SecondPassive,32);
    const type_point point(9,8,0);
    NewmapCell& opal = *gpGame->get_cell(point);
    NewmapCell saved = opal;
    opal.type = TREASURE_CHEST;
    opal.objectIndex = 7;
    opal.extraInfo = 0;
    enterTestSite(*who,point,true);
    opal = saved;
    check(Era::careerValue(id,Era::OpalVisits) == 1, "An Opal counts even without a Commander");
    gold = 999;
    check(!Era::commanderTown(who,&city,false) && gold == 999 &&
          Era::careerValue(id,Era::OpalVisits) == 1, "An unaffordable recruit keeps the Opal count");
    ++gold;
    Headless::silence();
    Headless::answers.push_back(DIALOG_RETURN_DECLINE);
    check(!Era::commanderTown(who,&city,true) && Headless::answers.empty() &&
          gold == 1000 && Era::careerValue(id,Era::OpalVisits) == 1 && !Era::careerValue(id,Era::OfficerSpellId),
          "Declining the hire keeps the Opal count and leaves the spell unset");
    Headless::answers.push_back(DIALOG_RETURN_ACCEPT);
    check(Era::commanderTown(who,&city,true) && Headless::answers.empty() && !gold &&
          Era::commanderState(who,npc) && npc.status == 1 && !Era::careerValue(id,Era::OpalVisits),
          "A fresh Commander receives no bonus from Opals visited before the hire");
    Era::Officer fresh;
    check(npc.faction == eTownCastle && !Era::careerValue(id,Era::OfficerSpellId) &&
          Era::officerOf(who,fresh) && fresh.spell == eSpellCure,
          "Hiring a Paladin starts with Cure immediately");
    check(!Era::careerValue(id,Era::InheritedPath) && !Era::careerValue(id,Era::SecondPassive),
          "A new Commander ignores a previous recruit's stored passives");
}

static SYSTEMTIME s_now;

static void readClock(SYSTEMTIME& now)
{
    now = s_now;
}

static void midnight(SYSTEMTIME from, SYSTEMTIME to, const char* message, bool legacy = false)
{
    const int total = Era::read(Era::MinutesPlayed, 0);
    s_now = from;
    Era::turnClock(0, true);
    if (legacy)
        Era::store(Era::TurnStart, 0, ((from.wYear * 12 + from.wMonth) * 30 + from.wDay) * 1440 + 1439);
    s_now = to;
    Era::turnClock(0, false);
    check(Era::read(Era::MinutesPlayed, 0) == total + 2, message);
}

static void playingTime()
{
    const Era::TurnTime previous = Era::readTurnTime;
    Era::readTurnTime = readClock;
    const int start = Era::read(Era::TurnStart, 0);
    const int total = Era::read(Era::MinutesPlayed, 0);
    const int other = Era::read(Era::TurnStart, 5);
    const SYSTEMTIME morning = { 2026, 12, 3, 23, 11, 58, 0, 0 };
    s_now = morning;
    Era::turnClock(5, true);
    Era::turnClock(0, true);
    check(Era::read(Era::TurnStart, 0) != start && Era::read(Era::TurnStart, 5) == other,
          "The clock starts for a local player and skips the AI");
    s_now.wHour = 12;
    s_now.wMinute = 1;
    Era::turnClock(0, false);
    check(Era::read(Era::MinutesPlayed, 0) == total + 3,
          "Advanced Classes records the three minutes either side of noon");
    Era::turnClock(0, true);
    s_now.wHour = 13;
    Era::turnClock(0, false);
    check(Era::read(Era::MinutesPlayed, 0) == total + 3,
          "The bonus table skips a turn lasting exactly an hour");
    s_now = morning;
    Era::turnClock(0, false);
    check(Era::read(Era::MinutesPlayed, 0) == total + 3,
          "Turning the wall clock back cannot subtract playing time");

    const SYSTEMTIME yearEnd = { 2026, 12, 0, 31, 23, 59 };
    const SYSTEMTIME newYear = { 2027, 1, 0, 1, 0, 1 };
    const SYSTEMTIME february = { 2027, 2, 0, 28, 23, 59 };
    const SYSTEMTIME march = { 2027, 3, 0, 1, 0, 1 };
    const SYSTEMTIME leapDay = { 2028, 2, 0, 29, 23, 59 };
    const SYSTEMTIME leapMarch = { 2028, 3, 0, 1, 0, 1 };
    midnight(february, march, "A short February ends after the 28th");
    midnight(leapDay, leapMarch, "Leap February ends after the 29th");
    midnight(yearEnd, newYear, "Midnight on New Year counts two minutes");
    midnight(yearEnd, newYear, "The old ambiguous New Year stamp recovers a short turn", true);

    s_now = yearEnd;
    s_now.wMinute = 58;
    Era::turnClock(0, true);
    {
        TGzFile save("state-test.gz", "wb6");
        check(Era::saveState(&save), "Save a turn started on the 31st");
    }
    Era::clearState();
    {
        TGzFile save("state-test.gz", "rb");
        check(Era::loadState(&save), "Restore a turn started on the 31st");
    }
    s_now = newYear;
    s_now.wHour = 23;
    s_now.wMinute = 59;
    Era::turnClock(0, false);
    check(Era::read(Era::MinutesPlayed, 0) == total + 11 && Era::read(Era::TurnStart, 0) < 0,
          "A saved 31st is distinct from the first of the next month");
    s_now = newYear;
    Era::turnClock(0, false);
    check(Era::read(Era::MinutesPlayed, 0) == total + 14,
          "A turn restored across New Year keeps the three minutes");
    Era::readTurnTime = previous;
    Era::store(Era::TurnStart, 0, start);
    Era::store(Era::MinutesPlayed, 0, total);
}

static void officers()
{
    hero* who = gpGame->GetHero(eHeroGier);
    who->playerOwner = giCurPlayer = giThisGamePos = 0;
    Era::careerRates();
    playingTime();
    who->Level = 21;
    // Scouting reveals the ground even on a trigger square where no reward
    // is possible. Each rank extends the reveal by one square.
    type_point p(15,15,0);
    who->mapX = 14;
    who->mapY = 15;
    who->mapZ = 0;
    gpGame->get_cell(p)->is_trigger = true;
    static unsigned short seen[36*36];
    unsigned short* surface = mapExtra;
    mapExtra = seen;
    Era::setRank(who,eSecSkillScouting,3);
    Era::scoutStep(who,p);
    check(Era::careerValue(who->id,Era::ScoutLimit) == 825 &&
          (*GetMapExtraPtr(23,15,0) & 1) && !(*GetMapExtraPtr(24,15,0) & 1),
          "Expert Scouting reveals eight squares around the next tile");
    Era::setRank(who,eSecSkillScouting,4);
    Era::scoutStep(who,p);
    check(Era::careerValue(who->id,Era::ScoutLimit) == 725 &&
          (*GetMapExtraPtr(24,15,0) & 1) && !(*GetMapExtraPtr(25,15,0) & 1),
          "Master Scouting reveals one more square and improves the chance of a find");
    Era::setRank(who,eSecSkillScouting,5);
    Era::scoutStep(who,p);
    check(Era::careerValue(who->id,Era::ScoutLimit) == 650 &&
          (*GetMapExtraPtr(25,15,0) & 1) && !(*GetMapExtraPtr(26,15,0) & 1),
          "Grandmaster Scouting reaches ten squares and keeps its own chance of a find");
    Era::setRank(who,eSecSkillScouting,4);
    mapExtra = surface;
    warden(who);
    recruit(who);
}

// The headless game has no combat panel. Capture the line at its normal
// destination, as Headless::install does for dialogs and pictures.
struct BattleLog {
    void message(const char* line, bool keep, bool priority)
    {
        check(keep && !priority, "Resistance writes a normal line in the combat history");
        Headless::said.push_back(line);
    }
};

static void skills()
{
    hero* who = gpGame->GetHero(eHeroSorsha);
    who->playerOwner = giCurPlayer = giThisGamePos = 0;
    const int slot = who->numSSs;
    who->GiveSS(eSecSkillSiegeBallistics,1);
    Headless::silence();
    check(Era::chooseSkill(who,eSecSkillSiegeBallistics,1,true) && Headless::heard("same expertise") &&
          who->GetNthSS(slot) == eSecSkillSiegeBallistics,
          "The Warfare popup explains the shared rank without changing the icon");
    Headless::answers.push_back(DIALOG_RETURN_CHOICE_1 + 2);
    check(Era::chooseSkill(who,eSecSkillSiegeBallistics,1,false) && Headless::answers.empty() &&
          who->GetNthSS(slot) == eSecSkillFirstAid && who->numSSs == slot + 1 &&
          who->SSLevel[eSecSkillSiegeBallistics] == 1 && who->SSLevel[eSecSkillBattlefieldBallistics] == 1,
          "Choosing First Aid replaces Ballistics in the same slot and keeps the other two skills");

    TestBattle match;
    combatManager& b = *match.battle;
    union {
        void (TCombatWindow::*real)(const char*,bool,bool);
        void (BattleLog::*capture)(const char*,bool,bool);
        void* code;
    } destination, replacement;
    destination.real = &TCombatWindow::combat_message;
    replacement.capture = &BattleLog::message;
    Headless::replace(destination.code,replacement.code);
    BattleLog log;
    b.mainWindow = reinterpret_cast<TCombatWindow*>(&log);
    who->SetSS(eSecSkillMagicResistance,eMasteryBasic);
    armyGroup& defenders = *b.ArmyGroups[1];
    defenders.Add(eCreatureHalberdier,10,0);
    Era::Disarmed reduced;
    Headless::silence();
    reduced.apply(who,&defenders);
    Era::disarmRound(b);
    check(defenders.armies[0] == eCreaturePikeman && Headless::said.empty(),
          "Quick combat downgrades the Halberdiers without displaying a message");
    gConfig.QuickCombat = 0;
    reduced.again();
    Era::disarmRound(b);
    Era::disarmRound(b);
    check(Headless::said.size() == 1 && Headless::heard(who->name) &&
          Headless::heard("powers of Resistance let her ignore the upgrades") && Headless::heard("neutral Monsters"),
          "Replaying visibly announces the heroine's Resistance once");
    // WoG 72 places a guest on the defending side before OnAfterBattleSetup.
    hero* guest = gpGame->GetHero(eHeroSirMullich);
    b.Heroes[COMBAT_DEFENDER] = guest;
    Headless::silence();
    reduced.again();
    Era::disarmRound(b);
    Era::disarmRound(b);
    const std::string enemy = std::string(guest->name) + "'s creatures!";
    check(Headless::said.size() == 1 && Headless::heard(who->name) && Headless::heard(enemy.c_str()) &&
          !Headless::heard("neutral Monsters"), "Resistance names the wandering army's guest hero once");
    b.Heroes[COMBAT_DEFENDER] = NULL;
    b.mainWindow = NULL;
    gConfig.QuickCombat = 1;
    reduced.restore();
}

} // namespace MasteryChecks
