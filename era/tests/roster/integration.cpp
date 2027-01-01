// Read the same pack through the native linker ABI and the game's /Gr host.
// Supply the roster/era.pack produced by check.py. No game files are needed.
#include "../../bridge.h"
#include "../../rule_api.h"
#include "era_schema.h"
#include "era_world.h"

#include <stdio.h>
#include <string.h>
#ifdef _MSC_VER
#include <windows.h>
#else
extern "C" int __cdecl EraOpenRulesV2(unsigned, unsigned, const char*, const char*, unsigned,
                                      Era::Rules::Api*, Era::Error*);
#endif

using namespace Era;

#define CHECK(test) do { \
    if (!(test)) { \
        fprintf(stderr, "Failed at line %d: %s\n", __LINE__, #test); \
        return false; \
    } \
} while (0)

// The game delivers an arrival. Its Luau handler must pass all three
// handles back through the command interface, in the correct order.
static int orders;
static int __cdecl acceptOrder(World::Call* call)
{
    if (call->op != World::ObjectMarchTo || call->preview || strcmp(call->feature, "waterways") ||
        call->id != 332 || call->argc != 2 || call->args[0] != 333 || call->args[1] != 2)
        return World::Fault;
    ++orders;
    return World::Done;
}

static bool verify(Rules::OpenRules open, const char* path)
{
    const char profile[] = "marsh_scouts\nwaterways\n";
    Rules::Api selected, empty;
    Error error;
    CHECK(!open(schemaId, sizeof(selected) - 1, path, "", 0, &selected, &error));
    CHECK(!open(schemaId + 1, sizeof(selected), path, "", 0, &selected, &error));
    if (!open(schemaId, sizeof(selected), path, profile, sizeof(profile) - 1, &selected, &error)) {
        fprintf(stderr, "%s\n", error.text);
        return false;
    }

    const NativeGame& game = *selected.game;
    void* session = selected.session;
    const int scout = creatureCapacity - 1;
    const UnitRow* row = game.unit(session, scout);
    CHECK(row && !strcmp(row->key, "marshScout") && !strcmp(row->plural, "Marsh Scouts"));
    CHECK(row->faction == -1 && row->tier == 2 && row->health == 14 && row->cost[6] == 130);
    CHECK(!strcmp(row->adventure, "avwpike.def") && row->flightPixels == 115);
    CHECK(!game.unit(session, scout - 1) && !game.unit(session, -1) && !game.unit(session, creatureCapacity));
    const UnitAppearance* art = game.appearance(session, 1);
    CHECK(art && !strcmp(art->smallPortrait, "watchs.pcx") && !game.appearance(session, 0));
    const WanderingPool* pool = game.wanderers(session);
    CHECK(pool && !pool->replace && pool->count == 1 && pool->units[0] == scout && pool->generate[0]);

    const TownPanorama* town = game.townScreen(session, 8);
    CHECK(town && town->count == 1 && !strcmp(town->background, "tbelback.pcx"));
    CHECK(town->layers[0].building == 10 && town->layers[0].x == 40 && town->layers[0].y == 100);
    CHECK(!strcmp(town->layers[0].hotspot, "tzelhall.pcx") && !game.townScreen(session, 0));
    const SiteShape* bank = game.bankSite(session, 0);
    CHECK(bank && bank->id == 32 && !bank->weight && !game.bankSite(session, 1));
    CHECK(bank->width == 2 && bank->height == 2 && !strcmp(bank->cells[1], "@#"));
    const Landmark* post = game.landmark(session, 0);
    CHECK(post && post->site.id == 67 && !strcmp(post->name, "River Post") && !game.landmark(session, 1));
    CHECK(post->site.value == 300 && post->site.weight == 200);
    CHECK(post->site.mapLimit == 8 && post->site.zoneLimit == 2);

    game.attach(session, NULL, NULL, NULL, acceptOrder);
    CHECK(game.handles(session, onBandArrived));
    BandArrived arrival = {332, 333, 2};
    BandArrivedResult reply;
    if (!game.action(session, onBandArrived, 0, &arrival, sizeof(arrival), &reply, sizeof(reply), &error)) {
        fprintf(stderr, "BandArrived failed: %s\n", error.text);
        return false;
    }
    CHECK(orders == 1);

    // Menu and scenario sessions can overlap. A disabled owner leaves
    // an empty slot and must never leak its rows into another selection.
    CHECK(open(schemaId, sizeof(empty), path, "", 0, &empty, &error));
    void* other = empty.session;
    CHECK(!empty.game->handles(other, onBandArrived));
    CHECK(!empty.game->unit(other, scout) && !empty.game->appearance(other, 1));
    CHECK(!empty.game->wanderers(other) && !empty.game->townScreen(other, 8));
    CHECK(!empty.game->bankSite(other, 0) && !empty.game->landmark(other, 0));
    unsigned a[2], b[2];
    selected.mark(session, a);
    empty.mark(other, b);
    CHECK(a[0] != b[0] || a[1] != b[1]);
    empty.close(other);
    CHECK(game.unit(session, scout) == row && !strcmp(row->name, "Marsh Scout"));
    selected.close(session);
    return true;
}

int __cdecl main(int argc, char** argv)
{
    if (argc != 2) {
        fprintf(stderr, "Usage: EraIntegration roster/era.pack\n");
        return 2;
    }
#ifdef _MSC_VER
    HMODULE library = LoadLibraryA("EraLuau.dll");
    Rules::OpenRules open = library ? reinterpret_cast<Rules::OpenRules>(GetProcAddress(library, "EraOpenRulesV2")) : NULL;
    if (!open) {
        fprintf(stderr, "Cannot load EraOpenRulesV2 from EraLuau.dll\n");
        return 1;
    }
#else
    Rules::OpenRules open = EraOpenRulesV2;
#endif
    if (!verify(open, argv[1]))
        return 1;
    puts("Verified the roster, appearance, pool, town, bank, landmark and march across two sessions.");
    return 0;
}
