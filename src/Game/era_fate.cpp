// Blessings and curses of a hero, as WoG's engine keeps them (herospec.cpp of WoG,
// 0x00755292 to 0x00755B36 of h3era.exe).
#include "platform.h"
#include "terrain.h"
#include "includes.h"
#include "game.h"
#include "global.h"
#include "hero.h"
#include "artifact.h"
#include "adventureobjecttype.h"
#include "mapcell.h"
#include "advmgr.h"
#include "kb.h"
#include "misc.h"
#include "era.h"
#include "era_none.h"
#include "era_wog_text.h"
#include "era_hooks.h"
#include "era_fate.h"
#include "era_repairs.h"
#include <limits.h>
#include "bridge.h"
#include "state.h"

namespace Era {
namespace {
// The engine has 1000 places. A new entry takes the first free one.
// Keep the banner's clock in the saved list. Public queries still use Hastened.
enum { Entries = 1000, BannerHaste = FateKinds };
enum { Forever = 9999 };                // so many days last for the rest of the game
enum { NoFate = 0, PyramidForbidden = 53 };
enum Part { Kind, Owner, Start, Length, Value, Parts };

int part(int entry, Part which) { return read(Fates, entry * Parts + which); }
void put(int entry, Part which, int value) { store(Fates, entry * Parts + which, value); }

// Behind the entries stands how many of the places have been in use.
int used() { return read(Fates, Entries * Parts); }

int daysLeft(int entry)
{
    return part(entry, Start) + part(entry, Length) - gpGame->get_current_turn();
}

int find(const hero* who, int kind)
{
    for (int i = 0; i < used(); ++i)
        if (part(i, Kind) == kind && part(i, Owner) == who->id)
            return i;
    return NoRow;
}

// A banner buys three mornings from the day of its own sacrifice.
// Combine overlapping banners once each morning, then compare their
// total with the ordinary blessing. Expired entries can await cleanup.
int activeHaste(const hero* who, int* value = NULL)
{
    int first = NoRow, normal = 0;
    __int64 banners = 0;
    for (int i = 0; i < used(); ++i) {
        const int kind = part(i, Kind);
        if ((kind != Hastened && kind != BannerHaste) || part(i, Owner) != who->id || daysLeft(i) < 0)
            continue;
        if (first < 0)
            first = i;
        if (kind == Hastened)
            normal = part(i, Value);
        else
            banners += part(i, Value);
    }
    if (value)
        *value = banners > INT_MAX ? INT_MAX : banners ? max(normal, int(banners)) : normal;
    return first;
}

// Places of a class are counted from 0 here:
//
//     0 head  1 shoulders  2 neck  3 right hand  4 left hand  5 torso
//     6 both rings  7 feet  8 five others
//
enum { Others = 8, Groups = 14 };

enum { AnyGroup = -1, NoGroup = -1, Feet = 7 };
// What a seal keeps of the artifact that it took off: three numbers of an entry.
enum Seal { WornPlace, WornItem, WornSpell, SealParts };
// An old save has the group in the low five bits and the artifact above them.
enum { PackedGroup = 31, PackedGroups = 32 };

void countLock(hero* who, int group, int change)
{
    // WoG's LockedSlot starts at hero + 0x1C6, the second byte of
    // m_lockedSlotCounts.
    unsigned char& count = who->m_lockedSlotCounts[group + 1];
    count = (unsigned char)(count + change);
}

// A missing slot field denotes an old packed value. 1 means no item
// was displaced. Otherwise preserve both parts of the worn artifact.
void remember(int entry, TArtifactSlot slot, const type_artifact& item)
{
    store(CurseItem, SealParts * entry, slot + 2);
    store(CurseItem, SealParts * entry + WornItem, item.type + 1);
    store(CurseItem, SealParts * entry + WornSpell, item.spell + 1);
}

int capacity(int group)
{
    int slots = aArtifactSlotMasks[group + 1].count();
    if (group == Others && gpGame->iGameType < GAME_TYPE_SOD && !expandedEquipment())
        --slots;
    return slots;
}

// Prefer a free place of the chosen class, then the first worn item,
// as in WoG's _AddCurse. Combination artifacts can reserve whole classes.
int lock(hero* who, int entry, int group)
{
    if (group == AnyGroup) {
        int choices[Others + 1], count = 0;
        for (int i = 0; i <= Others; ++i)
            if (reservedSlots(who, i + 1) < capacity(i))
                choices[count++] = i;
        if (!count)
            return NoGroup;
        group = choices[Random(0, count - 1)];
    }
    if (unsigned(group) > Others)
        return NoGroup;
    int freePlaces = capacity(group) - reservedSlots(who, group + 1);
    if (freePlaces <= 0)
        return NoGroup;
    TArtifactSlot first = eArtifactSlotAny;
    for (int i = 0; i < kNumArtifactSlots; ++i) {
        TArtifactSlot slot = TArtifactSlot(i);
        if (aArtifactSlotMasks[group + 1][slot] && who->get_artifact(slot).type != eArtifactNone) {
            --freePlaces;
            if (first == eArtifactSlotAny)
                first = slot;
        }
    }
    if (freePlaces <= 0) {
        remember(entry, first, who->get_artifact(first));
        who->remove_artifact(first);
    } else
        remember(entry, eArtifactSlotAny, type_artifact());
    countLock(who, group, 1);
    return group;
}

bool unlock(hero* who, int entry)
{
    const int group = part(entry, Value);
    if (unsigned(group) > Others)
        return false;
    const int slot = read(CurseItem, SealParts * entry) - 2;
    const int item = read(CurseItem, SealParts * entry + WornItem) - 1;
    if (slot >= 0 && (slot >= kNumArtifactSlots || unsigned(item) >= kNumArtifactTypes ||
                      !aArtifactSlotMasks[group + 1][slot]))
        return false;
    if (item == eArtifactSpellScroll && !read(CurseItem, SealParts * entry + WornSpell))
        return false;
    const bool reserved = reservedSlots(who, group + 1) != 0;
    if (reserved)
        countLock(who, group, -1);
    if (slot >= 0) {
        type_artifact restored = type_artifact(TArtifact(item));
        restored.spell = SpellID(read(CurseItem, SealParts * entry + WornSpell) - 1);
        // Returning a combination may now require places occupied by
        // other artifacts. Never replace one or discard the sealed item.
        if (!who->equip_artifact(restored, TArtifactSlot(slot)) &&
            !who->equip_artifact(restored, eArtifactSlotAny) &&
            !who->add_to_backpack(restored, eArtifactSlotAny)) {
            if (reserved)
                countLock(who, group, 1);
            return false; // retry on the next morning
        }
    }
    for (int i = 0; i < SealParts; ++i)
        store(CurseItem, SealParts * entry + i, 0);
    return true;
}

void end(int entry)
{
    hero* who = gpGame->GetHero(THeroID(part(entry, Owner)));
    const int kind = part(entry, Kind);
    if (kind == LockedPlace && !unlock(who, entry))
        return;
    for (int i = 0; i < Parts; ++i)
        put(entry, Part(i), 0);
    if (kind == Dazzled && who->is_on_map() && unsigned(who->playerOwner) < kNumPlayers) {
        gpGame->SetVisibility(who->mapX, who->mapY, who->mapZ, who->playerOwner, 2, false);
        gpAdvManager->UpdateRadar(true, true, false, false, false);
        gpAdvManager->CompleteDraw(true);
    }
}

bool lay(hero* who, int kind, int value, int days, bool add)
{
    if (!who || unsigned(who->id) >= kNumHeroes || kind <= 0 || kind > BannerHaste) {
        report("A blessing or a curse has no hero or an unknown kind");
        return false;
    }
    int entry = kind == BannerHaste ? NoRow : find(who, kind);
    if (entry >= 0) {
        if (add)
            days += part(entry, Length);
        else
            put(entry, Start, gpGame->get_current_turn());
        // Renewing a seal changes its duration, never its position.
        if (kind != LockedPlace)
            put(entry, Value, add ? value + part(entry, Value) : value);
        put(entry, Length, days);
        return true;
    }
    for (entry = 0; entry < Entries && part(entry, Kind); ++entry) {}
    if (entry == Entries) {
        report("The list of blessings and curses is full");
        return false;
    }
    if (kind == LockedPlace) {
        value = lock(who, entry, value);
        if (value < 0)
            return false;
    }
    if (entry >= used())
        store(Fates, Entries * Parts, entry + 1);
    put(entry, Kind, kind);
    put(entry, Owner, who->id);
    put(entry, Start, gpGame->get_current_turn());
    put(entry, Length, days);
    put(entry, Value, value);
    return true;
}

void give(int player, int resource, __int64 amount)
{
    i32& stock = gpGame->player[player].resources[resource];
    const __int64 total = stock + amount;
    stock = total < 0 ? 0 : total > INT_MAX ? INT_MAX : i32(total);
}

void apply(hero* who, int kind, int value)
{
    const int player = who->playerOwner;
    switch (kind) {
    case LosesGold:
        give(player, GOLD, -__int64(value));
        break;
    case LosesMana:
        who->mana = short(max(who->mana - value, 0));
        break;
    case GainsMana:
        // The points go beyond what the hero's knowledge allows.
        who->mana = short(min(who->mana + value, 900));
        break;
    case GainsExperience:
        who->experience += value;
        gained(*who, value);
        who->CheckLevel();
        break;
    case Slowed:
        who->currMobility -= value;
        break;
    case Hastened:
        who->currMobility = value > 0 && who->currMobility > INT_MAX - value ? INT_MAX : who->currMobility + value;
        break;
    case GainsRare:
        give(player, MERCURY, value);
        give(player, SULFUR, value);
        give(player, CRYSTAL, value);
        give(player, GEMS, value);
        break;
    case GainsWoodAndOre:
        give(player, WOOD, value);
        give(player, ORE, value);
        break;
    case GainsWood:
        give(player, WOOD, value);
        break;
    case GainsOre:
        give(player, ORE, value);
        break;
    case GainsGems:
        give(player, GEMS, value);
        break;
    case GainsMercury:
        give(player, MERCURY, value);
        break;
    case GainsSulfur:
        give(player, SULFUR, value);
        break;
    case GainsCrystal:
        give(player, CRYSTAL, value);
        break;
    case GainsGold:
        give(player, GOLD, value);
        break;
    }
}

}

bool setFate(hero* who, int kind, int value, int days) { return lay(who, kind, value, days, false); }
bool addFate(hero* who, int kind, int value, int days) { return lay(who, kind, value, days, true); }

bool startBanner(hero* who, int value, int days) { return lay(who, BannerHaste, value, days, false); }

void liftFates(hero* who)
{
    for (int i = 0; i < used(); ++i)
        if (part(i, Kind) && part(i, Owner) == who->id)
            end(i);
}

bool fated(const hero* who, int kind)
{
    return who && (kind == Hastened ? activeHaste(who) : find(who, kind)) >= 0;
}

int fateValue(const hero* who, int kind)
{
    if (who && kind == Hastened) {
        int value;
        activeHaste(who, &value);
        return value;
    }
    const int entry = who ? find(who, kind) : NoRow;
    return entry < 0 ? 0 : part(entry, Value);
}

void listFates(const hero* who, std::vector<FateLine>& all)
{
    for (int i = 0; i < used(); ++i)
        if (part(i, Kind) && part(i, Owner) == who->id) {
            FateLine line;
            line.kind = part(i, Kind) == BannerHaste ? Hastened : part(i, Kind);
            line.value = part(i, Value);
            line.days = daysLeft(i);
            line.permanent = part(i, Length) == Forever;
            all.push_back(line);
        }
}

// DaylyCurse (0x0075579C). An entry works on its last day too.
void fatesMorning(int player)
{
    for (int i = 0; i < used(); ++i) {
        if (!part(i, Kind))
            continue;
        hero* who = gpGame->GetHero(THeroID(part(i, Owner)));
        if (who->playerOwner != player)
            continue;
        const int kind = part(i, Kind);
        if (daysLeft(i) < 0)
            end(i);
        else if (kind == Hastened || kind == BannerHaste) {
            int amount;
            if (activeHaste(who, &amount) == i)
                apply(who, Hastened, amount);
        } else
            apply(who, kind, part(i, Value));
    }
}

bool validFateEntry(int index, int value)
{
    if (index >= Entries * Parts)
        return index == Entries * Parts && unsigned(value) <= Entries;
    if (index % Parts == Kind)
        return unsigned(value) < FateKinds || value == BannerHaste;
    if (index % Parts == Owner)
        return unsigned(value) < kNumHeroes;
    return true;
}

bool validSealedItem(int index, int value)
{
    if (index >= SealParts * Entries || value < 1)
        return false;
    switch (index % SealParts) {
    case WornPlace: return value <= kNumArtifactSlots + 1;
    case WornItem: return value <= kNumArtifactTypes;
    default: return value <= kNumSpells;
    }
}

void loadArtifactLocks()
{
    for (int i = 0; i < used(); ++i) {
        if (part(i, Kind) != LockedPlace || read(CurseItem, SealParts * i))
            continue;
        hero* who = gpGame->GetHero(THeroID(part(i, Owner)));
        int packed = part(i, Value);
        if ((packed & PackedGroup) == PackedGroup && packed < kNumArtifactTypes * PackedGroups &&
            reservedSlots(who, CatalogWearHead))
            ++packed; // minus one from a head slot also borrowed from the item
        int group = packed & PackedGroup;
        const int id = packed / PackedGroups - 1;
        if (unsigned(id) < kNumArtifactTypes) {
            // A second Sphinx could subtract one from the packed number.
            // Trust the item's slot class only when a lock confirms it.
            const int expected = akArtifactTraits[id].m_allowableSlotMask - 1;
            if (unsigned(expected) <= Others && reservedSlots(who, expected + 1))
                group = expected;
        }
        if (group > Others || !reservedSlots(who, group + 1))
            continue;
        put(i, Value, group);
        remember(i, eArtifactSlotAny, type_artifact());
        if (unsigned(id) >= kNumArtifactTypes || group == Others)
            continue;
        const TArtifactSlot slot = group == Feet ? eArtifactSlotFeet : TArtifactSlot(group);
        const type_artifact item = type_artifact(TArtifact(id));
        if (!artifactAllowedInSlot(item.type, slot))
            continue;
        remember(i, slot, item);
        // Old saves already contain the hidden bonuses. Reconstruct the
        // worn state only for the duration of a normal removal.
        const type_artifact current = who->get_artifact(slot);
        who->setPlace(slot, item);
        who->remove_artifact(slot);
        who->setPlace(slot, current);
    }
}

void expireArtifactLocks()
{
    for (int i = 0; i < used(); ++i)
        if (part(i, Kind) == LockedPlace)
            end(i);
}

// The engine counts its locks in the hero's own bytes, which have no sign.
int reservedSlots(const hero* who, int slotClass)
{
    // With single-slot combinations hero::equip_artifact already skips their increments.
    // The remaining counts include locks from curses even with option 730.
    const unsigned combined = who->getLockedSlotCount(slotClass);
    return slotClass < CatalogWearHead || slotClass > Groups ? combined : (unsigned char)combined;
}

// DoesHeroHasVisitCurse (0x0075513F).
VisitCurses::VisitCurses(const hero* visitor) : m_hero(eHeroNone)
{
    if (!visitor || !plugins())
        return;
    const int count = used();
    if (!count)
        return;
    for (int id = CatalogFateWaterWheelForbidden; id <= CatalogFateWhirlpoolForbidden; ++id)
        m_kinds[id] = false;
    for (int i = 0; i < count; ++i) {
        const int kind = part(i,Kind);
        if (kind >= CatalogFateWaterWheelForbidden && kind <= CatalogFateWhirlpoolForbidden &&
            part(i,Owner) == visitor->id) {
            m_kinds[kind] = true;
            m_hero = visitor->id;
        }
    }
}

// The curse 22 to 62 that keeps a hero away from an object, 0 for none. All
// shrines and dwellings share one, while each cartographer has its own.
static int visitBan(const NewmapCell& cell)
{
    enum { Site, Ban };
    static const short bans[][2] = {
        {WATER_WHEEL, CatalogFateWaterWheelForbidden}, {CREATURE_GENERATOR_1, CatalogFateDwellingForbidden},
        {CREATURE_GENERATOR_4, CatalogFateDwellingForbidden}, {RANDOM_DWELLING, CatalogFateDwellingForbidden},
        {RANDOM_DWELLING_LVL, CatalogFateDwellingForbidden}, {RANDOM_DWELLING_FACTION, CatalogFateDwellingForbidden},
        {ARENA, CatalogFateArenaForbidden}, {POWER_SCHOOL, CatalogFatePowerSchoolForbidden},
        {GARDEN_OF_REVELATION, CatalogFateGardenOfRevelationForbidden},
        {TRAINING_GROUNDS, CatalogFateTrainingGroundsForbidden}, {LIBRARY, CatalogFateLibraryForbidden},
        {DEFENSE_TOWER, CatalogFateDefenseTowerForbidden}, {MERC_CAMP, CatalogFateMercCampForbidden},
        {MAGIC_SCHOOL, CatalogFateMagicSchoolForbidden}, {UNIVERSITY, CatalogFateUniversityForbidden},
        {WAR_SCHOOL, CatalogFateWarSchoolForbidden}, {WITCH_HUT, CatalogFateWitchHutForbidden},
        {UNDERGROUND_GATE, CatalogFateUndergroundGateForbidden}, {TREASURE_CHEST, CatalogFateTreasureChestForbidden},
        {MYSTICAL_GARDEN, CatalogFateMysticalGardenForbidden}, {RESOURCE, CatalogFateResourceForbidden},
        {THIEVES_DEN, CatalogFateThievesDenForbidden}, {FOUNTAIN_OF_YOUTH, CatalogFateFountainOfYouthForbidden},
        {SEPULCHER, CatalogFateSepulcherForbidden}, {HILL_FORT, CatalogFateHillFortForbidden},
        {SHRINE1, CatalogFateShrineForbidden}, {SHRINE2, CatalogFateShrineForbidden},
        {SHRINE3, CatalogFateShrineForbidden}, {LIGHTHOUSE, CatalogFateLighthouseForbidden},
        {BLACK_MARKET, CatalogFateBlackMarketForbidden}, {LITH_ONEWAY_ENTRANCE, CatalogFateLithOnewayForbidden},
        {LITH_ONEWAY_EXIT, CatalogFateLithOnewayForbidden}, {OBELISK, CatalogFateObeliskForbidden},
        {PILLAR_OF_FIRE, CatalogFatePillarOfFireForbidden}, {TRADING_POST, CatalogFateTradingPostForbidden},
        {PRISON, CatalogFatePrisonForbidden}, {OBSERVATORY, CatalogFateObservatoryForbidden},
        {SANCTUARY, CatalogFateSanctuaryForbidden}, {SCHOLAR, ScholarForbidden},
        {STABLES, CatalogFateStablesForbidden}, {TREE_OF_KNOWLEDGE, CatalogFateTreeOfKnowledgeForbidden},
        {TAVERN, CatalogFateTavernForbidden}, {MAGIC_WELL, CatalogFateMagicWellForbidden},
        {WHIRLPOOL, CatalogFateWhirlpoolForbidden}
    };
    enum { CartographerKinds = 3 };     // see ECartographerType
    static const short charts[] = {
        CatalogFateWaterCartographerForbidden, CatalogFateLandCartographerForbidden,
        CatalogFateUndergroundCartographerForbidden
    };
    if (cell.type == CARTOGRAPHER)
        return unsigned(cell.objectIndex) < CartographerKinds ? charts[cell.objectIndex] : NoFate;
    if (cell.type == PYRAMID)
        return cell.objectIndex ? NoFate : PyramidForbidden;
    for (int i = 0; i < sizeof(bans) / sizeof(bans[0]); ++i)
        if (bans[i][Site] == cell.type)
            return bans[i][Ban];
    return NoFate;
}

bool VisitCurses::blocked(const hero& visitor, const NewmapCell& cell, bool notify) const
{
    if (m_hero < 0 || visitor.id != m_hero)
        return false;
    const int ban = visitBan(cell);
    if (!ban || !m_kinds[ban])
        return false;
    if (notify)
        NormalDialog(wogText(Wog::VisitForbidden), NORMAL_DIALOG_DEFAULT);
    return true;
}

bool barred(const hero* who, const NewmapCell* cell, bool notify)
{
    return who && cell && VisitCurses(who).blocked(*who,*cell,notify);
}

bool acceptsFollowers(const hero* who, bool notify)
{
    if (!fated(who, NoFollowers))
        return true;
    if (notify)
        NormalDialog(wogText(Wog::FollowersForbidden), NORMAL_DIALOG_DEFAULT);
    return false;
}
}
