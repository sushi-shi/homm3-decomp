// WoG 195 on a real surface. The model below follows the functions FU671 to
// FU676 of the original script 78 with its own map of plain numbers, draws
// from the same seed and must end with the same objects and the same next
// random number.
//
// Sources stand six columns and four rows apart. W are optional rocks behind
// the entrance E, J one optional rock beside it. C is the corner of the
// largest replacement.
//
//     . . W W W .
//     . J . E . .
//     . . . . . C
struct ConversionModel {
    enum { Columns = 6, Rows = 9, Count = Columns * Rows };
    struct Place { int kind, subtype, x, y, shift, ground, id; bool wall, side; };
    Place at[Count];
    std::set<int> blocked, replacements;

    static int key(int x, int y) { return y * 256 + x; }

    void put(Place& p, const Era::ConversionSite& site)
    {
        // These two templates are entered at their corner.
        bool corner = site.object == CREATURE_GENERATOR_1 && (site.subtype == 62 || site.subtype == 95);
        // The Messenger dwelling starts with Fire Messengers (_B1.cpp:1741).
        // CorrectDwellings draws another type only when a new day begins.
        Random(0, 255);
        if (site.object == CREATURE_BANK) {
            type_creature_bank bank;
            initialize_creature_bank(bank, type_creature_bank_type(site.subtype));
        } else if (site.object == WINDMILL) {
            Random(0, 5);
            Random(0, 3);
        } else if (site.object == CAMPFIRE)
            Random(0, 5);
        else if (site.object == WITCH_HUT)
            Random(0, 26);
        p.id = Count + replacements.size() + blocked.size();
        replacements.insert(p.id);
        p.kind = site.object;
        p.subtype = site.subtype;
        p.shift = corner ? 1 : 0;
    }

    void one(Place& p, int source, int chance, const Era::ConversionPassResult& pass, int count)
    {
        int extra = Random(0, 3);
        int roll = Random(0, 99);
        if (extra == 3)
            roll = Random(0, 99);
        if (roll >= chance)
            return;
        const Era::ConversionSite& site = pass.sites[Random(0, count - 1)];
        if ((site.terrain != -1 && site.terrain != p.ground) || (source == 25 && p.ground == 8) ||
            (source == 82 && p.ground != 8) || (site.wall == 1 && !p.wall) || (site.wall == 2 && !p.side))
            return;
        put(p, site);
        // Fill the ground of the old Utopia.
        static const int dreams[5][2] = {{-4,-1}, {-3,-1}, {-2,-2}, {0,-2}, {1,-2}};
        static const int academy[5][2] = {{-4,-1}, {-2,0}, {-2,-2}, {0,-2}, {1,-2}};
        if (site.footprint >= 4)
            for (int i = 0; i < 5; ++i) {
                const int* gap = site.footprint == 4 ? dreams[i] : academy[i];
                int x = p.x + gap[0], y = p.y + gap[1];
                Random(0, 1);
                if (x >= 0 && y >= 0 && blocked.insert(key(x, y)).second)
                    Random(0, 255);
            }
    }

    // Scripts 49 (line 41) and 47 (line 58) fill each new chest. No map here
    // has mines, so the second one does not draw a deed.
    static void fillChest(int subtype)
    {
        if (subtype == 1) {
            Random(0, 2), Random(0, 99), Random(0, 3), Random(0, 99), Random(0, 3), Random(0, 3);
            gpGame->GetRandomArtifactId(ArtifactClassTreasure);
            gpGame->GetRandomArtifactId(ArtifactClassMinor);
            return;
        }
        Random(0, 4), Random(0, 9);
        for (int level = 0; level < 5; ++level)
            for (int spell = 0; spell < 70; ++spell)
                Random(spell, 69);
        Random(0, 6), Random(0, 27), Random(0, 27);
    }

    void run()
    {
        Era::ConversionPass e = {0, Era::commandersEnabled()};
        for (;; ++e.step) {
            Era::ConversionPassResult pass = {0};
            Era::emit(e, pass);
            if (!pass.run)
                break;
            int count = 0;
            while (count < 16 && pass.sites[count].object)
                ++count;
            for (int s = 0; s < 8 && pass.sources[s].object; ++s) {
                int kind = pass.sources[s].object, subtype = pass.sources[s].subtype;
                std::vector<int> found;
                for (int i = 0; i < Count; ++i)
                    if (at[i].kind == kind && (subtype < 0 || at[i].subtype == subtype))
                        found.push_back(i);
                for (int n = found.size(); n-- > 1;)
                    one(at[found[n]], kind, pass.sources[s].chance, pass, count);
            }
            if (pass.seedChests)
                for (int wanted = 1; wanted <= 5; wanted += 4)
                    for (int i = Count; i-- > 0;)
                        if (at[i].kind == TREASURE_CHEST && at[i].subtype == wanted)
                            fillChest(wanted);
        }
        // Artifact quotas start with five draws, and every bank rolls for a banner.
        Random(0, 5), Random(0, 5), Random(0, 7), Random(0, 9), Random(0, 3);
        for (int i = 0; i < Count; ++i)
            if (at[i].kind == 16 || at[i].kind == 25 || at[i].kind == 84)
                Random(0, 1);
    }
};

class ConversionMap {
public:
    ConversionMap() : m_blank("site", RType_advobj, 32, 32), m_game(gpGame), m_extra(mapExtra),
                      m_width(MAP_WIDTH), m_height(MAP_HEIGHT), m_manager(gpAdvManager)
    {
        mapExtra = NULL;
        gpGame = new game;
        loadEmptySurface();
        gpAdvManager = new advManager;
        memset(gpGame->m_ssDisabled, false, sizeof(gpGame->m_ssDisabled));
        Era::ConversionPass e = {0, 1};
        for (;; ++e.step) {
            Era::ConversionPassResult pass = {0};
            Era::emit(e, pass);
            if (!pass.run)
                break;
            int i;
            for (i = 0; i < 16 && pass.sites[i].object; ++i) {
                const Era::ConversionSite& s = pass.sites[i];
                bool corner = s.object == CREATURE_GENERATOR_1 && (s.subtype == 62 || s.subtype == 95);
                add(s.object, s.subtype, corner ? 0 : s.dx, s.dy);
            }
            for (i = 0; i < 8 && pass.sources[i].object; ++i)
                sources.push_back(pass.sources[i].object * 256 + __max(pass.sources[i].subtype, 0));
        }
        // Windmills and witch huts are sources and replacements.
        for (int j = 0; j < sources.size(); ++j)
            add(sources[j] / 256, sources[j] % 256, 0, 0);
        add(130, 0, 0, 0);
        add(153, 0, 0, 0);
        add(134, 0, 0, 0);
        gpGame->worldMap.set_base_type_ids();
    }

    ~ConversionMap()
    {
        delete gpAdvManager;
        gpAdvManager = m_manager;
        gpGame->worldMap.Sprites.clear();
        delete gpGame;
        delete[] mapExtra;
        mapExtra = m_extra;
        gpGame = m_game;
        MAP_WIDTH = m_width;
        MAP_HEIGHT = m_height;
    }

    // A one-square object whose entrance lies left and up from its corner.
    void add(int kind, int subtype, int left, int up)
    {
        NewfullMap& map = gpGame->worldMap;
        if (!m_known.insert(kind * 256 + subtype).second)
            return;
        CObjectType shape;
        shape.Type = TAdventureObjectType(kind);
        shape.Extra = subtype;
        shape.ImageName = "site";
        shape.Width = left + 1;
        shape.Height = up + 1;
        shape.IsUnderlay = false;
        shape.m_mapTypeId = short(map.ObjectTypes.size());
        shape.m_recommendedTerrainMask.set();
        unsigned square = CObjectType::_getBitPos(left, up);
        shape.PlacementMask.set(square);
        shape.PassableMask.set();
        shape.PassableMask.reset(square);
        if (kind != 130 && kind != 153 && kind != 134)
            shape.TriggerMask.set(square);
        map.m_objectTypeTemplates[kind].push_back(shape);
        map.ObjectTypes.push_back(shape);
        map.Sprites.push_back(&m_blank);
    }

    void clear(int ground)
    {
        gpGame->clear_event_records();
        gpGame->worldMap.Objects.clear();
        gpGame->generatorPool.clear();
        gpGame->creature_banks.clear();
        for (int y = 0; y < MAP_HEIGHT; ++y)
            for (int x = 0; x < MAP_WIDTH; ++x) {
                NewmapCell* c = gpGame->worldMap.cell(x, y, 0);
                *c = NewmapCell();
                c->GroundSet = TTerrainType(ground);
                gpGame->worldMap.CalculateCellExtra(*c, false);
            }
    }

    // Put the entrance of an object here.
    static void place(int kind, int subtype, int x, int y)
    {
        type_point corner(x, y, 0), gate = Era::siteEntrance(corner, kind, subtype, -1);
        ExtraInfoUnion data;
        data.extraInfo = 0;
        if (kind == CREATURE_BANK || kind == DRAGON_CITY || kind == SEPULCHER) {
            data.creature_bank_info.index = gpGame->creature_banks.size();
            gpGame->creature_banks.push_back(type_creature_bank());
        }
        gpGame->InsertObject(2 * x - gate.x, 2 * y - gate.y, 0, TAdventureObjectType(kind), subtype, data.extraInfo);
    }

    std::vector<int> sources;

private:
    std::set<int> m_known;
    CSprite m_blank;
    game* m_game;
    unsigned short* m_extra;
    int m_width, m_height;
    advManager* m_manager;
};

// Good ground everywhere, no Sphinxes. What 10,000 objects of a kind
// turn into, not counting the first one on the map. From the tables of the
// original script, wogify.py computes them again.
struct ConversionShare { int kind, subtype, landmark, dwelling, bank, other; };
static const ConversionShare conversionShares[] = {
    {14, 0, 667, 5467, 1333, 667},
    {16, 0, 583, 3667, 1167, 583},
    {16, 1, 4444, 1778, 889, 889},
    {16, 2, 2000, 4200, 1000, 1000},
    {16, 3, 2000, 4200, 1000, 1000},
    {16, 4, 583, 3667, 1167, 583},
    {16, 5, 583, 3667, 1167, 583},
    {16, 6, 0, 0, 0, 8000},
    {23, 0, 714, 1821, 357, 357},
    {25, 0, 4000, 0, 0, 0},
    {28, 0, 625, 4500, 1250, 625},
    {38, 0, 5000, 0, 0, 0},
    {55, 0, 4444, 1778, 889, 889},
    {64, 0, 2143, 4464, 1071, 1071},
    {78, 0, 0, 1000, 0, 0},
    {79, 1, 0, 0, 0, 1000},
    {79, 3, 0, 0, 0, 1000},
    {79, 4, 0, 0, 0, 1000},
    {79, 5, 0, 0, 0, 1000},
    {82, 0, 0, 0, 2000, 0},
    {84, 0, 4444, 1778, 889, 889},
    {88, 0, 5333, 0, 0, 0},
    {89, 0, 4000, 0, 0, 0},
    {90, 0, 4000, 0, 0, 0},
    {93, 0, 0, 0, 0, 2800},
    {96, 0, 625, 2500, 1250, 625},
    {97, 0, 0, 3000, 0, 0},
    {100, 0, 1778, 0, 0, 0},
    {101, 0, 0, 0, 0, 5000},
    {106, 0, 625, 2500, 1250, 625},
    {107, 0, 6000, 0, 0, 0},
    {112, 0, 889, 0, 0, 0},
    {113, 0, 1333, 0, 0, 0},
};

static void checkShares(std::map<int,int>& total, std::map<int,int>& seen)
{
    bool ok = true;
    for (int i = 0; i < sizeof(conversionShares) / sizeof(*conversionShares); ++i) {
        const ConversionShare& row = conversionShares[i];
        const int share[4] = {row.landmark, row.dwelling, row.bank, row.other};
        int source = row.kind * 256 + row.subtype;
        double n = total[source];
        for (int group = 0; group < 4; ++group) {
            double p = share[group] / 10000.0;
            double off = seen[source * 4 + group] - n * p;
            // Five standard deviations. The seeds are fixed.
            if (n < 500 || off * off > 25 * n * p * (1 - p) + 1) {
                printf("WoGification of %d/%d: group %d has %d of %d, expected %d per 10000\n",
                       row.kind, row.subtype, group, seen[source * 4 + group], total[source], share[group]);
                ok = false;
            }
        }
    }
    check(ok, "every kind of object turns into landmarks, dwellings and banks as often as in the original");
}

static void checkConversionModel()
{
    ConversionMap map;
    NewfullMap& world = gpGame->worldMap;
    std::map<int,int> total, seen;
    int messengers = 0, fire = 0;
    bool ok = true;
    for (int seed = 0; ok && seed < 2000; ++seed) {
        ConversionModel model;
        SRand(195000 + seed);
        map.clear(eTerrainGrass);
        // Most maps have good ground for every replacement.
        bool good = seed >= 300;
        int i;
        for (i = 0; i < ConversionModel::Count; ++i) {
            ConversionModel::Place& p = model.at[i];
            int source = map.sources[Random(0, map.sources.size() - 1)];
            static const int grounds[] = {0, 1, 2, 3, 3, 5, 6, 6, 8, 8};
            p.id = i;
            p.kind = source / 256;
            p.subtype = source % 256;
            p.x = 3 + i % ConversionModel::Columns * 6;
            p.y = 1 + i / ConversionModel::Columns * 4;
            p.shift = 0;
            p.ground = good ? (p.kind == SEA_CHEST ? 8 : 2) : grounds[Random(0, 9)];
            p.wall = good || Random(0, 1);
            p.side = good || Random(0, 1);
            int x;
            for (int y = p.y - 1; y <= p.y + 1; ++y)
                for (x = p.x - 1; x <= p.x + 2; ++x)
                    world.cell(x, y, 0)->GroundSet = TTerrainType(p.ground);
            map.place(p.kind, p.subtype, p.x, p.y);
        }
        for (i = 0; i < ConversionModel::Count; ++i) {
            ConversionModel::Place& p = model.at[i];
            // Water never counts as a wall.
            if (p.wall)
                for (int x = p.x - 1; x <= p.x + 1; ++x) {
                    map.place(134, 0, x, p.y - 1);
                    model.blocked.insert(model.key(x, p.y - 1));
                }
            if (p.side) {
                map.place(134, 0, p.x - 2, p.y);
                model.blocked.insert(model.key(p.x - 2, p.y));
            }
            if (p.ground == 8)
                p.wall = false;
        }
        std::vector<int> before;
        for (i = 0; i < ConversionModel::Count; ++i)
            before.push_back(model.at[i].kind * 256 + model.at[i].subtype);
        SRand(195 + seed);
        bool artifacts[kNumArtifacts];
        memcpy(artifacts, gpGame->artifactAllocInfo, sizeof(artifacts));
        model.run();
        int next = Random(0, 32767);
        memcpy(gpGame->artifactAllocInfo, artifacts, sizeof(artifacts));
        SRand(195 + seed);
        i32 moves = gpGame->recordedEventCount();
        Era::convertWorld(false);
        ok = Random(0, 32767) == next;
        check(gpGame->recordedEventCount() - moves == model.replacements.size(),
              "each replacement records one erasure for the other players' replay");
        if (!ok)
            printf("WoGification seed %d: the next random number differs\n", seed);
        for (i = 0; i < gpGame->generatorPool.size(); ++i) {
            const generator& home = gpGame->generatorPool[i];
            if (home.genType == 93) {
                ++messengers;
                fire += home.type[0] == eCreatureFireMessenger;
            }
        }
        std::set<int> met;
        for (i = 0; i < ConversionModel::Count; ++i) {
            const ConversionModel::Place& p = model.at[i];
            const NewmapCell* c = world.cell(p.x + p.shift, p.y, 0);
            if (!c->is_trigger || c->type != p.kind || c->objectIndex != p.subtype || c->object_type_index != p.id) {
                printf("WoGification seed %d, object %d (%d/%d): expected %d/%d, got %d/%d\n", seed, i,
                       before[i] / 256, before[i] % 256, p.kind, p.subtype, c->type, c->objectIndex);
                ok = false;
            }
            // The first object of a kind never changes.
            if (good && !met.insert(before[i]).second) {
                ++total[before[i]];
                if (c->type * 256 + c->objectIndex != before[i])
                    ++seen[before[i] * 4 + (c->type == PYRAMID ? 0 : c->type == CREATURE_GENERATOR_1 ? 1 :
                                            c->type == CREATURE_BANK ? 2 : 3)];
            }
        }
        if (world.Objects.size() != ConversionModel::Count + model.replacements.size() + model.blocked.size()) {
            printf("WoGification seed %d: expected %d replacements, logs and rocks, got %d\n", seed,
                   model.replacements.size() + model.blocked.size(), world.Objects.size() - ConversionModel::Count);
            ok = false;
        }
        for (i = ConversionModel::Count; i < world.Objects.size(); ++i) {
            if (model.replacements.count(i))
                continue;
            const CObject& o = world.Objects[i];
            if (model.blocked.find(model.key(o.x, o.y)) == model.blocked.end()) {
                printf("WoGification seed %d: unexpected object at %d,%d\n", seed, o.x, o.y);
                ok = false;
            }
        }
    }
    check(ok, "WoGification repeats the draws, tables and ground rules of the original");
    check(messengers > 0 && fire == messengers, "all Messenger dwellings begin with Fire Messengers");
    checkShares(total, seen);
}

// The way of a ship to a Sea Chest E. Rocks close the squares with a #.
static void checkBottles()
{
    static const struct { const char* around; bool fits; } cases[] = {
        //  above  sides
        {"...  .  .", true},    // open water
        {"###  .  .", true},    // no way from above
        {"#.#  #  .", true},    // down on the right
        {"#.#  .  #", true},
        {"#.#  #  #", false},   // only from above
        {".##  .  #", true},
        {".##  #  .", false},   // the open side does not meet the row above
        {"##.  .  #", false},
        {"##.  #  .", true},
    };
    static const int squares[5][3] = {{0, -1, -1}, {1, 0, -1}, {2, 1, -1}, {5, -1, 0}, {8, 1, 0}};
    ConversionMap map;
    for (int i = 0; i < sizeof(cases) / sizeof(*cases); ++i) {
        map.clear(eTerrainWater);
        // The first chest stays, the second one is the one to look at.
        map.place(SEA_CHEST, 0, 3, 1);
        map.place(SEA_CHEST, 0, 11, 9);
        for (int j = 0; j < 5; ++j)
            if (cases[i].around[squares[j][0]] == '#')
                map.place(134, 0, 11 + squares[j][1], 9 + squares[j][2]);
        const NewmapCell* c = gpGame->worldMap.cell(11, 9, 0);
        SRand(195);
        for (int round = 0; round < 60 && c->type == SEA_CHEST; ++round)
            Era::convertWorld(false);
        bool fits = c->type == CREATURE_BANK && c->objectIndex == 19;
        if (fits)
            check(c->extraInfo == 0xfc00001fUL && gpGame->creature_banks.size() == 1,
                  "the first Lost Bottle keeps the spare bits of a script-placed bank");
        if (fits != cases[i].fits)
            printf("Sea Chest with %s became %d/%d\n", cases[i].around, c->type, c->objectIndex);
        check(fits == cases[i].fits && gpGame->worldMap.cell(3, 1, 0)->type == SEA_CHEST,
              "a Lost Bottle needs a way from the side or below");
    }
    // On a random map the generator has placed such objects (78 wog - wogify.erm:607).
    map.clear(eTerrainWater);
    map.place(SEA_CHEST, 0, 3, 1);
    map.place(SEA_CHEST, 0, 11, 9);
    char path[sizeof(gpGame->sSetup.m_path)];
    memcpy(path, gpGame->sSetup.m_path, sizeof(path));
    strcpy(gpGame->sSetup.m_path, "random_maps");
    SRand(195);
    for (int turn = 0; turn < 60; ++turn)
        Era::convertWorld(false);
    check(gpGame->worldMap.cell(11, 9, 0)->type == SEA_CHEST, "the Sea Chests of a random map stay");

    // The generator already placed the new objects on a random map.
    map.clear(eTerrainGrass);
    map.place(RALLY_FLAG, 0, 3, 1);
    map.place(TEMPLE, 0, 11, 1);
    map.place(RALLY_FLAG, 0, 3, 9);
    map.place(TEMPLE, 0, 11, 9);
    SRand(76);
    for (int attempt = 0; attempt < 20; ++attempt)
        Era::convertWorld(false);
    memcpy(gpGame->sSetup.m_path, path, sizeof(path));
    check(gpGame->worldMap.cell(3, 1, 0)->type == RALLY_FLAG && gpGame->worldMap.cell(11, 1, 0)->type == TEMPLE &&
          gpGame->worldMap.cell(3, 9, 0)->type == RALLY_FLAG && gpGame->worldMap.cell(11, 9, 0)->type == TEMPLE,
          "random maps keep all Rally Flags and Temples without another Sanctuary pass");
}

// Archangels A, the same with a map maker's text c, and spell scrolls S.
//
//     A . c . S . S . S
static void checkWorldThings()
{
    ConversionMap map;
    map.add(MONSTER, eCreatureArchangel, 0, 0);
    map.add(MONSTER, eCreatureSupremeArchangel, 0, 0);
    map.add(SPELL_SCROLL, 0, 0, 0);
    map.add(TREASURE_CHEST, 0, 0, 0);
    map.add(RESOURCE, GOLD, 0, 0);
    gpGame->worldMap.set_base_type_ids();
    NewfullMap& world = gpGame->worldMap;
    map.clear(eTerrainGrass);
    world.CustomTreasureList.resize(3);
    world.CustomTreasureList[0].Message = "Do not touch";
    world.CustomTreasureList[1].HasCustomGuardians = true;
    world.CustomTreasureList[1].Guardians.Initialize();
    world.CustomTreasureList[1].Guardians.Add(eCreaturePikeman,3,0);
    const int spells[] = {eSpellCure, eSpellLightningBolt, eSpellFlight, eSpellEarthquake, 255};
    u32 setup[5];
    for (int j = 0; j < 5; ++j) {
        map.place(SPELL_SCROLL, 0, 2+j*2, 5);
        NewmapCell& c = *world.cell(2+j*2,5,0);
        c.extraInfo = spells[j];
        if (j < 3) {
            c.custom_spell_scroll_info.custom = 1;
            c.custom_spell_scroll_info.index = j;
        }
        setup[j] = c.extraInfo;
    }
    Era::convertWorld(false);
    for (int k = 0; k < 5; ++k) {
        const NewmapCell& c = *world.cell(2+k*2,5,0);
        check(c.type == SPELL_SCROLL && c.extraInfo == setup[k],
              "guarded, scripted, high-level and unknown spell scrolls retain their original setup");
    }
    world.CustomTreasureList.clear();
    world.CustomTreasureList.push_back(TreasureData());
    int elite = 0, chests[5] = {0}, gold[11] = {0};
    bool ok = true;
    const int seeds = 400;
    for (int seed = 0; seed < seeds; ++seed) {
        map.clear(eTerrainGrass);
        SRand(seed);
        int i;
        for (i = 0; i < 5; ++i) {
            map.place(i < 2 ? MONSTER : SPELL_SCROLL, i < 2 ? eCreatureArchangel : 0, 2 + i * 2, 5);
            NewmapCell* c = gpGame->worldMap.cell(2 + i * 2, 5, 0);
            if (i < 2) {
                c->monster_info.qty = 101;
                c->monster_info.disposition = 4;
                c->monster_info.custom = i;
            } else {
                c->extraInfo = i == 2 ? eSpellMagicBolt : eSpellLightningBolt;
                if (i == 4)
                    c->custom_spell_scroll_info.custom = 1; // Empty setup zero.
            }
        }
        Era::convertWorld(false);
        for (i = 0; i < 5; ++i) {
            const NewmapCell* c = gpGame->worldMap.cell(2 + i * 2, 5, 0);
            bool same;
            if (i < 2) {
                bool grown = c->objectIndex == eCreatureSupremeArchangel;
                same = c->type == MONSTER && (grown ? !i : c->objectIndex == eCreatureArchangel) &&
                    c->monster_info.qty == (grown ? 50 : 101) && c->monster_info.disposition == (grown ? 10 : 4);
                elite += grown;
            } else if (c->type == TREASURE_CHEST) {
                int size = c->treasure_info.is_artifact ? 0 : c->treasure_info.gold_amount;
                same = c->objectIndex == 0 && size < 5 && size != 1;
                ++chests[size % 5];
            } else {
                // UN:I gives a pile a setup of its own (0x7133E2).
                const int size = c->custom_resource_info.qty;
                same = c->type == RESOURCE && c->objectIndex == GOLD && c->IsCustomized() && size >= 5 && size <= 10;
                ++gold[size % 11];
            }
            ok = ok && same && c->is_trigger;
        }
    }
    check(ok, "only ordinary Archangels turn into half as many Supreme Archangels, and each unguarded low-level scroll goes");
    check(elite > seeds * 2 / 5 && elite < seeds * 3 / 5, "half of the Archangels are replaced");
    // 50% gold in six sizes, and 16%, 16%, 15.5% and 2.5% chests
    for (int size = 5; size <= 10; ++size)
        ok = ok && gold[size] > seeds * 3 / 24 && gold[size] < seeds * 9 / 24;
    ok = ok && chests[0] > seeds * 3 / 100 && chests[0] < seeds * 13 / 100;
    for (int level = 2; level <= 4; ++level)
        ok = ok && chests[level] > seeds * 9 / 25 && chests[level] < seeds * 15 / 25;
    if (!ok)
        printf("chests %d %d %d %d, gold %d %d %d %d %d %d\n", chests[0], chests[2], chests[3], chests[4],
               gold[5], gold[6], gold[7], gold[8], gold[9], gold[10]);
    check(ok, "scrolls become gold or chests with the odds of the original");
}

static void checkWogify()
{
    checkConversionModel();
    checkBottles();
}
