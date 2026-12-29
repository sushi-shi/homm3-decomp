// Through the adventure map, hero screen and battle preparation callers.
// The integration harness receives their dialogs before the window is drawn.
#include "era_cave.h"
#include "era_commanders.h"
#include "era_landmarks.h"
#include "era_magic.h"

namespace ReachVisits {
static void obelisks(hero* visitor)
{
    const type_point nearStone(7,8,0), farStone(9,8,0);
    NewmapCell* first = gpGame->get_cell(nearStone);
    NewmapCell* second = gpGame->get_cell(farStone);
    first->type = second->type = OBELISK;
    first->is_trigger = second->is_trigger = true;
    first->extraInfo = second->extraInfo = 0xffffffffUL;
    Era::assignSiteSpells();
    first->extraInfo = 0;
    second->extraInfo = 1;

    // Script 48. Leads for the first two chambers point to different
    // obelisks on this map. The rolls cover both sites on each visit.
    i32& gold = gpGame->player[visitor->playerOwner].resources[GOLD];
    const i32 before = gold;
    Era::store(Era::RogueLead,0,3);
    Headless::silence();
    SRand(7); // The first roll is 8 of 0..99, below the 20% lie threshold.
    enterTestSite(*visitor,nearStone,true);
    check(Headless::heard("lying to save his life") && Era::read(Era::RogueLead,0) == 2 &&
          gold == before && !visitor->get_number_in_backpack(true),
          "A Rogue's lie spends one lead without yielding treasure");
    Headless::silence();
    SRand(2306); // Second obelisk rolls 93, 3, 3 and 5.
    enterTestSite(*visitor,farStone,true);
    check(Headless::heard("telling the truth") && !Era::read(Era::RogueLead,0) &&
          gold == before + 5000 && visitor->get_number_in_backpack(true) == 2 &&
          visitor->HasArtifact(eArtifactScalesOfTheGreaterBasilisk) &&
          visitor->HasArtifact(eArtifactEmblemOfCognizance),
          "The other obelisk yields the two artifacts and gold from its own draws");
    Headless::silence();
    enterTestSite(*visitor,farStone,true);
    check(Headless::said.empty() && gold == before + 5000 && visitor->get_number_in_backpack(true) == 2,
          "A return visit cannot collect the same treasure twice");

    // A second lead rolls the same items with no room to carry them.
    hero packed=*visitor;
    packed.clearBackpackSlot(0);
    packed.clearBackpackSlot(1);
    for (int slot=0;slot<HERO_BACKPACK_CAPACITY;++slot)
        packed.add_to_backpack(eArtifactCentaursAxe,-1);
    const int souvenir = (packed.id * 100 + 57) * 8 + 7;
    Era::store(Era::PersonalState, souvenir, 52);
    {
        TGzFile save("souvenir.gz", "wb6");
        check(Era::saveState(&save), "save the survivor's unclaimed artifact");
    }
    Era::store(Era::PersonalState, souvenir, 0);
    {
        TGzFile save("souvenir.gz", "rb");
        check(Era::loadState(&save), "reload the survivor's unclaimed artifact");
    }
    Era::Visit door = {0};
    door.site = 57;
    door.hero = packed.id;
    door.player = packed.playerOwner;
    door.human = 1;
    door.x = 11;
    door.y = 12;
    Era::VisitResult wait = {0}, prize = {0};
    check(Era::visitStep(&packed, door, wait) && wait.personal[7] == 52 && wait.artifact == -1,
          "The same cave visitor still has a full bag");
    packed.clearBackpackSlot(63);
    check(Era::visitStep(&packed, door, prize) && prize.artifact == 52 && Era::applyVisit(&packed, door, prize) &&
          !Era::read(Era::PersonalState, souvenir) && packed.get_backpack(63).type == 52,
          "Revisiting a cave collects the original item and clears only this hero's claim");
    Era::store(Era::RogueLead,0,2);
    SRand(2306);
    Era::caveTrail(&packed,farStone);
    const int key=Era::tile(farStone)*kNumPlayers;
    check(Era::read(Era::CaveTreasure,key) && gold==before+10000 &&
          !packed.HasArtifact(eArtifactScalesOfTheGreaterBasilisk) && !packed.HasArtifact(eArtifactEmblemOfCognizance),
          "the obelisk keeps both items and awards gold once when the backpack is full");
    packed.clearBackpackSlot(0);
    SRand(712);
    Era::RandomStream next(712);
    Era::caveTrail(&packed,farStone);
    check(Era::read(Era::CaveTreasure,key) && gold==before+10000 &&
          packed.HasArtifact(eArtifactScalesOfTheGreaterBasilisk) && !packed.HasArtifact(eArtifactEmblemOfCognizance) &&
          Random(0,99)==next.between(0,99), "one empty slot collects only the first item without rerolling");
    {
        TGzFile save("trail.gz","wb6");
        check(Era::saveState(&save), "save the second trail item");
    }
    Era::store(Era::CaveTreasure,key,0);
    {
        TGzFile save("trail.gz","rb");
        check(Era::loadState(&save), "reload the trail");
    }
    packed.clearBackpackSlot(1);
    Era::caveTrail(&packed,farStone);
    check(!Era::read(Era::CaveTreasure,key) && gold==before+10000 && packed.HasArtifact(eArtifactEmblemOfCognizance),
          "the remaining item can be collected once after reloading");
    gold=before+5000;
    Headless::silence();

    // Script 35. The spell is visible only to players with the visit bit.
    const char* saved = gQuickViewText[OBELISK];
    gQuickViewText[OBELISK] = "Obelisk";
    gpGame->obeliskPool[1] = 1;
    const int spell = Era::read(Era::RuneSpell,1);
    check(!Era::adventurePopup(second,farStone,5) && Headless::said.empty(),
          "Another player cannot read a rune from our obelisk visit");
    check(spell > 0 && Era::adventurePopup(second,farStone,0) && Headless::heard("Obelisk\n\n(Visited)") &&
          Headless::firstIcon.resource == RES_SPELL && Headless::firstIcon.qualifier == spell,
          "Right click on a visited obelisk shows its assigned adventure spell");
    gQuickViewText[OBELISK] = saved;
}

static bool defeated;
static int ambushes;
static int fightRogues(hero& who, const type_point&, int unit, int count,
                       int ally, int aided, int&)
{
    ++ambushes;
    check(unit == eCreatureRogue && count == 210 && ally == -1 && aided == 0 &&
          !Era::read(Era::RoguePlans,2*who.id) && Era::read(Era::RoguePlans,2*who.id+1) &&
          Headless::heard("is ambushed by Rogues!") && !Headless::heard("Rogues stole"),
          "A contract clears before combat and the theft notice waits for the result");
    if (defeated)
        who.playerOwner = NO_PLAYER;
    return defeated ? COMBAT_WINNER_RIGHT : COMBAT_WINNER_LEFT;
}

static void theft(hero* victim)
{
    // One theft is awaiting the victim's next morning.
    const int slot = 2*victim->id + 1;
    const int ring = eArtifactDiplomatsRing;
    const std::string loss = std::string("Rogues stole ") + victim->name + "'s " +
                             akArtifactTraits[ring].m_name + "!";
    Era::store(Era::RoguePlans,slot,ring);
    Headless::silence();
    contractTurn(0);
    check(Headless::heard(loss.c_str()) && Headless::lastPictures.size() == 1 &&
          Headless::lastPictures[0].resource == RES_ARTIFACT && Headless::lastPictures[0].qualifier == ring &&
          !Era::read(Era::RoguePlans,slot),
          "The theft report names the victim and shows the stolen artifact");

    const int day=gpGame->day, week=gpGame->week;
    gpGame->day=1;
    gpGame->week=2;
    contractTurn(0);
    Era::Visit visit={0};
    visit.hero=victim->id;
    visit.player=victim->playerOwner;
    Era::VisitResult blessing={0};
    blessing.journal.pools=2;
    blessing.journal.altars=4;
    check(Era::caveJob(victim,visit,blessing),"first visitor receives a pool and an altar blessing");
    Era::store(Era::RoguePlans,slot,ring);
    {
        TGzFile save("rogue.gz","wb6");
        check(Era::saveState(&save), "save a Monday theft report and two new cave powers");
    }
    Era::store(Era::RoguePlans,slot,0);
    {
        TGzFile save("rogue.gz","rb");
        check(Era::loadState(&save), "reload the Monday cave records");
    }
    Headless::silence();
    contractTurn(5);
    const int stamp=victim->id*3;
    check(Headless::said.empty() && Era::read(Era::RoguePlans,slot)==ring &&
          Era::read(Era::CaveWeek,stamp+1)==2 && Era::read(Era::CaveWeek,stamp+2)==4,
          "another player's Monday keeps the pending report and the first player's new powers");
    gpGame->day=2;
    contractTurn(0);
    check(Headless::heard(loss.c_str()) && !Era::read(Era::RoguePlans,slot),
          "the owner's next morning consumes the theft report");
    gpGame->day=1;
    gpGame->week=3;
    contractTurn(5);
    check(!Era::read(Era::CaveWeek,stamp+1) && !Era::read(Era::CaveWeek,stamp+2),
          "the following Monday expires both powers regardless of who goes first");
    gpGame->day=day;
    gpGame->week=week;

    const hero saved = *victim;
    victim->mapX = victim->mapY = 3;
    victim->mapZ = 0;
    victim->heroArmy.Initialize();
    victim->heroArmy.Add(eCreaturePikeman,3,0);
    Headless::replace(Era::rescueFight, fightRogues);
    for (int lossCase = 0; lossCase < 2; ++lossCase) {
        defeated = lossCase != 0;
        Era::store(Era::RoguePlans,slot-1,1); // hero zero bought the ambush
        Era::store(Era::RoguePlans,slot,ring);
        Headless::silence();
        contractTurn(0);
        check(ambushes == lossCase+1 && Headless::heard(loss.c_str()) != defeated,
              "Only a surviving owner hears the later theft report");
    }
    Era::store(Era::RoguePlans,slot,0);
    *victim = saved;
    Headless::silence();
}

static void shrine(hero* attacker, hero* defender)
{
    // Two heroes have already prayed at the Forgotten Shrine (site 22).
    const int left = (attacker->id*100 + 22)*8;
    const int right = (defender->id*100 + 22)*8;
    Era::store(Era::PersonalState,left,eSpellBless);
    Era::store(Era::PersonalState,right,eSpellShield);
    Headless::silence();
    Era::recallPrayer(attacker);
    check(Headless::heard("a blessing for your next battle"),
          "The hero screen recalls a pending shrine blessing");
    Headless::silence();
    Era::BattlePreparation blessings(attacker, defender->playerOwner);
    blessings.effects(attacker, defender);
    const std::string notice = std::string("An ancient spirit lays ") +
        akSpellTraits[eSpellBless].m_name + " on " + attacker->name +
        "'s troops. Another one lays " + akSpellTraits[eSpellShield].m_name +
        " on " + defender->name + "'s troops.";
    check(Headless::heard(notice.c_str()) && Headless::firstIcon.resource == RES_SPELL &&
          Headless::firstIcon.qualifier == eSpellBless,
          "Battle preparation pairs each blessing with its hero, attacker first");
    blessings.restore();
    Headless::silence();
    Era::recallPrayer(attacker);
    check(!Era::read(Era::PersonalState,left) && !Era::read(Era::PersonalState,right) &&
          Headless::said.empty(), "The shrine reminder expires with both battle blessings");
}

static void witch(hero* visitor)
{
    // Script 12 with enhanced Commanders. The Witch Hut teaches Necromancy.
    const char* saved = gQuickViewText[WITCH_HUT];
    gQuickViewText[WITCH_HUT] = "Witch Hut";
    const type_point p(7,8,0);
    NewmapCell& hut = *gpGame->get_cell(p);
    const NewmapCell previous = hut;
    hut.type = WITCH_HUT;
    hut.objectIndex = hut.object_type_index = hut.extraInfo = 0;
    hut.is_trigger = 1;
    hut.set_witch_skill(eSecSkillNecromancy);
    const int savedPlayer = giCurPlayer;
    const int player = 0;
    giCurPlayer = player;
    strcpy(gText,"Witch Hut");
    Era::adventureHint(visitor,&hut,p,false);
    check(!strcmp(gText,"Witch Hut"),"An undiscovered hut keeps its lesson hidden");
    hut.item_id.visited_bits = 1 << player;
    Era::adventureHint(visitor,&hut,p,false);
    check(!strcmp(gText,"Witch Hut / (Commander: poisonous)"),
          "The map hint agrees with the enhanced Commander lesson in the popup");
    visitor->SetSS(eSecSkillNecromancy,eMasteryBasic);
    Headless::silence();
    check(!Era::hutPopup(visitor,&hut,p,(player+1)%kNumPlayers) && Headless::said.empty(),
          "Knowing a Witch Hut on one seat does not reveal the lesson on another");
    check(Era::hutPopup(visitor,&hut,p,player) && Headless::heard("(Already learned)") &&
          Headless::heard("(Commander: poisonous)"),
          "The popup knows the hero's skill and shows the enhanced Commander lesson");
    Headless::silence();
    check(Era::hutPopup(NULL,&hut,p,player) && !Headless::heard("(Already learned)") &&
          Headless::heard("(Commander: poisonous)"),"The known lesson is visible with no selected hero");
    hut = previous;
    giCurPlayer = savedPlayer;
    gQuickViewText[WITCH_HUT] = saved;
}

// The console has no pointer sprites or clock tick. Record what the
// player sees between the free vision and the offer to deliver the axe.
static int frame, shows, delay;
static std::string camera;
static mouseManager::EPointerSet pointers;
struct SkullView {
    void point(int selected, mouseManager::EPointerSet set)
    {
        if (!gpMouseManager->bNoChangePointer) {
            frame = selected;
            pointers = set;
        }
    }
    void show(bool force)
    {
        if (!force)
            ++shows;
    }
    void stop(bool waiting, bool draw)
    {
        if (!waiting && draw)
            camera += "stop ";
    }
    void draw(bool force)
    {
        if (!force)
            camera += "draw ";
    }
    void radar(bool update, bool partial, bool mines, bool heroes, bool towns)
    {
        if (update && partial && !mines && !heroes && !towns)
            camera += "radar ";
    }
    void present(int mouse, int force)
    {
        if (!mouse && !force)
            camera += "present ";
    }
};

static void pauseVision(int duration)
{
    camera += "wait ";
    delay = duration;
    if (duration)
        check(duration == 2000 && shows == 1 && gpMouseManager->bNoChangePointer &&
              pointers == mouseManager::ADVENTURE_SET && frame == ADV_WAIT_POINTER &&
              Headless::said.size() == 1 && Headless::heard("gift of a free vision"),
              "The Living Skull holds the visible hourglass over the axe for two seconds");
}

static void livingSkull(hero* visitor)
{
    mouseManager* previous = gpMouseManager;
    mouseManager mouse;
    mouse.status = baseManager::STATUS_ACTIVE;
    mouse.bNoChangePointer = 0;
    gpMouseManager = &mouse;
    replaceMember(&mouseManager::SetPointer, &SkullView::point);
    replaceMember(&mouseManager::ShowPointer, &SkullView::show);
    // Run the real ShowThis including both draws. Stop at the rendering calls.
    void (advManager::*draw)(bool) = &advManager::CompleteDraw;
    void (advManager::*radar)(bool,bool,bool,bool,bool) = &advManager::UpdateRadar;
    replaceMember(&advManager::DemobilizeCurrHero, &SkullView::stop);
    replaceMember(draw, &SkullView::draw);
    replaceMember(radar, &SkullView::radar);
    replaceMember(&advManager::UpdateScreen, &SkullView::present);
    Headless::replace(GameTime::Delay, pauseVision);

    const type_point place(15,9,0);
    NewmapCell* skull = gpGame->get_cell(place);
    skull->type = PYRAMID;
    skull->objectIndex = 50;
    skull->is_trigger = true;
    NewmapCell* prize = gpGame->get_cell(type_point(17,11,0));
    prize->type = ARTIFACT;
    prize->objectIndex = eArtifactCentaursAxe;
    prize->is_trigger = true;
    Headless::silence();
    Headless::answers.push_back(DIALOG_RETURN_DECLINE);
    check(useLandmark(visitor,skull,place,true) && delay == 2000 && shows == 2 &&
          !mouse.bNoChangePointer && pointers == mouseManager::DEFAULT_SET &&
          frame == mouseManager::DEFAULT_ARROW_POINTER && Headless::heard("Will you pay this price?"),
          "The Living Skull unlocks the default arrow for the delivery question");
    const char* sequence = "stop draw radar present wait draw present ";
    const type_point& origin = gpAdvManager->map_origin;
    check(camera == sequence && origin.x == 17 - advManager::HERO_VIEW_TILE_X &&
          origin.y == 11 - advManager::HERO_VIEW_TILE_Y && origin.z == 0,
          "The axe stays in view after declining delivery");
    camera.erase();
    gpAdvManager->showPlace(place, 0);
    check(camera == sequence && delay == 0 && origin.x == place.x - advManager::HERO_VIEW_TILE_X &&
          origin.y == place.y - advManager::HERO_VIEW_TILE_Y && origin.z == place.z,
          "A zero delay still draws twice and updates the radar on the new square");
    gpMouseManager = previous;
}

static void encounters()
{
    static advManager view;
    advManager* previous = gpAdvManager;
    view.map = &gpGame->worldMap;
    gpAdvManager = &view;
    hero* visitor = gpGame->GetHero(eHeroRion);
    hero* enemy = gpGame->GetHero(eHeroThorgrim);
    visitor->playerOwner = 0;
    enemy->playerOwner = 5;
    obelisks(visitor);
    theft(visitor);
    shrine(visitor,enemy);
    witch(visitor);
    livingSkull(visitor);
    gpAdvManager = previous;
}
}
