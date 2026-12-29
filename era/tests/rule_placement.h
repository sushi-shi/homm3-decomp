namespace RuleTests {

static void scatter()
{
    NewfullMap& map = gpGame->worldMap;
    if (!modFile("WoG","hmm35wog.pac")) {
        check(!Era::hasTemplate(PYRAMID, 57), "no cave without its map data");
        return;
    }
    const int kind[] = { PYRAMID, PYRAMID, MYSTICAL_GARDEN, CREATURE_BANK, SEPULCHER };
    const int id[] = { 52, 57, 0, 1, 0 };
    int j;
    for (j = 0; j < 5; ++j) {
        if (!Era::hasTemplate(kind[j], id[j])) {
            check(false, "real site template missing");
            return;
        }
        CObjectType* shape = map.get_type(TAdventureObjectType(kind[j]), id[j]);
        check(shape->TriggerMask.count() == 1, "loaded object has one visit square");
    }
    for (j = 0; j < 3; ++j)
        for (int x = 0; x < 4; ++x) {
            type_point gate(6 + x * 7, 8 + j * 8, 0);
            type_point here = Era::siteEntrance(gate, kind[j+2], id[j+2], -1);
            gpGame->InsertObject(2 * gate.x - here.x, 2 * gate.y - here.y, 0,
                                 TAdventureObjectType(kind[j+2]), id[j+2], 0);
            check(gpGame->get_cell(gate)->type == kind[j+2], "visit square of a real map template");
        }
    std::string blocks;
    for (int y = 0; y < MAP_HEIGHT; ++y)
        for (int x = 0; x < MAP_WIDTH; ++x)
            blocks += map.cell(x, y, 0)->IsBlocked ? '#' : '.';
    strcpy(gpGame->sSetup.m_path, "maps");
    const int seed = lastSeed();
    Era::Rules::scatterSites();
    check(lastSeed() == seed && map.Objects.size() == 12 && map.cell(27,8,0)->type == MYSTICAL_GARDEN,
          "authored maps consume no draw or site");
    // The shipped sites belong to the normal map conversion pass.
    // Only independent site definitions opt into scatter explicitly.
    strcpy(gpGame->sSetup.m_path, "random_maps");
    Era::convertWorld(false);
    int caves = 0, workshops = 0, stayed[3] = {0};
    for (j = 0; j < 3; ++j)
        for (int i = 0; i < 4; ++i) {
            NewmapCell& c = *map.cell(6 + i * 7, 8 + j * 8, 0);
            check(c.is_trigger, "the visit square stayed put");
            caves += c.type == PYRAMID && c.objectIndex == 57;
            workshops += c.type == PYRAMID && c.objectIndex == 52;
            stayed[j] += c.type == kind[j+2];
        }
    check(caves && workshops && stayed[0] && stayed[1] && stayed[2],
          "both extensions coexist with the original objects on a random map");
    std::string after;
    for (int row = 0; row < MAP_HEIGHT; ++row)
        for (int col = 0; col < MAP_WIDTH; ++col)
            after += map.cell(col, row, 0)->IsBlocked ? '#' : '.';
    check(after == blocks, "placement preserves every walkable square");
}
}
