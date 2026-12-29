// Script 27 changes BM:U4 by creature type when the stack gets its turn.
static void checkAstralSpiritTurns()
{
    const int saved = Era::read(Era::ChallengeChoice,1);
    type_point p(2,2,0);
    NewmapCell* tile = gpGame->get_cell(p);
    tile->type = CREATURE_BANK;
    tile->objectIndex = 0;
    for (int blocked = 0; blocked < 2; ++blocked) {
        Era::store(Era::ChallengeChoice,1,1+blocked*2048);
        TestBattle match;
        combatManager& b = *match.battle;
        b.Heroes[0] = gpGame->GetHero(eHeroCiele);
        b.Heroes[0]->playerOwner = 0;
        b.Armies[0][0].Init(eCreaturePikeman,12,b.Heroes[0],COMBAT_ATTACKER,0,87,0);
        army& temple = b.Armies[1][0];
        army& spirit = b.Armies[1][1];
        temple.Init(TCreatureType(eCreatureCommanderDefender+eTownTower),1,NULL,COMBAT_DEFENDER,0,97,0);
        spirit.Init(TCreatureType(eCreatureCommanderDefender+eTownConflux),1,NULL,COMBAT_DEFENDER,1,99,6);
        b.numArmies[1] = 2;
        Era::resetCommander(eHeroCiele);
        Era::beginCommanders();
        b.numArmies[0] += Era::putCommander(b,0,1,false);
        army& own = b.Armies[0][1];
        Era::guardBattle(b,p);
        Era::guardsPlaced(b);
        check(b.numArmies[0] == 2 && Era::commanderSpell(own) == eSpellCounterstroke,
              "Ciele's Astral Spirit starts with Counterstrike and keeps its casts");
        check(spirit.get_dragon_spell() == eSpellCounterstroke && temple.get_dragon_spell() == eSpellCounterstroke &&
              spirit.sMonInfo.m_numSpells == 1 && temple.sMonInfo.m_numSpells == 1-blocked,
              "the bank preserves a summon charge while blocking the other guard's upcoming Prayer");
        SRand(921);
        const int summon = SRandom(eSpellSummonFireElemental,eSpellSummonAirElemental);
        const int next = SRandom(0,32767);
        SRand(921);
        Era::commanderTurn(spirit);
        check(spirit.get_dragon_spell() == summon && Era::commanderSpell(spirit) == summon &&
              temple.get_dragon_spell() == eSpellCounterstroke,
              "an Astral Spirit can use its summon and leaves its companion alone");
        Era::commanderTurn(temple);
        check(temple.get_dragon_spell() == eSpellPrayer && Era::commanderSpell(temple) == (blocked ? -1 : eSpellPrayer) &&
              spirit.get_dragon_spell() == summon && SRandom(0,32767) == next,
              "the Temple Guardian switches only its own spell to Prayer without another roll");
        if (b.numArmies[0] == 2) {
            Era::commanderTurn(own);
            check(Era::commanderSpell(own) >= eSpellSummonFireElemental &&
                  Era::commanderSpell(own) <= eSpellSummonAirElemental,
                  "Ciele's Astral Spirit can summon on its first turn");
        }
        recordCommanders(b).settleCommanders();
    }
    Era::store(Era::ChallengeChoice,1,saved);
}

static void checkBorrowedCaster(THeroID id, int spell)
{
    hero* guest = gpGame->GetHero(id);
    guest->playerOwner = -1;
    guest->mapX = guest->mapY = guest->mapZ = -1;
    gpGame->heroAllocInfo[id] = hero::HERO_AVAILABILITY_FREE;
    hero* hired = Era::neutralLeader(true,true);
    check(hired == guest, "a neutral army borrows the available hero");
    if (hired != guest)
        return;
    Era::resetCommander(id);
    type_point p(2,2,0);
    gpGame->get_cell(p)->type = MONSTER;
    gpGame->get_cell(p)->objectIndex = eCreatureIceElemental;
    TestBattle match;
    combatManager& b = *match.battle;
    b.Heroes[0] = gpGame->GetHero(eHeroGem);
    b.Heroes[1] = guest;
    b.Armies[0][0].Init(eCreaturePikeman,12,b.Heroes[0],COMBAT_ATTACKER,0,87,0);
    army& ice = b.Armies[1][0];
    ice.Init(eCreatureIceElemental,10,guest,COMBAT_DEFENDER,0,97,0);
    ice.sMonInfo.m_numSpells = 3;
    Era::beginCommanders();
    b.numArmies[1] += Era::putCommander(b,1,1,false);
    army& caster = b.Armies[1][1];
    Era::guardBattle(b,p);
    Era::guardsPlaced(b);
    check(!ice.sMonInfo.m_numSpells && b.numArmies[1] == 2 && Era::commanderSpell(caster) == spell,
          "the elemental loses its protection charges while its leader keeps healing or summons");
    if (b.numArmies[1] == 2 && id == eHeroCiele) {
        Era::commanderTurn(caster);
        check(Era::commanderSpell(caster) >= eSpellSummonFireElemental &&
              Era::commanderSpell(caster) <= eSpellSummonAirElemental,
              "the borrowed Astral Spirit has a summon charge on the first turn");
    }
    recordCommanders(b).settleCommanders();
    Era::releaseLeader(guest);
    gpGame->heroAllocInfo[id] = hero::HERO_AVAILABILITY_PRISON;
}

// WoG 72 lends a hero to a wandering army before the battlefield is set up.
static void checkNeutralCommanderCasts()
{
    if (!Era::unitAvailable(eCreatureCommanderAttacker))
        return;
    checkAstralSpiritTurns();
    const THeroID id = eHeroSolmyr;
    hero* guest = gpGame->GetHero(id);
    guest->playerOwner = -1;
    guest->mapX = guest->mapY = guest->mapZ = -1;
    for (int i = 0; i < kNumHeroes; ++i)
        gpGame->heroAllocInfo[i] = hero::HERO_AVAILABILITY_PRISON;
    checkBorrowedCaster(eHeroCiele,eSpellCounterstroke);
    checkBorrowedCaster(eHeroRion,eSpellCure);
    gpGame->heroAllocInfo[id] = hero::HERO_AVAILABILITY_FREE;
    hero* hired = Era::neutralLeader(true,true);
    check(hired == guest && Era::randomLeader() &&
          unsigned(guest->playerOwner) < kNumPlayers && gpGame->playerDead[guest->playerOwner],
          "the wandering army borrows a Tower hero from an eliminated player");
    if (hired != guest)
        return;

    Era::resetCommander(id);
    Era::Commander npc = {0};
    check(Era::commanderState(guest,npc) && npc.status == 1 && npc.faction == eTownTower,
          "the borrowed hero has a living Tower Commander");
    npc.skills[4] = npc.resistanceRank = 2;
    Era::saveCommander(id,npc);
    TestBattle match;
    combatManager& b = *match.battle;
    b.Heroes[0] = gpGame->GetHero(eHeroGem);
    b.Heroes[0]->playerOwner = 0;
    b.Heroes[1] = guest;
    b.Armies[0][0].Init(eCreaturePikeman,12,b.Heroes[0],COMBAT_ATTACKER,0,87,0);
    army& ogre = b.Armies[1][0];
    ogre.Init(eCreatureOgreMage,12,guest,COMBAT_DEFENDER,0,97,0);
    ogre.sMonInfo.m_numSpells = 3;
    type_point p(2,2,0);
    NewmapCell* tile = gpGame->get_cell(p);
    tile->type = MONSTER;
    tile->objectIndex = eCreatureOgreMage;
    Era::beginCommanders();
    b.numArmies[1] += Era::putCommander(b,1,1,false);
    army& caster = b.Armies[1][1];
    check(b.numArmies[1] == 2 && Era::commanderSpell(caster) == eSpellPrayer &&
          caster.sMonInfo.m_numSpells == 3, "the enhanced Commander arrives with three Prayer charges");
    if (b.numArmies[1] == 2) {
        Era::guardBattle(b,p);
        Era::guardsPlaced(b);
        check(!caster.sMonInfo.m_numSpells && Era::commanderSpell(caster) < 0 &&
              caster.get_dragon_spell() == eSpellPrayer && !ogre.sMonInfo.m_numSpells,
              "No Buff Casts blocks every Prayer and Bloodlust charge but preserves the Commander's spell");
        Era::commanderRound(caster);
        check(!caster.sMonInfo.m_numSpells, "a new round does not restore the blocked casts");

        caster.sMonInfo.m_numSpells = ogre.sMonInfo.m_numSpells = 3;
        Era::commanderSpellChange(caster,eSpellShield);
        Era::store(Era::ChallengeChoice,1,1);
        Era::guardBattle(b,p);
        Era::guardsPlaced(b);
        check(caster.sMonInfo.m_numSpells == 3 && ogre.sMonInfo.m_numSpells == 3,
              "disabling suppression in the map preserves all Shield and Bloodlust charges");
        Era::store(Era::ChallengeChoice,1,1+2048);
        b.iPlayer[1] = guest->playerOwner;
        Era::guardBattle(b,p);
        Era::rivalsPlaced(b);
        check(!caster.sMonInfo.m_numSpells && !ogre.sMonInfo.m_numSpells,
              "a borrowed hero's temporary color does not exempt Shield or Bloodlust");
        Era::releaseLeader(guest);
        guest->playerOwner = 5;
        b.iPlayer[1] = 5;
        caster.sMonInfo.m_numSpells = ogre.sMonInfo.m_numSpells = 3;
        Era::guardBattle(b,p);
        Era::rivalsPlaced(b);
        check(caster.sMonInfo.m_numSpells == 3 && ogre.sMonInfo.m_numSpells == 3,
              "an ordinary computer opponent keeps all Shield and Bloodlust charges");
    } else {
        Era::releaseLeader(guest);
    }
    recordCommanders(b).settleCommanders();
}
