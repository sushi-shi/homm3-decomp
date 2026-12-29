// Run with Advanced Classes to price routes for two heroes in either order.
extern THeroSpecificAbility g_heroSpecificAbilitiesImp[kNumHeroes];

namespace FixSkills {
static void pathfinder()
{
    hero local, computer;
    local.initialize(eHeroRion);
    local.playerOwner = 0;
    local.Level = 10;
    local.SSLevel[eSecSkillPathfinding] = eMasteryExpert;
    computer.initialize(eHeroCuthbert);
    computer.playerOwner = 5;
    computer.Level = 20;
    computer.SSLevel[eSecSkillPathfinding] = eMasteryExpert;
    THeroSpecificAbility& specialty = g_heroSpecificAbilitiesImp[local.id];
    const THeroSpecificAbility saved = specialty;
    specialty.m_type = eHeroAbilitySecondarySkill;
    specialty.m_skill = eSecSkillPathfinding;
    NewmapCell snow;
    snow.GroundSet = eTerrainSnow;
    snow.RoadSet = eRoadNone;
    snow.type = NOTHING;
    const hero* traveler[] = {&computer, &local, &computer, &local, NULL};
    for (int i = 0; i < 5; ++i) {
        const int cost = CalcTerrainCost(&snow, MAP_DIRECTION_NORTH, 1000, eMasteryExpert,
            eRoadNone, eMasteryInvalid, eMasteryInvalid, eTerrainNone, false, traveler[i]);
        check(cost == (traveler[i] == &local ? 90 : 100),
              "Pathfinding applies only to the actual traveler even after switching heroes");
    }
    local.Level = 22;
    check(Era::terrainCost(eTerrainSwamp, 3, 100, &local) == 84 &&
          Era::terrainCost(eTerrainSnow, 3, 100, &local) == 84 &&
          Era::terrainCost(eTerrainDirt, 3, 100, &local) == 100 &&
          Era::terrainCost(eTerrainSnow, 2, 100, &local) == 100,
          "terrain, level and mastery all determine the specialist cost");
    specialty = saved;
    check(Era::terrainCost(eTerrainSnow, 3, 100, &local) == 100,
          "changing the specialty cannot reuse the former guide's discount");
}

// Monsters.cpp 9026 encodes level and upgrade in alternate negative IDs.
static void tierArmy()
{
    // Gorgons precede Flies and Basilisks in the creature ID table, but
    // the Fortress recruits them after both. Conflux also has gaps.
    const TCreatureType fortress[] = {
        eCreatureGnoll, eCreatureGnollMarauder, eCreaturePrimitiveLizardman, eCreatureAdvancedLizardman,
        eCreatureSerpentFly, eCreatureDragonFly, eCreatureBasilisk, eCreatureGreaterBasilisk,
        eCreatureCopperGorgon, eCreatureBronzeGorgon, eCreatureWyvern, eCreatureWyvernMonarch,
        eCreatureHydra, eCreatureChaosHydra
    };
    const TCreatureType conflux[] = {
        eCreaturePixie, eCreatureSprite, eCreatureAirElemental, eCreatureStormElemental,
        eCreatureWaterElemental, eCreatureIceElemental, eCreatureFireElemental, eCreatureEnergyElemental,
        eCreatureEarthElemental, eCreatureMagmaElemental, eCreaturePsychicElemental, eCreatureMagicElemental,
        eCreatureFirebird, eCreaturePhoenix
    };
    for (int townId = 0; townId < kNumTownTypes; ++townId) {
        const THeroID id = THeroID(townId * 16);
        hero lead;
        lead.initialize(id);
        HeroExtra setup;
        setup.initialize(id);
        setup.Owner = 0;
        setup.bCustomArmies = true;
        bool correct = true;
        for (int upgrade = 0; upgrade <= 1; ++upgrade) {
            int tier;
            for (tier = 0; tier < 7; ++tier) {
                setup.armies[tier] = TCreatureType(-2 - 2 * tier - upgrade);
                setup.numTroops[tier] = short(tier + 1);
            }
            lead.initialize(&setup);
            for (tier = 0; tier < 7; ++tier) {
                const int code = 2 * tier + upgrade;
                const int expected = townId == eTownConflux ? int(conflux[code]) :
                                     townId == eTownFortress ? int(fortress[code]) : townId * 14 + code;
                correct = correct && lead.heroArmy.armies[tier] == expected && lead.heroArmy.numTroops[tier] == tier + 1;
            }
        }
        check(correct, "both placeholder forms resolve to the town's seven dwelling tiers");
        setup.armies[0] = eCreatureStoneGolem;
        setup.numTroops[1] = 0;
        lead.initialize(&setup);
        check(lead.heroArmy.armies[0] == eCreatureStoneGolem && lead.heroArmy.armies[1] == eCreatureNone,
              "an explicit stack and an empty slot survive random hero setup");
    }
}

static void travel()
{
    pathfinder();
    tierArmy();
}
}

// A running game may change even while input is waiting. Re-enter real
// save loading from the quantity dialog, then return the previous answer.
namespace FixSkills {
enum Reentry { Transfer, CreditChange, Reload };
static Reentry reentry;

static bool staleQuantity(const char*, const char*, char* line, int, bool)
{
    hero* who = gpGame->GetHero(eHeroGier);
    if (reentry == Transfer)
        who->playerOwner = 5;
    else if (reentry == CreditChange)
        Era::store(Era::PrimaryCredit, who->id, 250);
    else {
        TGzFile file("skill-action.gz", "rb");
        check(Era::loadState(&file), "Reload the real profile with the original credit while a prompt is open");
    }
    strcpy(line, "1");
    return true;
}

static void heroOrder()
{
    giCurPlayer = giThisGamePos = 0;
    gpCurPlayer = &gpGame->player[0];
    hero* who = gpGame->GetHero(eHeroGier);
    who->hero_class = eClassKnight;
    who->playerOwner = 0;
    memset(who->SSOrder, 0, sizeof(who->SSOrder));
    memset(who->SSLevel, 0, sizeof(who->SSLevel));
    who->numSSs = 0;
    who->GiveSS(0, 1);
    who->GiveSS(1, 1);
    Era::SkillCard cards[10];
    const char* invalid = "hero_bad onHeroSheet: invalid skill order or rank";
    for (int i = 0; i < 2; ++i) {
        Headless::expectedReport = invalid;
        int pages = 0;
        Era::heroSkills(who, 0, cards, pages, i != 0);
        check(Headless::expectedReport.empty() && cards[0].skill == 0 && cards[0].rank == 1 &&
              !strcmp(cards[0].name(), "Pathfinder") && cards[1].skill == 1,
              "Ignore a repeated skill or invented rank, then apply the next school label to the accepted card");
    }
    Headless::expectedReport = invalid;
    Era::HeroSheetResult sheet;
    const int offers[2] = {Era::skillOffer(0, 2), -1};
    Era::levelSkills(who, -1, offers, 2, cards, sheet);
    check(Headless::expectedReport.empty() && cards[0].picture() == offers[0] &&
          !strcmp(cards[0].name(), "Pathfinder") && !strstr(sheet.primary, "illegal"),
          "A rejected level card cannot change the offered rank or its primary caption");

    const int shift = MESSAGE_MODIFIER_SHIFT;
    for (int primary = 0; primary < kNumPrimarySkills; ++primary)
        who->SetPrimarySkill(primary, 2);
    const char* invalidLevel = "hero_bad onHeroLevel: invalid level award or skill offer";
    Era::LevelPlan first(who, ePriSkillAttack, who->Level);
    Headless::expectedReport = invalidLevel;
    Era::prepareLevel(who, first);
    check(Headless::expectedReport.empty() && first.primary == ePriSkillPower &&
          first.options[0] == 0 && first.options[1] == 1 && who->GetStoredPrimarySkill(ePriSkillPower) == 2,
          "Duplicate level offers change neither the primary nor the next school's starting proposal");
    Era::LevelPlan accepted(who, ePriSkillPower, who->Level);
    Era::prepareLevel(who, accepted);
    check(accepted.primary == ePriSkillKnowledge && accepted.options[0] == 1 && accepted.options[1] == 0,
          "The next listener receives the first accepted primary and pair in a fresh snapshot");
    Era::LevelPlan gap(who, ePriSkillDefense, who->Level);
    Headless::expectedReport = invalidLevel;
    Era::prepareLevel(who, gap);
    check(Headless::expectedReport.empty() && gap.primary == ePriSkillDefense &&
          gap.options[0] == Era::GameOffer && gap.options[1] == Era::GameOffer,
          "The native picker rejects an explicit right offer after an omitted left slot");
    bool forbidden[kNumSecSkills] = {false};
    forbidden[3] = true;
    Era::LevelPlan second(who, ePriSkillKnowledge, who->Level, forbidden);
    Headless::expectedReport = invalidLevel;
    Era::prepareLevel(who, second);
    check(Headless::expectedReport.empty() && !second.third && second.primary == ePriSkillKnowledge &&
          second.options[0] == Era::GameOffer && first.primary == ePriSkillPower,
          "A map-banned new skill cannot replace a draw or overwrite another level's proposal");
    Era::store(Era::PrimaryCredit, who->id, 375);
    Headless::expectedReport = invalidLevel;
    gbInNewGameSetup = 1;
    Era::runLevel(who, second, Era::HeroLevelPhaseAward);
    gbInNewGameSetup = 0;
    check(Headless::expectedReport.empty() && Era::read(Era::PrimaryCredit, who->id) == 375 &&
          !second.banked && who->GetStoredPrimarySkill(ePriSkillAttack) == 2,
          "Invalid setup credit rejects the entire level request before its extra stat is granted");
    Headless::silence();
    Headless::expectedReport = "hero_bad onHeroCommand: unsupported hero command";
    Headless::lines.push_back(Headless::TypedLine("1"));
    check(Era::primaryClick(who, ePriSkillDefense, shift) && Headless::expectedReport.empty() &&
          !Headless::heard("Too expensive") && Era::read(Era::PrimaryCredit, who->id) == 275 &&
          who->GetStoredPrimarySkill(ePriSkillDefense) == 3,
          "An unaffordable quote passes to the next valid listener without an extra dialog");
    Headless::silence();
    Headless::answers.push_back(DIALOG_RETURN_CANCEL);
    check(Era::primaryClick(who, ePriSkillPower, shift) && Headless::said.size() == 1 &&
          Headless::heard("Attend school?") && Era::read(Era::PrimaryCredit, who->id) == 275,
          "Declining a higher priority school prevents a second prompt");
    Headless::silence();
    Headless::lines.push_back(Headless::TypedLine("1"));
    Headless::expectedReport = "hero_school onHeroCommand: invalid skill price or quantity";
    check(Era::primaryClick(who, ePriSkillKnowledge, shift) && Headless::expectedReport.empty() &&
          who->GetStoredPrimarySkill(ePriSkillKnowledge) == 2 && Era::read(Era::PrimaryCredit, who->id) == 275,
          "A price switch after input cannot increment a skill or spend credit");
    Headless::silence();
    Headless::lines.push_back(Headless::TypedLine("1"));
    check(Era::primaryClick(who, ePriSkillPower, shift) && who->GetStoredPrimarySkill(ePriSkillPower) == 3 &&
          Era::read(Era::PrimaryCredit, who->id) == 125, "A custom lesson spends its quoted 150 hundredths once");

    Era::store(Era::PrimaryCredit, who->id, 300);
    {
        TGzFile file("skill-action.gz", "wb6");
        check(Era::saveState(&file), "Save a hero before opening the school");
    }
    Headless::replace(Era::askText, staleQuantity);
    for (int change = Transfer; change <= Reload; ++change) {
        reentry = Reentry(change);
        Era::store(Era::PrimaryCredit, who->id, 300);
        check(Era::primaryClick(who, ePriSkillAttack, shift) &&
              who->GetStoredPrimarySkill(ePriSkillAttack) == 2 &&
              Era::read(Era::PrimaryCredit, who->id) == (change == CreditChange ? 250 : 300) &&
              who->playerOwner == (change == Transfer ? 5 : 0),
              "Transferring, changing the credit or loading the same hero invalidates the pending purchase");
        who->playerOwner = 0;
    }
    check(!first.current(who) && !second.current(who),
          "Reloading the same hero invalidates pending level plans before they can resume");
    Headless::replace(Era::askText, Headless::onText);
    Headless::silence();
    Headless::lines.push_back(Headless::TypedLine("1"));
    check(Era::primaryClick(who, ePriSkillAttack, shift) && who->GetStoredPrimarySkill(ePriSkillAttack) == 3 &&
          Era::read(Era::PrimaryCredit, who->id) == 200,
          "A new command after loading still spends exactly once");
}
} // namespace FixSkills
