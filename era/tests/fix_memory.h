// Native action storage. Use two listeners on the same event to exercise the
// host boundary independently of a particular rule's gameplay decisions.
#include "abstractfile.h"
#include "module_memory.h"
#include "state.h"

namespace FixMemory {
using namespace Era;

static bool listener(const char* name, Listener& who, Event event = onScenario)
{
    if (firstListener(event, who))
        do {
            if (!strcmp(who.module, name))
                return true;
        } while (nextListener(who));
    return false;
}

static void expect(const Listener& who, const char* reason)
{
    Headless::expectedReport = std::string(who.module) + " onScenario: " + reason;
}

static bool refused(bool success)
{
    const bool reported = Headless::expectedReport.empty();
    Headless::expectedReport = "";
    return !success && reported;
}

static bool put(const Listener& who, const MemoryActor& actor, int cell, int value)
{
    int cells[16];
    MemoryEdit edits[16] = {{0}};
    PendingMemory change;
    edits[cell].write = true;
    edits[cell].value = value;
    if (!readMemory(who, actor, cells) || !prepareMemory(who, actor, cells, edits, change))
        return false;
    commitMemory(change);
    return true;
}

static bool has(const Listener& who, const MemoryActor& actor, int cell, int value)
{
    int cells[16];
    return readMemory(who, actor, cells) && cells[cell] == value;
}

// Independent byte stream of trailer words, including malformed inputs
// that the normal setters and save writer cannot produce.
class Trailer : public TAbstractFile {
    unsigned position;
public:
    std::string bytes;

    Trailer() : position(0) {}
    explicit Trailer(unsigned count) : position(0)
    {
        word(0x4c415245);
        word(1);
        word(count);
    }

    void word(unsigned n)
    {
        for (int i = 0; i < 4; ++i)
            bytes += char(n >> (8 * i));
    }

    void row(unsigned field, int slot, int actor, int cell, unsigned value)
    {
        word((field << 24) | (slot << 12) | (actor << 4) | cell);
        word(value);
    }

    void name(int slot, const std::string& id)
    {
        const int length = int(id.size());
        for (int i = 0; i < length; i += 4) {
            unsigned group = 0;
            for (int j = 0; j < 4 && i + j < length; ++j)
                group |= unsigned(id[i + j]) << (8 * j);
            row(227, slot, length, i / 4, group);
        }
    }

    unsigned read(void* data, unsigned size)
    {
        if (size > bytes.size() - position)
            size = unsigned(bytes.size() - position);
        if (size)
            memcpy(data, bytes.c_str() + position, size);
        position += size;
        return size;
    }

    unsigned write(const void* data, unsigned size)
    {
        bytes.append((const char*)data, size);
        return size;
    }
};

static void malformed(const Listener& who, const MemoryActor& map)
{
    Trailer missing(1);
    missing.row(227, 0, 5, 0, 0x64636261);
    check(!loadState(&missing), "a missing whole last name word cannot shorten an ID");
    Trailer gap(2);
    gap.row(227, 1, 5, 0, 0x64636261);
    gap.row(227, 1, 5, 2, 'z');
    check(!loadState(&gap), "module name words must be contiguous");
    Trailer mixed(2);
    mixed.row(227, 0, 5, 0, 0x64636261);
    mixed.row(227, 0, 6, 1, 0x6261);
    check(!loadState(&mixed), "one length for every word of a module name");
    Trailer extra(2);
    extra.name(3, "a");
    extra.row(227, 3, 1, 1, 'b');
    check(!loadState(&extra), "a stale extra word cannot follow a complete name");
    Trailer same(2);
    same.name(0, "name");
    same.name(1, "name");
    check(!loadState(&same), "two slots cannot own one name");
    Trailer conflict(2);
    conflict.name(0, "a");
    conflict.name(0, "ab");
    check(!loadState(&conflict), "one slot cannot have two lengths");
    Trailer padding(1);
    padding.row(227, 0, 1, 0, 0x6261);
    check(!loadState(&padding), "only unused bytes at the end of a word are zero");
    Trailer bad(1);
    bad.name(0, "A");
    check(!loadState(&bad), "module IDs keep their exact lowercase spelling");
    Trailer empty(1);
    empty.row(227, 0, 0, 0, 'a');
    check(!loadState(&empty), "a reserved slot needs a name");
    Trailer longName(1);
    longName.row(227, 0, 65, 0, 'a');
    check(!loadState(&longName), "reject a module ID beyond 64 bytes");
    Trailer orphan(1);
    orphan.row(228, 0, 0, 0, 1);
    check(!loadState(&orphan), "no module values without their directory");
    Trailer invalid(2);
    invalid.name(0, "abc");
    invalid.row(228, 0, 237, 0, 1);
    check(!loadState(&invalid), "actor 237 is reserved");
    Trailer absent(2);
    absent.name(0, "abc");
    absent.row(228, 0, 236, 0, 1);
    check(!loadState(&absent), "a town outside the loaded town pool cannot have module values");
    Trailer zero(2);
    zero.name(0, "abcd");
    zero.row(228, 0, 0, 0, 0);
    check(!loadState(&zero), "zero cells are absent from the trailer");
    Trailer duplicate(3);
    duplicate.name(0, "abcd");
    duplicate.row(228, 0, 9, 0, 3);
    duplicate.row(228, 0, 9, 0, 4);
    check(!loadState(&duplicate), "a cell cannot appear twice");
    Trailer shortRead(2);
    shortRead.name(0, "ab");
    shortRead.row(228, 0, 0, 1, 1);
    shortRead.bytes.resize(shortRead.bytes.size() - 1);
    check(!loadState(&shortRead), "reject a short final module value");
    Trailer tooMany(524289);
    check(!loadState(&tooMany), "reject an oversized directory before reading any words");
    Trailer earlier(1);
    earlier.name(0, "a");
    check(!loadState(&earlier, false), "a plain or pre-43 file cannot contain a module directory");
    check(has(who, map, 0, INT_MIN), "failed loads preserve live cells, actors and directory");
}

static void capacity(const Listener& a, const Listener& b)
{
    clearState();
    startMemory();
    const MemoryActor map = MemoryActor::forMap();
    check(put(a, map, 0, 0), "zero writes on a new map are free");
    Trailer blank;
    check(saveState(&blank) && blank.bytes.empty(), "reads and zero writes allocate no slots or trailer");
    const int room = 524288 - (int(strlen(a.module)) + 3) / 4 - 1;
    PendingMemory pending;
    int cells[16];
    MemoryEdit edits[16] = {{0}};
    edits[0].write = true;
    edits[0].value = INT_MIN;
    edits[1].value = 99;
    check(readMemory(a, map, cells) && prepareMemory(a, map, cells, edits, pending, room),
          "the last name and cell fit exactly after ordinary writes");
    expect(a, "module memory would exceed the saved game capacity");
    check(refused(prepareMemory(a, map, cells, edits, pending, room + 1)),
          "reject combined overflow before ordinary writes or a receipt");
    commitMemory(pending);
    check(saveState(&blank) && blank.bytes.empty(), "a rejected replacement also drops the earlier plan");
    edits[7].write = 2;
    expect(a, "invalid write flag at module memory cell 7");
    check(refused(prepareMemory(a, map, cells, edits, pending)), "bad write masks reject every edit");
    edits[7].write = 0;
    check(prepareMemory(a, map, cells, edits, pending) && has(a, map, 0, 0),
          "no publication before the native action succeeds");
    commitMemory(pending);
    check(has(a, map, 0, INT_MIN) && has(a, map, 1, 0), "INT_MIN survives and unmarked values have no effect");
    expect(a, "snapshot changed at module memory cell 0");
    check(refused(prepareMemory(a, map, cells, edits, pending)), "a stale snapshot cannot overwrite the cell");
    edits[0].value = 0;
    edits[1].write = true;
    check(readMemory(a, map, cells) && prepareMemory(a, map, cells, edits, pending, room),
          "a simultaneous clear and insert fits at capacity");
    commitMemory(pending);
    check(has(a, map, 0, 0) && has(a, map, 1, 99) && put(a, map, 1, 0),
          "sparse writes replace only selected cells");
    Trailer nameOnly, expected(4);
    expected.name(0, a.module);
    check(saveState(&nameOnly) && nameOnly.bytes == expected.bytes,
          "clearing the final cell reserves its exact name and slot");

    Trailer full(4095 + 4);
    for (int i = 0; i < 4095; ++i) {
        char id[5];
        sprintf(id, "%04d", i);
        full.name(i, id);
    }
    full.name(4095, a.module);
    check(loadState(&full), "a module can occupy the final slot");
    const MemoryActor fresh = MemoryActor::forMap();
    check(put(a, fresh, 0, INT_MAX) && put(b, fresh, 0, 0),
          "a full directory allows existing writes and absent zero writes");
    expect(b, "no free module memory slot");
    check(refused(put(b, fresh, 0, 1)) && has(a, fresh, 0, INT_MAX),
          "directory exhaustion preserves every other module");
}

static void actors(const Listener& a, const Listener& b)
{
    clearState();
    startMemory();
    gpGame->playerDead[0] = gpGame->playerDead[7] = 0;
    hero* first = gpGame->GetHero(THeroID(0));
    hero* last = gpGame->GetHero(THeroID(155));
    first->playerOwner = 0;
    last->playerOwner = 7;
    const MemoryActor map = MemoryActor::forMap();
    const MemoryActor player = MemoryActor::forPlayer(7);
    const MemoryActor firstHero = MemoryActor::forHero(0, 0);
    const MemoryActor lastHero = MemoryActor::forHero(155, 7);
    check(put(a, map, 0, INT_MIN) && has(b, map, 0, 0) && put(b, map, 0, 21) &&
          has(a, map, 0, INT_MIN) && has(b, map, 0, 21), "same actor and cell are private to each listener");
    Trailer saved, expected(10);
    expected.name(0, a.module);
    expected.name(1, b.module);
    expected.row(228, 0, 0, 0, 0x80000000u);
    expected.row(228, 1, 0, 0, 21);
    check(saveState(&saved) && saved.bytes == expected.bytes,
          "v43 writes exact little-endian IDs and values in unsigned key order");
    malformed(a, map);

    int cells[16];
    Listener other = a;
    strcpy(other.module, b.module);
    expect(other, "invalid module memory listener");
    check(refused(readMemory(other, map, cells)) && !cells[0], "a forged name cannot borrow another listener's slot");
    check(put(a, player, 0, 3) && put(a, firstHero, 0, 4) && put(a, lastHero, 0, 5) &&
          has(a, player, 0, 3) && has(a, firstHero, 0, 4) && has(a, lastHero, 0, 5) &&
          has(a, MemoryActor::forPlayer(0), 0, 0), "seat and hero boundaries never alias");
    check(!MemoryActor::forHero(-1, 0).current() && !MemoryActor::forHero(156, 0).current() &&
          !MemoryActor::forHero(0, -1).current() && !MemoryActor::forPlayer(8).current() &&
          !MemoryActor::forTown(72, 0).current(), "invalid owners and actor IDs never fall back to another actor");

    MemoryEdit edits[16] = {{0}};
    PendingMemory change;
    check(readMemory(a, firstHero, cells), "snapshot an authorized hero");
    first->playerOwner = 7;
    expect(a, "module memory hero or owner changed");
    check(refused(prepareMemory(a, firstHero, cells, edits, change)) &&
          has(a, MemoryActor::forHero(0, 7), 0, 4),
          "owner changes cancel a pending action while a new owner can still use the hero's cells");
    gpGame->playerDead[7] = 1;
    expect(a, "module memory owner is no longer active");
    check(refused(readMemory(a, player, cells)) && !lastHero.current(), "a dead player cannot use actor cells");
    gpGame->playerDead[7] = 0;
    first->playerOwner = 0;
    gbRemoteOn = 1;
    expect(a, "module memory belongs to a different or inactive map or battle attempt");
    Trailer network;
    check(refused(readMemory(a, map, cells)) && saveState(&network) && network.bytes.empty(),
          "a network game neither exposes nor saves private cells");
    gbRemoteOn = 0;

    char path[MAX_PATH];
    reportPath(path, sizeof(path));
    std::string text;
    check(exportState() && readFile(path, text) && text.find("s227[") == std::string::npos &&
          text.find("s228[") == std::string::npos, "the cheat dump never copies private module fields");
    DeleteFileA(path);

    gpGame->townPool.resize(72);
    town& site = gpGame->townPool[71];
    site.id = 71;
    site.mapX = 10;
    site.mapY = 4;
    site.mapZ = 0;
    site.playerOwner = -1;
    const MemoryActor neutral = MemoryActor::forTown(71, -1, true);
    check(!MemoryActor::forTown(71, -1).current() && put(a, neutral, 15, 123),
          "only an authorized event may use a neutral town");
    ++site.mapX;
    check(!neutral.current(), "a town replacement invalidates the previous site");
    --site.mapX;
    site.playerOwner = 0;
    check(!neutral.current() && has(a, MemoryActor::forTown(71, 0), 15, 123),
          "a captured town retains its cells and invalidates the pending neutral action");

    // Every possible final-word length, including names with a common 63-byte prefix.
    Trailer limits(1 + 1 + 2 + 16 + 16 + 16 + 4 + 1);
    limits.name(0, "_");
    limits.name(1, "1234");
    limits.name(2, "abcdz");
    const std::string prefix(63, 'z');
    limits.name(3, prefix);
    limits.name(4, prefix + "1");
    limits.name(5, prefix + "2");
    limits.name(4095, a.module);
    limits.row(228, 4095, 236, 15, INT_MAX);
    check(loadState(&limits) && has(a, MemoryActor::forTown(71, 0), 15, INT_MAX) && !map.current(),
          "the maximum slot, town and cell survive load and invalidate previous actors");
    check(put(b, MemoryActor::forMap(), 0, 2) && read(ModuleValue, 6 << 12) == 2,
          "the next name takes the first free slot below an inactive high slot");
    clearState();
    gpGame->townPool.resize(0);
    startMemory();
}

static void retry(const Listener& a, const Listener& b)
{
    hero* left = gpGame->GetHero(THeroID(0));
    left->playerOwner = 0;
    gpGame->player[0].isHuman = true;
    armyGroup guards;
    guards.Initialize();
    guards.Add(eCreaturePikeman, 5, 0);
    check(put(a, MemoryActor::forMap(), 0, 7), "save the original battle state");
    Rematch outer(left, &left->heroArmy, -1, NULL, NULL, &guards);
    for (int attempt = 0; attempt < 2; ++attempt) {
        const MemoryActor before = MemoryActor::forMap();
        check(put(a, before, 0, 0), "remove the last cell during this attempt");
        {
            Rematch nested(left, &left->heroArmy, -1, NULL, NULL, &guards);
            check(!rematchOffered() && put(b, before, 0, 42), "a nested battle shares the outer snapshot");
        }
        store(BattleBookmark, 9, attempt ? 0 : 13);
        int cells[16];
        MemoryEdit edits[16] = {{0}};
        edits[2].write = true;
        edits[2].value = 99;
        PendingMemory pending;
        check(readMemory(b, before, cells) && prepareMemory(b, before, cells, edits, pending),
              "stage an edit in the abandoned attempt");
        answerResults(FightAgain);
        check(outer.again() && before.sameMap() && !before.current(),
              "a replay ends the actor's current attempt but permits a fresh visit snapshot");
        commitMemory(pending);
        const MemoryActor now = MemoryActor::forMap();
        check(has(a, now, 0, 7) && has(b, now, 0, 0) && has(b, now, 2, 0) &&
              !read(ModuleName, (1 << 12) | (int(strlen(b.module)) << 4)) &&
              read(BattleBookmark, 9) == (attempt ? 0 : 13),
              "replaying restores cells and slots, including nested work, and keeps spell bookmarks");
    }
}

static void reload(Listener a, Listener b)
{
    const MemoryActor map = MemoryActor::forMap();
    check(put(b, map, 0, 42), "both modules have a value before saving");
    Trailer original;
    check(saveState(&original), "save two independent modules");
    check(beginScenario(true, "es_single_slot\n") && !subscribed(onScenario, b.module),
          "reopen the save without one of the modules");
    int cells[16];
    expect(a, "invalid module memory listener");
    check(refused(readMemory(a, map, cells)), "reopening invalidates a cursor even when its name is still enabled");
    check(listener("es_single_slot", a) && !MemoryActor::forMap().current() && loadState(&original) &&
          has(a, MemoryActor::forMap(), 0, 7), "activate memory only after trailer validation");
    Trailer savedAgain;
    check(saveState(&savedAgain) && beginScenario(true, "es_hostile_ai\nes_single_slot\n") &&
          loadState(&savedAgain) && listener("es_hostile_ai", b) && listener("es_single_slot", a) &&
          has(b, MemoryActor::forMap(), 0, 42) && has(a, MemoryActor::forMap(), 0, 7),
          "a missing module regains its own cells after a re-save and reversed profile order");

    const MemoryActor campaign = MemoryActor::forMap();
    keepState(false);
    clearMapState();
    startMemory();
    keepState(true);
    check(!campaign.sameMap() && has(a, MemoryActor::forMap(), 0, 0) && has(b, MemoryActor::forMap(), 0, 0),
          "a battle snapshot cannot restore a previous campaign map's memory");
    Trailer old(1);
    old.row(5, 0, 0, 0, 6);
    const MemoryActor prior = MemoryActor::forMap();
    check(put(b, prior, 0, 13) && loadState(&old) && !prior.sameMap() && read(Peons, 0) == 6 &&
          has(b, MemoryActor::forMap(), 0, 0), "legacy ERA fields load with a new map identity and fresh cells");
    Trailer stock;
    check(put(a, MemoryActor::forMap(), 0, 4) && loadState(&stock) && has(a, MemoryActor::forMap(), 0, 0),
          "a save ending without a trailer inherits no module cells");
    loadPlainScenario();
    Trailer disabled(1);
    disabled.name(0, "test");
    check(!loadState(&disabled) && !MemoryActor::forMap().current(), "a runtime-free save cannot activate a module");
}

static void heroFields()
{
    const char* profile = "wog_estates_ii\nwog_scouting_i\n";
    Listener estate, scout;
    if (!beginScenario(false, profile) || !listener("wog_estates_ii", estate, onTurn) ||
        !listener("wog_scouting_i", scout, onTurn)) {
        check(false, "load the hero memory bindings");
        return;
    }
    startMemory();
    gpGame->playerDead[0] = gpGame->playerDead[7] = 0;
    hero* first = gpGame->GetHero(THeroID(0));
    hero* second = gpGame->GetHero(THeroID(1));
    first->playerOwner = second->playerOwner = 0;
    const MemoryActor one = MemoryActor::forHero(0, 0);
    const MemoryActor two = MemoryActor::forHero(1, 0);
    store(EstateChoice, 0, 15);
    store(EstateGift, 0, 8);
    store(EstateTold, 0, 1);
    store(RejectRogues, 0, 1);
    Trailer old;
    check(saveState(&old) && has(estate, one, 0, 15) && has(estate, one, 1, 8) &&
          has(estate, two, 0, 0) && has(estate, two, 2, 1) && has(scout, one, 0, 1) &&
          has(scout, two, 0, 0), "hero choices are private and the Estates tip belongs to the owner");

    // A transfer invalidates the old subject. Only the tip follows the owner.
    first->playerOwner = 7;
    const MemoryActor moved = MemoryActor::forHero(0, 7);
    check(!one.current() && has(estate, moved, 2, 0) && has(estate, moved, 0, 15) &&
          put(estate, moved, 2, 1) && read(EstateTold, 7) == 1 && read(EstateTold, 0) == 1,
          "the new owner receives a separate tip and keeps the hero's choice");

    int snapshot[16];
    MemoryEdit edits[16] = {{0}};
    PendingMemory change;
    edits[0].write = edits[3].write = true;
    edits[0].value = 16;
    edits[3].value = 99;
    Headless::expectedReport = "wog_estates_ii onTurn: value outside the saved field at module memory cell 0";
    check(readMemory(estate, moved, snapshot) &&
          refused(prepareMemory(estate, moved, snapshot, edits, change)) &&
          has(estate, moved, 0, 15) && has(estate, moved, 3, 0),
          "an invalid choice rejects ordinary module cells in the same request");
    edits[0].value = 12;
    check(prepareMemory(estate, moved, snapshot, edits, change), "stage a mixed saved-field and module edit");
    commitMemory(change);
    check(read(EstateChoice, 0) == 12 && has(estate, moved, 3, 99) && has(scout, moved, 3, 0),
          "accepted hero edits update both representations together");

    first->playerOwner = 0;
    check(loadState(&old), "restore the original hero fields without a module directory");
    const MemoryActor restored = MemoryActor::forHero(0, 0);
    Trailer again;
    check(has(estate, restored, 0, 15) && has(estate, restored, 3, 0) && put(scout, restored, 0, 0) &&
          !read(RejectRogues, 0) && put(scout, restored, 0, 1) && put(estate, restored, 1, 4) &&
          read(EstateGift, 0) == 4 && put(estate, restored, 1, 8) && saveState(&again) &&
          again.bytes == old.bytes, "legacy-only edits preserve the exact trailer without duplicate cells");
}
}

static void checkFixMemory()
{
    Era::Listener a, b;
    if (!FixMemory::listener("es_single_slot", a) || !FixMemory::listener("es_hostile_ai", b)) {
        check(false, "load two independent listeners for the memory checks");
        return;
    }
    FixMemory::capacity(a, b);
    FixMemory::actors(a, b);
    FixMemory::retry(a, b);
    FixMemory::reload(a, b);
    FixMemory::heroFields();
}
