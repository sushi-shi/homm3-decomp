// ES 724, 733, 744, 768, 775, 796 and 880. Observe the actual transactions between prompts.
// The map and its resource bar are absent in the headless game.
namespace OptionRedraw {

static hero* visitor;
static int views, bars;
static int secondFee;

static void view()
{
    ++views;
    if (views <= 2)
        check(Headless::said.size() == unsigned(views) && bars == views - 1 &&
              visitor->currMobility == 1000 - 400 * views,
              "Each repair spends movement before updating the current view");
    else
        check(visitor->heroArmy.armies[1] == eCreatureRogue &&
              visitor->heroArmy.numTroops[1] == 6 && visitor->heroArmy.armies[2] == eCreatureNone,
              "The dwelling shows the new troops before offering recruitment");
}

static void resources()
{
    ++bars;
    if (bars <= 2)
        check(views == bars && Headless::said.size() == unsigned(bars) &&
              gpCurPlayer->resources[GOLD] == (bars == 1 ? secondFee : 0),
              "Each payment reaches the bar before the next repair prompt");
    else
        check(Headless::said.size() == 1 &&
              gpCurPlayer->resources[GOLD] == akCreatureTypeTraits[eCreatureGoldGolem].cost[GOLD] * 4 / 10,
              "The bar shows the defeated golems' gold after the message");
}

static int treasure(const char* text, const std::vector<type_dialog_resource>& pictures,
                    int type, const char (*captions)[24], Era::PictureLayout layout)
{
    check(visitor->currMobility == 0 && gpCurPlayer->resources[GOLD] == 0 && bars == 2,
          "The loot message follows the movement cost and precedes the gold");
    return Headless::onPictures(text, pictures, type, captions, layout);
}

static int studied;

static void guild()
{
    ++studied;
    const int mana = akSpellTraits[eSpellLightningBolt].m_manaCost[0];
    check(Headless::said.size() == unsigned(studied) &&
          gpCurPlayer->resources[GOLD] == (studied == 1 ? 5 * mana * mana : 0) &&
          visitor->is_in_spellbook(eSpellMagicBolt) &&
          visitor->is_in_spellbook(eSpellLightningBolt) == (studied == 2),
          "Each mage guild offer shows the result of the preceding purchase");
}

static void replaceScroll(TNormalDialogInfo info);

static void scrolls()
{
    giCurPlayer = giThisGamePos = 0;
    gpCurPlayer = &gpGame->player[0];
    const bool inactive = gpGame->playerDead[0];
    gpGame->playerDead[0] = false;
    Era::startMemory();
    visitor = gpGame->GetHero(eHeroCuthbert);
    visitor->id = eHeroCuthbert;
    visitor->playerOwner = 0;
    visitor->clear_spellbook();
    check(visitor->equip_artifact(eArtifactSpellbook, eArtifactSlotSpellbook) &&
          visitor->add_to_backpack(type_artifact(eSpellMagicBolt), -1) &&
          visitor->add_to_backpack(type_artifact(eSpellLightningBolt), -1),
          "A visitor brings two scrolls and a spellbook");
    const int id = gpGame->townPool.size();
    gpGame->townPool.resize(id + 1);
    town& site = gpGame->townPool[id];
    site.id = id;
    site.townType = eTownCastle;
    site.playerOwner = 0;
    site.occupyingHero = eHeroCuthbert;
    site.mageLevel = 5;
    Headless::replace(Era::refreshDialog, guild);
    Headless::silence();
    const int shift = MESSAGE_MODIFIER_SHIFT;
    check(!Era::guildClick(site, 0) && Headless::said.empty(),
          "The ordinary guild click uses the town's normal handler");
    site.occupyingHero = THeroID(-1);
    check(Era::guildClick(site, shift) && Headless::said.size() == 1 && !studied,
          "The guild cannot teach a garrison hero in the visitor's absence");
    site.occupyingHero = eHeroCuthbert;
    gpCurPlayer->resources[GOLD] = 10000;
    Headless::silence();
    void (*dialog)(TNormalDialogInfo) = DoNormalDialog;
    Headless::replace(dialog, replaceScroll);
    check(Era::guildClick(site, shift) && !studied && Headless::said.size() == 1 &&
          gpCurPlayer->resources[GOLD] == 10000 && !visitor->is_in_spellbook(eSpellMagicBolt) &&
          visitor->get_backpack(0).spell == eSpellLightningBolt,
          "Replacing the scroll during the guild question cancels the lesson before payment");
    Headless::replace(dialog, Headless::onDialog);
    visitor->clearBackpackSlot(0);
    check(visitor->add_to_backpack(type_artifact(eSpellMagicBolt), 0), "Return the first scroll");
    Headless::silence();
    Headless::answers.push_back(DIALOG_RETURN_DECLINE);
    gpCurPlayer->resources[GOLD] = 0;
    check(Era::guildClick(site, shift) && !studied && Headless::said.size() == 3,
          "Declining the first spell and failing to pay for the second leaves the bar alone");
    const int first = akSpellTraits[eSpellMagicBolt].m_manaCost[0];
    const int second = akSpellTraits[eSpellLightningBolt].m_manaCost[0];
    gpCurPlayer->resources[GOLD] = 5 * (first * first + second * second);
    Headless::silence();
    check(Era::guildClick(site, shift) && studied == 2 && !gpCurPlayer->resources[GOLD],
          "The guild refreshes once per scroll at exact gold");
    gpGame->townPool.resize(id);
    gpGame->playerDead[0] = inactive;
}

static int sacrifices;

static void backpack()
{
    ++sacrifices;
    check(visitor->mana == 15 * akSpellTraits[eSpellMagicBolt].m_level &&
          visitor->get_backpack(0).type == eArtifactNone,
          "Both the new mana and the empty backpack slot appear in the same update");
}

static void replaceScroll(TNormalDialogInfo info)
{
    Headless::onDialog(info);
    visitor->clearBackpackSlot(0);
    check(visitor->add_to_backpack(type_artifact(eSpellLightningBolt), 0),
          "A modal callback replaces the offered scroll in the same slot");
}

static void useScroll()
{
    visitor = gpGame->GetHero(eHeroGier);
    visitor->playerOwner = 0;
    visitor->mana = 0;
    check(visitor->add_to_backpack(type_artifact(eSpellMagicBolt), 0), "Carry a Magic Arrow scroll");
    Headless::silence();
    Headless::replace(Era::refreshDialog, backpack);
    Headless::answers.push_back(DIALOG_RETURN_DECLINE);
    check(Era::artifactClick(visitor, 0, true, false, MESSAGE_MODIFIER_CONTROL) && !sacrifices && !visitor->mana &&
          Headless::firstIcon.resource == RES_SPELL && Headless::firstIcon.qualifier == eSpellMagicBolt,
          "Declining the sacrifice keeps the pictured scroll in view");
    check(Era::artifactClick(visitor, 0, true, true, MESSAGE_MODIFIER_CONTROL) && sacrifices == 1,
          "A confirmed sacrifice refreshes the entire front window");
    check(visitor->add_to_backpack(type_artifact(eSpellMagicBolt), 0) &&
          Era::artifactClick(visitor, 0, true, false, MESSAGE_MODIFIER_CONTROL, 1) && sacrifices == 1 &&
          visitor->get_backpack(0).type == eArtifactNone,
          "A meeting's left click leaves the repaint to the caller");
    const int mana = visitor->mana;
    void (*dialog)(TNormalDialogInfo) = DoNormalDialog;
    Headless::replace(dialog, replaceScroll);
    check(visitor->add_to_backpack(type_artifact(eSpellMagicBolt), 0) &&
          Era::artifactClick(visitor, 0, true, false, MESSAGE_MODIFIER_CONTROL) &&
          visitor->get_backpack(0).spell == eSpellLightningBolt && visitor->mana == mana && sacrifices == 1,
          "An answer for a previous scroll cannot spend its replacement or pay out");
    Headless::replace(dialog, Headless::onDialog);
}

static int choices, panels;

static int level(hero*, int, const int* offers)
{
    ++choices;
    check(choices == panels + 1 && (offers[0] >= 0) == (choices == 1),
          "Each interactive level starts after the preceding panel update");
    return offers[0] >= 0 ? 0 : -1;
}

static void panel()
{
    ++panels;
    int total = 0;
    for (int i = 0; i < kNumPrimarySkills; ++i)
        total += visitor->GetStoredPrimarySkill(i);
    check(panels == choices && total == 8 + panels &&
          visitor->numSSs == (panels == 1 ? 1 : Era::maxSkills()),
          "The adventure panel follows both skill awards, including a primary alone");
}

static void levels()
{
    visitor = gpGame->GetHero(eHeroCragHack);
    visitor->id = eHeroCragHack;
    visitor->hero_class = eClassBarbarian;
    visitor->playerOwner = 0;
    visitor->Level = 3;
    memset(visitor->SSLevel, 0, sizeof(visitor->SSLevel));
    memset(visitor->SSOrder, 0, sizeof(visitor->SSOrder));
    visitor->numSSs = 0;
    int i;
    for (i = 0; i < kNumPrimarySkills; ++i)
        visitor->SetPrimarySkill(i, 2);
    Headless::replace(Era::askThreeSkills, level);
    Headless::replace(Era::refreshMapLocators, panel);
    gbInNewGameSetup = 0;
    check(thirdLevel(visitor, true) && panels == 1, "The player takes a secondary skill");
    for (i = 0; i < kNumSecSkills; ++i)
        visitor->GiveSS(i, 3);
    check(thirdLevel(visitor, true) && panels == 2, "All the hero's secondary skills are expert");
    check(thirdLevel(visitor, false) && panels == 2, "Silent awards leave the panel alone");
    gbInNewGameSetup = 1;
    check(thirdLevel(visitor, true) && choices == 2 && panels == 2,
          "The map can award a level before the player sees the adventure screen");
    gbInNewGameSetup = 0;
    visitor->playerOwner = 5;
    check(thirdLevel(visitor, true) && choices == 2 && panels == 2,
          "The computer receives a level without a dialog or a redraw");
}

static int charges, notices;

static void payment()
{
    ++charges;
    check(!notices && !gpCurPlayer->resources[WOOD] && !gpCurPlayer->resources[GOLD],
          "The last wood and gold are deducted before the rate notice");
}

static bool rateNotice(int kind, Era::WindowState& state, Era::WindowDriver*)
{
    ++notices;
    check(charges == 1 && kind == Era::WindowKindBankRate && state.values[0] == WOOD &&
          state.values[1] == 4 && state.values[2] == 3,
          "The rate notice opens over the new balance");
    return true;
}

static void installment()
{
    giCurWatchPlayer = giCurPlayer = giThisGamePos = 0;
    gpCurPlayer = &gpGame->player[0];
    gpCurPlayer->resources[WOOD] = 1;
    gpCurPlayer->resources[GOLD] = 15;
    gpGame->month = gpGame->week = 1;
    gpGame->day = 2;
    Era::store(Era::BankDate, 0, 1);
    Era::store(Era::Interest, WOOD, 4);
    Era::store(Era::Debt, WOOD, 14);
    Era::store(Era::DailyDue, WOOD, 2);
    bool (*show)(int, Era::WindowState&, Era::WindowDriver*) = Era::showWindow;
    Headless::replace(show, rateNotice);
    Headless::replace(Era::refreshMapResources, payment);
    Era::bankMorning(0, true);
    check(charges == 1 && notices == 1 && Era::read(Era::Debt, WOOD) == 13,
          "A short payment updates the bar once even when the bank raises interest");
}

} // namespace OptionRedraw

static void checkFindRedrawOptions()
{
    using namespace OptionRedraw;
    TestBattle context;
    giCurPlayer = 5;
    gpCurPlayer = &gpGame->player[giCurPlayer];
    visitor = mapHero(eHeroRislav, 5, 1, eSecSkillBattlefieldBallistics, eMasteryBasic);
    visitor->currMobility = 1000;
    const int firstFee = 2 * akCreatureTypeTraits[eCreatureBallista].cost[GOLD];
    secondFee = 2 * akCreatureTypeTraits[eCreatureAmmoCart].cost[GOLD];
    i32& gold = gpCurPlayer->resources[GOLD];
    gold = firstFee + secondFee;
    Headless::replace(Era::refreshDialog, OptionRedraw::view);
    Headless::replace(Era::refreshMapResources, OptionRedraw::resources);
    Headless::silence();
    Headless::answers.push_back(DIALOG_RETURN_DECLINE);
    const bool human = gpCurPlayer->isHuman;
    gpCurPlayer->isHuman = true;
    check(visitor->equip_artifact(eArtifactBallista, eArtifactSlotWarMachine1), "Deploy the Ballista");
    Era::BattleRewards first(visitor, NULL, NULL);
    visitor->DestroySiegeWeaponArtifact(eCreatureBallista);
    first.complete(0, false, false, false, false, NULL);
    check(!views && !bars && Headless::said.size() == 1 && gold == firstFee + secondFee,
          "Declining a repair leaves the bar and current view alone");
    Headless::silence();
    check(visitor->equip_artifact(eArtifactBallista, eArtifactSlotWarMachine1) &&
          visitor->equip_artifact(eArtifactAmmoCart, eArtifactSlotWarMachine2), "Deploy two siege weapons");
    Era::BattleRewards second(visitor, NULL, NULL);
    visitor->DestroySiegeWeaponArtifact(eCreatureBallista);
    visitor->DestroySiegeWeaponArtifact(eCreatureAmmoCart);
    second.complete(0, false, false, false, false, NULL);
    gpCurPlayer->isHuman = human;
    check(views == 2 && bars == 2 && gold == 0 && visitor->IsWieldingArtifact(eArtifactAmmoCart),
          "Both repairs show their cost in turn");

    visitor->heroArmy.Initialize();
    visitor->heroArmy.Add(eCreaturePeasant, 5, 1);
    visitor->heroArmy.Add(eCreatureHalfling, 15, 2);
    const type_point contact(1, 1, 0);
    NewmapCell& site = *gpGame->get_cell(contact);
    const NewmapCell saved = site;
    site.type = CREATURE_GENERATOR_1;
    site.objectIndex = 78;
    site.extraInfo = 0;
    Headless::answers.push_back(DIALOG_RETURN_DECLINE);
    check(Era::AdventureVisit(*visitor,site,contact,true).use() && views == 2 &&
          visitor->heroArmy.armies[1] == eCreaturePeasant && visitor->heroArmy.armies[2] == eCreatureHalfling,
          "Declining the exchange keeps the old army");
    check(Era::AdventureVisit(*visitor,site,contact,true).use() && views == 3 && bars == 2,
          "Accepting the exchange refreshes only the current view");

    Headless::silence();
    Headless::replace(Era::askPictures, OptionRedraw::treasure);
    site.type = MONSTER;
    site.extraInfo = 0;
    site.objectIndex = eCreatureGoldGolem;
    site.monster_info.qty = 4;
    Era::store(Era::LootChoice, 5, 1);
    {
        Era::AdventureVisit meeting(*visitor, site, contact, true);
        check(meeting.enter(), "Entering the monster encounter");
        Era::resolveMonsters(Era::MonsterDefeated, contact);
        meeting.finish();
    }
    check(views == 3 && bars == 3 && gold > 0, "Loot refreshes only the resource bar");

    Headless::silence();
    Era::BattleRewards third(visitor, NULL, NULL);
    visitor->DestroySiegeWeaponArtifact(eCreatureBallista);
    gold = firstFee;
    third.complete(0, true, false, false, false, NULL);
    check(!gold, "An automatic repair still costs gold");
    {
        Era::AdventureVisit meeting(*visitor, site, contact, false);
        check(meeting.enter(), "Entering the monster encounter");
        Era::resolveMonsters(Era::MonsterDefeated, contact);
        meeting.finish();
    }
    site.type = CREATURE_GENERATOR_1;
    site.objectIndex = 77;
    site.extraInfo = 0;
    check(gold > 0 && Era::AdventureVisit(*visitor,site,contact,false).use() &&
          visitor->heroArmy.armies[1] == eCreatureNomad && visitor->heroArmy.numTroops[1] == 3 &&
          Headless::said.empty() && views == 3 && bars == 3,
          "Automatic repairs, loot and exchanges leave the screen alone");
    site = saved;
    OptionRedraw::scrolls();
    OptionRedraw::useScroll();
    OptionRedraw::levels();
    OptionRedraw::installment();
}
