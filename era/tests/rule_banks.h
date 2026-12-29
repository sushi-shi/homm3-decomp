namespace RuleTests {

static void tables()
{
    if (!initialize_creature_bank_traits()) {
        check(false, "load bank tables without an archive callback");
        return;
    }
    const type_creature_bank_level& original = const_creature_bank_traits[const_naga_bank].m_levels[0];
    check(original.m_resources[SULFUR] == 8 && !original.m_resources[GEMS],
          "installing a rule leaves the ordinary Naga Bank's sulfur alone");
    const bool expanded = modFile("WoG", "hmm35wog.pac");
    for (int kind = const_creature_bank_types; kind < const_expanded_creature_bank_types; ++kind) {
        const type_creature_bank_traits& place = const_creature_bank_traits[kind];
        if (kind == 22 || kind == 23 || (!expanded && kind < const_wog_creature_bank_types)) {
            check(place.m_name.empty(), "reserved or unavailable bank has no definition");
            continue;
        }
        check(!place.m_name.empty(), "native bank name");
        int chance = 0;
        for (int i = 0; i < CREATURE_BANK_LEVEL_COUNT; ++i) {
            const type_creature_bank_level& level = place.m_levels[i];
            if (!level.m_chance)
                continue;
            chance += level.m_chance;
            bool valid = level.m_guards.HasCreatures() && (!level.m_rewardCreatures ||
                Era::unitAvailable(level.m_rewardCreature));
            for (int j = 0; j < armyGroup::ARMY_GROUP_SLOT_COUNT; ++j)
                if (level.m_guards.numTroops[j] && !Era::unitAvailable(level.m_guards.armies[j]))
                    valid = false;
            check(valid, "each reachable bank has real guards and an available prize");
        }
        check(chance == 100, "each bank has a complete encounter distribution");
    }
    if (expanded) {
        const type_creature_bank_level& grotto = const_creature_bank_traits[20].m_levels[0];
        check(grotto.m_guards.armies[0] == eCreatureHarpyHag && grotto.m_guards.armies[1] == eCreatureEvilEye &&
              grotto.m_resources[GOLD] >= 1000, "associate the Grotto sheet with its two guards");
    }
    const type_creature_bank_level& tower = const_creature_bank_traits[27].m_levels[3];
    check(tower.m_guards.armies[0] == eCreatureNone && tower.m_guards.armies[1] == eCreatureBlackDragon &&
          tower.m_guards.numTroops[1] == 1 && tower.m_resources[GOLD] == 3750,
          "Black Tower retains its sparse slot and prize");
    type_creature_bank placed;
    initialize_creature_bank(placed, 27);
    check(placed.guards.GetNumArmies() == 1 && placed.guards.numTroops[1] == 1 && placed.resources[GOLD] >= 2000,
          "the actual placed tower has one dragon and a reward");
}

} // namespace RuleTests
