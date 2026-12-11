#ifndef HOMM3_HERO_H
#define HOMM3_HERO_H

#include "va.h"

#include <algorithm>
#include <string>

#include "advmgr_popup.h"
#include "armygrp.h"
#include "artifact.h"
#include "csprite.h"
#include "heroid.h"
#include "herospec.h"
#include "mapcell.h"
#include "primaryskill.h"
#include "spellschool.h"

#include "heroclass.h"
#include "herotraits.h"

// Byte-proven by HasArtifact 0x4d91b0: 19 equipped slots of 8 bytes
// starting at 0x12d, then 64 backpack slots of 8 bytes at 0x1d4; each
// slot's first dword is the artifact id. The 0x12d start is NOT
// 4-aligned, so hero is a packed record (retail reads the ids with
// unaligned dword loads). Names provisional.
#pragma pack(push, 1)

enum EHeroBackpackLimit {
    HERO_BACKPACK_CAPACITY = 64
};

// Shared packed prefix of heroes and boats. Dreamcast CodeView proves both
// inheritance edges and supplies the member identities; retail proves the
// 0x18-byte extent and every serialized offset. Retail packs type_point at
// +0x07, one byte earlier than the naturally aligned Dreamcast build.
class type_obscuring_object {
public:
    short mapX;  // +0x00 (DC mapX)
    short mapY;  // +0x02 (DC mapY)
    short mapZ;  // +0x04 (DC mapZ)

private:
    // Native bool accessors return these bytes directly, without conversion.
    bool valid;  // +0x06
    type_point obscured_location;  // +0x07

public:
    char m_paddingBeforeObscuredType;

private:
    TAdventureObjectType type;  // +0x0c (DC type)

    bool was_trigger;  // +0x10

public:
    char m_paddingBeforeExtraInfo[3];

    type_obscuring_object();
    class mine* get_obscured_mine() const;

    type_point get_location() const;

    TAdventureObjectType get_obscured_object() const;

    bool get_obscured_trigger() const;
    class town* get_obscured_town() const;

    DC_ADDRESS(0x01fb04, 0xc)
    DC_LOC(116, 1)
    TAdventureObjectType get_obscured_type() const { return type; }

    // The Dreamcast tiny helper is the direct byte
    // accessor; inlined at its callers.
    DC_ADDRESS(0x0a113c, 0x8)
    DC_LOC(117, 1)
    bool obscured_is_trigger() const
    {
        return was_trigger;
    }

    // DC records the public const accessor; inlined in
    // NewmapCell::getExtraInfo for obscuring heroes and boats.
    DC_ADDRESS(0x01fb10, 0xc)
    DC_LOC(118, 1)
    unsigned long get_obscured_extra_info() const { return extra_info; }
    void initialize();

    bool is_on_map() const;
    bool load(void* infile);

    bool obscures_town() const;
    void restore_cell();
    bool save(void* outfile);

protected:
    void obscure_cell(TAdventureObjectType new_type, long id);

private:
    unsigned long extra_info;  // +0x14
};
SIZE(type_obscuring_object, 0x18);

// E:\\gamedcs\\Hero.h:145. The DC tiny helper is the validity byte;
// inlined in unblock_lith.
DC_ADDRESS(0x01fb1c, 0x10)
DC_LOC(145, 3)
inline bool type_obscuring_object::is_on_map() const
{
    return valid;
}

// Dreamcast retains an out-of-line copy; inlined
// at every Windows caller.
DC_ADDRESS(0x0f4a9c, 0x1e)
DC_LOC(150, 5)
inline TAdventureObjectType type_obscuring_object::get_obscured_object() const
{
    if (valid)
        return type;
    return NOTHING;
}

VA(0x0042ec70, 0x4f)  // exact body/callers x2
DC_ADDRESS(0x01fb2c, 0x60)
DC_LOC(157, 3)
inline type_point type_obscuring_object::get_location() const
{
    return type_point(mapX, mapY, mapZ);
}

// Dreamcast proves this Hero.h helper boundary; inlined in SetupHeroView.
DC_ADDRESS(0x0d58cc, 0x2a)
DC_LOC(162, 2)
inline bool type_obscuring_object::obscures_town() const
{
    return valid && was_trigger && type == TOWN;
}

DC_ADDRESS(0x0f4abc, 0x32)
DC_LOC(167, 3)
inline bool type_obscuring_object::get_obscured_trigger() const
{
    return valid && was_trigger;
}

#pragma pack(pop)

// boat - the adventure-map vessel. It lives here for the same reason
// type_obscuring_object does: the Dreamcast roster declares it in
// E:\gamedcs\Hero.h (boat::boat, Hero.h:188), even though
// its one reconstructed method sits in hero.cpp.
// ONE field is retail-byte-proven - boat::GetStandSequence (0x4d9160)
// reads the compass facing at +0x1b with `movsx eax, byte [this+0x1b]`
// and feeds it the same eight-entry jump table hero's twin uses, which
// is what fixes both the offset and the SIGNED type. The DC roster
// lands `facing` on offset 27 too, and because its whole 24..28 band is
// one-byte fields there is no packing ambiguity to resolve; the four
// neighbours it names (allocated 24, id 25, type 26, playerOwner 28)
// are therefore very likely at +0x18/+0x19/+0x1a/+0x1c.
// Closed by game::GetHeroBoat (0x4ce900), which walks the pool with a 0x28
// stride and reads exactly three of those
// DC slots at their unshifted DC offsets - `allocated` +0x18,
// `occupying_hero` +0x20 (a dword compare) and `occupied` +0x24 (a byte
// compare). With facing already proven at +0x1b that is four hits and
// the stride, so the DC roster transfers to retail unrepacked and the
// extent is now proven: sizeof is 0x28.
class boat : public type_obscuring_object {
public:
    unsigned char allocated;  // +0x18
    unsigned char id;  // +0x19
    signed char type;  // +0x1a
    signed char facing;  // +0x1b
    signed char playerOwner;  // +0x1c
    THeroID occupying_hero;  // +0x20
    unsigned char occupied;  // +0x24

    DC_ADDRESS(0x0bcc18, 0x28)
    DC_LOC(188, 1)
    boat() : allocated(0) {}

    DC_ADDRESS(0x01fb8c, 0x12)
    DC_LOC(190, 1)
    bool GetHflip() { return facing > MAP_DIRECTION_SOUTH; }
    hero_seqid GetStandSequence();

    // Hero.h:196 in Dreamcast; inlined in MoveHero, CreateBoat and the
    // event-record undo path (zero-extending the byte id).
    DC_ADDRESS(0x01fba0, 0x28)
    DC_LOC(196, 3)
    void obscure_cell()
    {
        type_obscuring_object::obscure_cell(BOAT, id);
    }
};
SIZE(boat, 0x28);

#pragma pack(push, 1)

struct type_artifact {
public:
    TArtifact type;
    SpellID spell;

    // DC Hero.h:211-212 stores the artifact ID before the -1 payload,
    // including default construction.
    DC_ADDRESS(0x002e54, 0xa)
    DC_LOC(209, 5)
    type_artifact(TArtifact artifact = eArtifactNone)
    {
        type = artifact;
        spell = eSpellNone;
    }

    // Dreamcast Hero.h:214-218. A spell scroll is represented by artifact
    // id 1 and its SpellID payload; this semantic constructor is distinct
    // from the generic TArtifact constructor above.
    DC_ADDRESS(0x07ea04, 0xa)
    DC_LOC(214, 5)
    explicit type_artifact(SpellID new_spell)
    {
        type = eArtifactSpellScroll;
        spell = new_spell;
    }
    void get_rollover_text(char* buffer) const;
    // Ordinary artifacts use the TArtifact constructor; scrolls use SpellID.
    // A separately decoded payload is assigned explicitly by its owning
    // caller.

    // townmgr.cpp's blacksmith right-click text (0x5d1aa0) calls this on a
    // copy of the war machine's artifact record; hero.obj owns the
    // DEFINITION (0x4db3e0). Dreamcast LF_MFUNCTION 0x4d51 carries a const
    // type_artifact this pointer.
    std::basic_string<char, std::char_traits<char>, std::allocator<char> >
        get_description() const;
};

class boat;

// The two combat latches hero::Deallocate consults before dismissing the
// army and before re-rolling the garrison. Defined in global.cpp
// (0x6985a3 / 0x697744); declared here rather than by including
// cmbtmgr.h, which hero.obj's include closure does not otherwise need.
extern bool gbRetreatWin;
extern bool gbSurrenderWin;

// The length-prefixed string reader shared by the hero, map, quest and
// campaign readers. The returned string's hidden pointer takes ECX and infile
// takes EDX, as hero::load's call proves. The semantic name is provisional;
// no Dreamcast symbol covers it. The body is the unoptimized SoD 3.1 game's
// (0x4ef6b0, byte for byte at /ZI): the length is the one running count, and
// each chunk's size is a conditional expression into a loop-scope local
// beside the chunk. Mac 0x93f80 decodes the word with lwbrx straight after
// the read.
// It is an inline header function: its /Od copy is the COMDAT emitted after
// its first referencing function (MapTextStruct::read, 0x4ef5e0) and before
// the readValue<int> it references in turn, and retail's out-of-line copy
// is customcampaign.obj's (the first in link order). Every caller still
// calls it, but /Ob2 budget-tests and charges its body at each site:
// ScenarioStruct::read's option constructors and type_quest's string
// cleanups take retail's inline decisions only with that charge.
VA(0x00485d90, 0x1BB)
MAC_ADDRESS(0x093f48, 0xe8)  // anchor-caller(ScenarioStruct::Read +0x2b), retail-only
inline std::string readLengthPrefixedString(TAbstractFile* infile)
{
    unsigned int remaining = readLittleEndianValue<unsigned int>(infile);
    std::string text;
    text.resize(remaining);
    std::string::iterator dest = text.begin();
    while (remaining > 0) {
        char chunk[512];
        unsigned int count = remaining < sizeof(chunk) ? remaining : sizeof(chunk);
        infile->read(chunk, count);
        std::copy(chunk, chunk + count, dest);
        dest += count;
        remaining -= count;
    }
    return text;
}

// 0x6aa9d8, defined in townmgr.cpp. hero.obj reads it at 0x4db7d3,
// 0x4dd9f1, 0x4dda8d, 0x4e1bad and 0x4e1c13; SetupHeroView treats it as
// the "hero list is suppressed" latch.
extern int castleOpen;
// movement.txt row 6 column 5 (0x698a94), the Stables bonus: three readers
// fix the role. DoEventStables adds it to maxMovePoints and movePoints under
// the flag-bit-1 guard, town.obj's 0x5bd8e0 makes the same pair of adds
// under the same guard, and philai's ValueOfStables (0x52aac0) appraises a
// visit as `(8 - dayOfWeek) * this / 2`; hero::GetMobility adds it on the
// flag-bit-1 arm. The ballist.txt parser (0x4d7240) loads it with five
// siblings at 0x698afc..0x698b0c; its definition is hero.cpp's.
extern int stables_bonus;

// Data members carry their Dreamcast CodeView spellings (the four complete
// hero records 0x1a6e/0x4d63/0x6311/0x71dc). The retail-only members
// (m_mapIdentifier, m_lockedSlotCounts, m_sex, m_hasCustomBiography,
// m_biography) have no native name and follow the project convention.
class hero : public type_obscuring_object {
    // DC DoCombat (events.cpp:6569, dc 0x9bf56) and Loki's (0x080f9ca9)
    // pass the private stats array straight to CHeroLevelUpdateMsg.
    friend class advManager;

public:
    enum {
        // The first portrait row past the heroes' own (a campaign hero's):
        // getBiography gives such a hero the biography row gHeroBio[156].
        CAMPAIGN_BIOGRAPHY_PORTRAIT = kNumHeroes,
        // The y of the hero screen's NormalDialogs: ViewStat, ViewArtifact
        // and the two dismiss prompts.
        HERO_SCREEN_DIALOG_Y = 28,
        // The dialog icon's qualifier high word 1: type_dialog_icon::set
        // prints the low word as a quantity ("%d %s").
        PRIMARY_STAT_RESOURCE_QUANTITY = 0x10000
    };
    // The nineteenth equipped position - the one Shadow of Death added on
    // top of the Dreamcast TArtifactSlot roster's eighteen.
    // hero::canEquipArtifactInEmptySlot (0x4e2550) refuses it outright while the
    // engine gate reports a pre-SoD game.
    enum { EQUIPPED_SLOT_SOD_MISC = kNumArtifactSlots };
    // game::heroAllocInfo's ownerless rungs (-1 is the free pool, which
    // every allocator requires). 0x40 reserves a hero outside the pool: a
    // tavern recruit slot (also a hero who fled there), a hero the map
    // disables, heroes past the RoE roster in older games and saves, and
    // campaign carry-overs. hero::Deallocate's campaign arms
    // (CAMPAIGN_BLOOD and CAMPAIGN_FIRE) reserve one specific dead hero so
    // it is never offered again, addressed once by portrait (one of the
    // portrait rows past the 156 heroes) and once by id, eHeroLordHaartLich
    // (retail stores through a CONSTANT displacement for the second, so
    // the id really is written twice in the source). 0x41 is a prisoner.
    enum {
        HERO_AVAILABILITY_RESERVED = 0x40,
        HERO_AVAILABILITY_PRISON = 0x41,
        DEALLOCATE_KEPT_PORTRAIT = 0x9e
    };
    // hero::CheckLevel's domain. The
    // class-traits row carries TWO primary-skill chance columns and the
    // level-up takes the second from level 10 up (retail `cmp cx,9 / jg`,
    // a 16-bit signed test on the already-incremented level). The
    // campaign/hero pair (CAMPAIGN_YOG and its Yog, who has eHeroSolmyr's
    // id there) is the one scenario that swaps in the Barbarian class row
    // instead of the hero's own, and re-rolls against that row's first
    // two chances rather than a percentile; CAMPAIGN_YOG's 14 collides in
    // VALUE with eSecSkillSchoolOfAirMagic - different domains.
    enum {
        LEVEL_UP_LOW_LEVEL_LAST = 9,
        LEVEL_UP_SKILL_CHOICES = 2
    };
    // playerData::personality (+0x34) as hero::GetMobility reads it: an
    // AI player above the difficulty threshold gets +75 movement, and +50
    // more when its personality is the Explorer. game setup gives humans
    // personality 3 and computers Random(0, 2), and the thieves guild
    // prints it through ARRAYTXT's cPersonality rows: Warrior, Builder,
    // Explorer, Human. (The map file's behaviour roster, Random, Warrior,
    // Builder, Explorer, is a different domain.) Project spelling.
    enum { AI_PERSONALITY_EXPLORER = 2, AI_PERSONALITY_HUMAN = 3 };
    // Spell points. Byte-proven SHORT: the type_AI_combat_data ctor
    // (0x423f3d) widens it into the combat record's long mana, and
    // AI_auto_combat (0x4275a6/0x4275b6) writes the simulated mana back
    // with 16-bit stores.
    short mana;  // +0x18
    // Original hero::id is public THeroID in four DC class records
    // (0x1a6e/0x4d63/0x6311/0x71dc). The enum's underlying int and the
    // Windows town callers' dword loads agree with this packed offset.
    THeroID id;  // +0x1a
    // +0x1e. The map object identifier: hero::initialize_hero copies the
    // setup record's m_objRef (readHeroData's leading identifier, absent on
    // Restoration of Erathia maps) in here, and type_defeat_hero_quest's
    // setDefaultText finds its target by matching it with m_mapHero. The
    // custom campaign code zeroes it. No name survives.
    int m_mapIdentifier;  // +0x1e
    // Owning player. SIGNED char: town::View widens it with
    // `movsx edx, byte [gpGame + 1170*id + 0x21642]` before comparing
    // it against the acting-player id. Name provisional.
    signed char playerOwner;  // +0x22
    // +0x23. hero::initialize_hero copies exactly thirteen bytes of the setup
    // record's name here; SetRolloverText passes this band to sprintf.
    char name[13];
    // Original hero_class is THeroClass in all four complete DC hero records
    // (0x1a6e/0x4d63/0x6311/0x71dc). Retail keeps the same dword at +0x30
    // and adds the two Conflux classes to its cursor and traits tables.
    THeroClass hero_class;
    // +0x34. The current-hero gate in hero::getBiography compares this byte
    // directly against portrait id 156. Dreamcast independently places its
    // `portrait` byte at the same offset.
    unsigned char portrait;
    // BuildPath copies this packed target point out of the record. The
    // two leading coordinates are dwords - their four-byte spacing
    // proves the stored type, and BuildPath's own load widths are
    // narrowed only by the destination bitfields.
    int targetX;  // +0x35
    int targetY;  // +0x39
    // +0x3d..+0x42, three SHORTS, proven by hero::save (0x4d80c0),
    // which serialises this band as `mov cx, word [this+0x3d]` /
    // `+0x3f` / `+0x41` into a 16-bit scratch and writes each with
    // size 2. An int at +0x3d cannot produce those loads: assigning
    // one to a short scratch would still be a 16-bit load, but there
    // would be no lvalue at all at +0x3f, and retail reads one there.
    // The short width is invisible to the only other consumer -
    // searchArray::BuildPath (0x56a0d0) takes `mov dl, byte [eax+0x3d]`
    // on BOTH sides because type_point's z is a four-bit bitfield.
    short targetZ;  // +0x3d
    // +0x3f, DC-attested (`hero,66,T_SHORT,last_magic_school_level`,
    // retail +0x3f under the same -5 repack). hero::CheckLevel writes the
    // new `level` here whenever the level-up offers a magic school.
    short last_magic_school_level;  // +0x3f
    unsigned short target_distance;  // +0x41, Dreamcast unsigned short
    bool target_is_critical;  // +0x43
    // The patrol triple at +0x44..+0x46 and the compass facing at
    // +0x47, all byte-proven by hero::is_in_patrol_radius (0x4e56e0)
    // and hero::GetStandSequence (0x4d9110). The two coordinates are
    // read ZERO-extended (`and ebx,0xff`, `xor edx,edx / mov dl,..`)
    // and the radius SIGNED (`test cl,cl / jl`, then `movsx ecx,cl`) -
    // the widths the DC roster gives them too (patrolX/patrolY
    // T_UCHAR, patrolRadius T_CHAR). `facing` is likewise the DC name
    // and is loaded UNSIGNED here (`xor eax,eax / mov al,[this+0x47]`)
    // where boat's twin at +0x1b takes a movsx.

    // kPatrolNone is the "not patrolling" sentinel patrolX carries.
    // Retail tests it at BYTE width (`cmp bl,-1` == 0xff) while every
    // arithmetic use of the field zero-extends, which is what fixes
    // both the value and the unsigned type. Name role-inferred,
    // PROVISIONAL.
    enum { kPatrolNone = 0xff };
    // facing below takes an EMapDirection (struct.h). The stand jump
    // table sends facing 0->hs_stand_n, 1->hs_stand_ne, 2->hs_stand_e,
    // 3->hs_stand_se, 4->hs_stand_s, and folds 5,6,7 back onto se, e, ne
    // - which fixes 0..4 as n..s going clockwise and 5..7 as the mirrored
    // sw, w, nw.
    unsigned char patrolX;  // +0x44
    unsigned char patrolY;  // +0x45
    signed char patrolRadius;  // +0x46
    unsigned char facing;  // +0x47
    // The bits of formation: Dreamcast CodeView hero::Formation. Bit 0,
    // GroupedFormation, is the tight formation: the hero screen's
    // WindowHandler clears it for FORMATION_LOOSE_ID and sets it for
    // FORMATION_TIGHT_ID. Bit 1, PlacementFormation (`test byte
    // [hero+0x48],2`), is the tactics toggle: TACTICS_ID flips it, and
    // SetupHeroView highlights that button from it while the hero has
    // Battle Tactics.
    enum Formation {
        GroupedFormation = 1,
        PlacementFormation = 2
    };
    unsigned char formation;  // +0x48 (DC name)
    // +0x49. ProcessHover uses this full signed DWORD as the movement
    // allowance for each later day when converting a path cost to turns.
    // Dreamcast names the corresponding field maxMobility.
    int maxMobility;
    // +0x4d, the hero's remaining movement points. A full DWORD read
    // SIGNED: hero::GetMobilityFrame (0x4e5330) loads it whole, takes
    // the <= 0 arm with `jg`, and divides it by 100 with the signed
    // 0x51eb851f reciprocal - an unsigned field would use the unsigned
    // magic instead. Name provisional.
    int currMobility;  // +0x4d
    int experience;  // +0x51 (DC name; retail packed)
    // +0x55, a SHORT the five specialty factor getters (0x4e42b0,
    // 0x4e4310, 0x4e4840, 0x4e48b0, 0x4e4920) widen with `movsx eax,
    // word [this+0x55]` and turn into the specialty scale
    // `x * 0.05f + 1.0f`. That is HoMM3's per-level specialty growth,
    // so the field is the hero's level - name role-inferred, PROVISIONAL.
    short Level;  // +0x55
    unsigned long TrainingGroundFlags;  // +0x57
    unsigned long DefenseTowerFlags;  // +0x5b
    unsigned long GardenOfRevelationFlags;  // +0x5f
    unsigned long MercCampFlags;  // +0x63
    unsigned long PowerSchoolFlags;  // +0x67
    // +0x6b, one visit bit per Tree of Knowledge id. SetTreeHelpText
    // masks the cell's low five extra-info bits into this dword.
    unsigned long TreeOfKnowledgeFlags;
    unsigned long LibraryFlags;  // +0x6f
    // +0x73. One dword of "this hero has already used that object"
    // bits, indexed by the cell's extraInfo: hero::VisitedArena
    // (0x4e53c0) tests `(1 << cell->extraInfo) & [this+0x73]` and
    // SetVisitedArena (0x4e53e0) ORs the same bit in.
    // The DC repack (no alignment, ArenaFlags at DC 120 against retail
    // 0x73 == 115, a uniform -5) puts ten more such dwords around it -
    // GardenOfRevelation +0x5f, MercCamp +0x63, PowerSchool +0x67,
    // TreeOfKnowledge +0x6b, Library +0x6f, then MagicSchool +0x77,
    // WarSchool +0x7b, University +0x7f, Shrine1 +0x83, Shrine2 +0x87.
    // SetTreeHelpText now independently proves TreeOfKnowledgeFlags above;
    // SetRolloverText proves the fields it reads directly.
    unsigned long ArenaFlags;
    unsigned long MagicSchoolFlags;  // +0x77
    unsigned long WarSchoolFlags;  // +0x7b
    unsigned long UniversityFlags;  // +0x7f
    unsigned long Shrine1Flags;  // +0x83
    unsigned long Shrine2Flags;  // +0x87
    unsigned long Shrine3Flags;  // +0x8b
    // +0x8f / +0x90, DC-attested (NB11 member records rows
    // `hero,148,iLevelSeed` and `hero,149,lastWisdom` - the same uniform
    // -5 repack the flag band above already answers to, and the two rows
    // sit between Shrine3Flags (DC 144, retail +0x8b) and heroArmy
    // (DC 152, retail +0x91), so the pair fills this pad exactly).
    // RETAIL BYTE-PROOF, both from hero::CheckLevel (0x4da720): it seeds
    // the level-up RNG with
    //   SRand(level*214013 + iLevelSeed*156823 + 154079)
    // reading +0x8f ZERO-extended (`xor ecx,ecx / mov cl,[ebx+0x8f]`,
    // which is what types it unsigned), and it stores the new level's LOW
    // BYTE into +0x90 (`mov dl,[ebx+0x55] / mov [ebx+0x90],dl`) whenever
    // the level-up offers Wisdom - the "guaranteed Wisdom within N
    // levels" bookkeeping, which is what makes the DC name fit.
    unsigned char iLevelSeed;  // +0x8f
    unsigned char lastWisdom;  // +0x90
    // Seven army slots: creature type at 0x91+i*4, count at 0xad+i*4
    // (CreatureTypeCount reads [ecx-0x1c] against [ecx] with ecx
    // walking from 0xad) - exactly armyGroup's 56-byte layout, and
    // AI_approximate_strength (0x427657) hands `hero + 0x91` straight
    // to armyGroup::get_AI_value as a this pointer.
    armyGroup heroArmy;
    signed char SSLevel[kNumSecSkills];  // +0xc9
    // Acquisition-order band. GetNthSS scans it for order iWhich+1 and
    // returns the slot index; GiveSS writes skillCount+1 into the
    // newly-learned slot and TakeSS decrements every entry above the
    // vacated one before zeroing it.
    //
    // 28 entries at +0xe5, read UNSIGNED (TakeSS's renumbering sweep
    // compares with `jbe`, not `jle`).
    unsigned char SSOrder[kNumSecSkills];  // +0xe5
    // Number of secondary skills known. A full DWORD: GiveSS's cap test
    // is `cmp dword [this+0x101],8` and both trio bodies increment /
    // decrement it 32 bits wide; the narrowed `mov al,byte [this+0x101]`
    // in GiveSS is just VC6 sinking the load into a byte store.
    int numSSs;  // +0x101
    // +0x105, the hero's flag word. Read as a full DWORD and tested
    // bitwise: hero::GetMobility() (0x4e4d90) hands bit 18 (0x40000)
    // to the sea-movement overload, and hero::can_land (0x4e5ce0)
    // tests the same 0x40000 for "aboard a boat". Dreamcast name,
    // explicitly public in the native type record.
    // The bit names are invented from the roles below; no native
    // enumerator survives.
    //
    // Most bits mark an adventure object visited since the hero's last
    // battle, usually with a morale or luck change carried in
    // moraleBonus/luckBonus: ApplyBattleWinTemps clears every one
    // of them together with the two bonuses, and the morale and luck
    // descriptions print a line per set bit. The well mark lasts the
    // day and the stables mark the week (game::PerDay, game::PerWeek).
    enum EHeroFlags {
        HERO_FLAG_VISITED_MAGIC_WELL = 0x1,
        HERO_FLAG_VISITED_STABLES = 0x2,
        HERO_FLAG_VISITED_BUOY = 0x4,                  // morale +1
        HERO_FLAG_VISITED_CLOVER_FIELD = 0x8,          // luck +2
        HERO_FLAG_IDOL_LUCK = 0x10,                    // luck +1
        HERO_FLAG_FOUNTAIN_LUCK_MINUS_1 = 0x20,
        HERO_FLAG_VISITED_WATERING_HOLE = 0x40,        // morale +1
        HERO_FLAG_VISITED_OASIS = 0x80,                // morale +1
        HERO_FLAG_VISITED_TEMPLE = 0x100,              // morale +1
        // The three undead lairs, found already emptied: morale -1.
        HERO_FLAG_EMPTY_SHIPWRECK = 0x200,
        HERO_FLAG_EMPTY_SEPULCHER = 0x400,
        HERO_FLAG_EMPTY_DERELICT_SHIP = 0x800,
        HERO_FLAG_EMPTY_PYRAMID = 0x1000,              // luck -2
        HERO_FLAG_VISITED_FAERIE_RING = 0x2000,        // luck +1
        HERO_FLAG_VISITED_FOUNTAIN_OF_YOUTH = 0x4000,  // morale +1
        HERO_FLAG_VISITED_MERMAID = 0x8000,            // luck +1
        HERO_FLAG_VISITED_RALLY_FLAG = 0x10000,        // morale +1, luck +1
        // Set by deallocate on a hero who retreated or surrendered into
        // the tavern: he keeps his spent mana and movement, and the
        // weekly tavern refresh leaves him in his slot. Cleared when
        // the owner's turn comes round (game::NextPlayer) and by
        // game::PerDay.
        HERO_FLAG_FLED_TO_TAVERN = 0x20000,
        HERO_FLAG_IN_BOAT = 0x40000,
        HERO_FLAG_VISITED_SIRENS = 0x100000,
        HERO_FLAG_VISITED_WARRIOR_TOMB = 0x200000,     // morale -3
        // The three hero cheats: maximum luck, maximum morale, and
        // unlimited movement (GetMobility returns 1000000).
        HERO_FLAG_CHEAT_LUCK = 0x400000,
        HERO_FLAG_CHEAT_MORALE = 0x800000,
        HERO_FLAG_CHEAT_MOVEMENT = 0x1000000,
        HERO_FLAG_IDOL_MORALE = 0x2000000,             // morale +1
        HERO_FLAG_TEMPLE_SUNDAY = 0x4000000,           // morale +2
        HERO_FLAG_FOUNTAIN_LUCK_PLUS_1 = 0x8000000,
        HERO_FLAG_FOUNTAIN_LUCK_PLUS_2 = 0x10000000,
        HERO_FLAG_FOUNTAIN_LUCK_PLUS_3 = 0x20000000
    };
    unsigned long flags;  // +0x105
    float turnExperienceToRVRatio;  // +0x109 (DC name)
    char dWalkSpellsCast;  // +0x10d (DC name)
    // Complete retains the Dreamcast dword widths of disguiseLevel,
    // flightLevel and waterWalkLevel at these shifted offsets. Disguise
    // controls the enemy-army view; flight/water-walking feed movement costs.
    TSkillMastery disguiseLevel;  // +0x10e
    TSkillMastery flightLevel;  // +0x112
    TSkillMastery waterWalkLevel;  // +0x116
    // Two one-byte battle temporaries. hero::ApplyBattleWinTemps
    // (0x4da510) opens by zeroing both from one `xor al,al`, storing
    // +0x11b BEFORE +0x11a, and then clears twenty-two `flags` bits -
    // which is what marks the whole body as post-combat cleanup.
    // Dreamcast moraleBonus/luckBonus (DC +296/+297, the same -14 shift
    // IsSleeping and the two neighbours below follow); the signedness is
    // unproven (a zero store shows neither).
    signed char moraleBonus;  // +0x11a
    signed char luckBonus;  // +0x11b
    // +0x11c, the "skip me" byte. playerData::NextHero (0x4baa40)
    // takes a hero only when IsMobile() is true AND this byte is zero,
    // which is exactly the adventure screen's next-hero button skipping
    // a sleeping hero. The DC roster has `IsSleeping` (T_UCHAR) at DC
    // +298, right after moraleBonus/luckBonus at +296/+297, which land at
    // +0x11a/+0x11b here: the same -14 shift puts IsSleeping at +0x11c.
    unsigned char IsSleeping;  // +0x11c
    long bounty;  // +0x11d (DC name)
    // Packed retail counterpart of DC's std::bitset<48> member. Its reset
    // writes the two backing dwords at +0x121/+0x125.
    std::bitset<48> TownSpecialGrantedMask;  // +0x121 (DC name)
    // Complete retains the Dreamcast identifyLevel dword at +0x129; its
    // getter also grants expert identification to Rogues.
    TSkillMastery identifyLevel;  // +0x129

private:
    type_artifact equipped[kNumArtifactSlots + 1];

public:
    // Per slot class (TArtifactTraits::m_allowableSlotMask), the positions
    // locked by assembled combination artifacts. Equipping a combination
    // counts one position for every component except the first one of the
    // assembled artifact's own class; remove_artifact uncounts the same.
    // canEquipArtifactInEmptySlot refuses a class whose free positions the
    // locks fill, and update_slot and swapManager::UpdateSlot draw that many
    // empty positions of the class with the lock (artifact frame 0x91).
    // Project spelling (retail-only member; was m_artifactSlotCounts).
    unsigned char m_lockedSlotCounts[15];  // +0x1c5

private:
    type_artifact backpack[HERO_BACKPACK_CAPACITY];
    // +0x3d4, a cached backpack count. hero::get_number_in_backpack
    // (0x4d90c0) returns it with `movsx eax, byte [ecx+0x3d4]` on its
    // flag arm instead of walking the 64 slots, which is what proves
    // both the offset and the SIGNED char width. Name provisional.
    signed char backpack_count;  // +0x3d4

public:
    // Per-hero sex copied from THeroTraits during initialize. The retail
    // build added this four-byte field ahead of the custom-name state.
    int m_sex;  // +0x3d5 (DC trait name)

    // The custom BIOGRAPHY flag and text: getBiography returns the text,
    // and hero::initialize_hero fills the pair from
    // HeroExtra::m_hasCustomBiography/m_biography.
    unsigned char m_hasCustomBiography;  // +0x3d9
    // Dinkumware std::string object, not merely its internal +4 pointer.
    // hero::initialize_hero assigns the shared empty string through the normal
    // operator= path, which proves the full 16-byte object at +0x3da.
    std::string m_biography;  // +0x3da

    // 0x4d85f0, retail's own default constructor. The base and the four
    // members that carry constructors run first (type_obscuring_object,
    // army, TownSpecialGrantedMask, equipped/backpack, customName), then
    // the body re-clears the identity band. The class ALREADY had a
    // non-trivial implicit constructor - army, the bitset and the
    // Dinkumware string each have one - so declaring this changes what
    // that constructor does, not whether one exists.
    hero();
    void initialize(short index);

private:
    // TWO per-spell byte tables, stride 1, 70 entries each, byte-proven
    // by hero::AddSpell 0x4d9330 - all 26 bytes of it are
    //     mov dl,1
    //     mov [eax + ecx + 0x3ea], dl     ; in_spellbook[whichSpell] = 1
    //     mov [eax + ecx + 0x430], dl     ; available_spells[whichSpell] = 1
    // with ecx = this and eax = whichSpell, i.e. two bases exactly
    // 0x46 = 70 apart. The 70-entry extent is pinned at BOTH ends:
    //   - 0x3ea + 70 == 0x430, the second table's own base;
    //   - 0x430 + 70 == 0x476, and 0x476 is where the four primary
    //     skills start - hero::get_primary_skill_total 0x4e5960 runs a
    //     four-iteration stride-1 signed-char loop from [ecx+0x476]
    //     (clamped to 0..99), and 0x4e6120 adds artifact bonuses into
    //     the same band. A whole-image scan of byte displacements in
    //     0x3ea..0x47f matches: scattered 1-2-reference reads inside
    //     the two tables (+0x3ea, +0x3f4, +0x404, +0x420, +0x430,
    //     +0x436..+0x439, +0x43e, +0x453, +0x455, +0x461), then a jump
    //     to 20-28 references at +0x476..+0x479.
    // NAMES ARE DC-ATTESTED, not invented: NB11 member records
    // carries `hero,969,in_spellbook`, `hero,1039,available_spells` and
    // `hero,1109,stats` - the same 70/70 spacing as retail's
    // 0x3ea/0x430/0x476, and the DC SpellID enum ends `kNumSpells,70`.
    // Corroboration for the second table specifically:
    // hero::can_summon_boat 0x4e5550 opens by testing
    // byte [this+0x430] and then handles spell 0 = eSpellSummonBoat.
    // The retail x86 offsets are byte-proven here; only the names come
    // from the Dreamcast build.
    // Both tables hold bool. Retail needs the plain bool element read: byte
    // tables compared `!= 0` let VC6 fold exchange_spells' repeated ownership
    // test (99.24%) and reshape DoEventShrine (95.14%); both are exact with
    // bool.
    // Their extent is the spell count, kNumSpells (DC SpellID::kNumSpells).

    bool in_spellbook[kNumSpells];  // +0x3ea
    bool available_spells[kNumSpells];  // +0x430
    // The four primary skills (DC name `stats`), byte-proven by
    // hero::get_primary_skill_total 0x4e5960 - a four-iteration
    // stride-1 SIGNED-char loop from [this+0x476], clamped to 0..99 -
    // and by 0x4e6120, which adds artifact bonuses into the same band.
    signed char stats[kNumPrimarySkills];  // +0x476

    // +0x47a. AI_value_of_combat (0x42730f) reads this as a float,
    // widens it to double and uses it as the attacking side's combat
    // modifier. DC-attested accessor name: get_aggression.
    float aggression;

    // +0x47e..0x491. Dreamcast names the same five-dword tail in this
    // order; retail independently proves every dword boundary through the
    // five direct writers recorded in the retail layout scan, while
    // TSeerReward::getValue reads value_of_power and value_of_knowledge at
    // +0x47e/+0x486. The +0x1e cross-build shift follows the already-proven
    // retail packing above; the band still closes SIZE(hero) exactly.
    long value_of_power;
    long value_of_duration;
    long value_of_knowledge;
    long value_of_spring;
    long value_of_well;

public:
    // Retail level-update messages carry the raw four-byte skill band,
    // including values outside GetPrimarySkill's clamped gameplay range.
    // Bulk-copy boundary name provisional; its body precedes its caller.
    void setPrimarySkills(const signed char* newStats);
    unsigned char HasArtifact(int whichArtifact) const;
    bool HasSecondarySkill(int iWhich);
    // Complete-only custom-spell setup and campaign carry-over share these
    // clears (name provisional); DC hero::initialize fills them directly.
    // The fill value is the bool tables' own false: Mac's campaign
    // carry-over (0x94b44..0x94c08) stores a byte constant from the TOC in
    // both unrolled loops; an unsigned char 0 converts it per store
    // (neg/addic/subfe). Windows bytes are the same either way.
    void clearSpells()
    {
        std::fill_n(in_spellbook, sizeof(in_spellbook), false);
        std::fill_n(available_spells, sizeof(available_spells), false);
    }
    // 0x4d9070 / 0x4d90c0, the two artifact tallies.
    long get_equipped_artifacts(bool countWarMachines) const;
    long get_number_in_backpack(bool countWarMachines) const;
    // 0x4d9330 - sets both per-spell byte tables for one spell.
    void AddSpell(int whichSpell);

    void Deallocate(bool bGameLoaded, bool remote_move);
    // 0x4d97f0, `ret 0` with no arguments and `this` a HERO. Its message
    // construction, seven-slot loop and widget branches are the retail
    // lowering of Dreamcast hero::UpdateArmies (dc 0xcc540).
    void UpdateArmies();
    void HeroScreenUpdate();
    // Dreamcast declares GetArmyStrengths here and never calls it; no native image has a
    // body.
    void GetArmyStrengths(unsigned long*);
    // GiveExperience calls CheckLevel on both of its arms, and GetLevel
    // (dc 0xccc8c) is a DC row with NO retail body - GiveExperience
    // carries it expanded.
    // DC hero.cpp:1862 has only the experience parameter, no receiver;
    // retail GiveExperience expands the same receiver-independent helper.
    static int GetLevel(int iExperience);

private:
    // 0x4d95d0 - rebuilds available_spells after artifact changes.
    void update_spell_list();

public:
    // Mac retains one predicate body at 0xf66a0, called by both level-up paths.
    // Its original source spelling is unknown.
    bool isLevelUpCampaignOverride() const;
    // 0x4da720, hero.cpp:2147 in the Dreamcast roster (dc 0xcd17c) - the
    // no-argument level-up check advManager::TownEvent runs after each
    // combat it starts.
    void CheckLevel();
    // Map/scenario setup application. Complete moved DC initialize_hero
    // (game.cpp:9912, dc 0xb6c84) to this member, retail 0x4d8b30, ret 4.
    void initialize_hero(const struct HeroExtra* setup);
    // The hero screen's yes/no prompt for taking a combination artifact
    // apart: it builds `<artifact description>\n\n<general text 734>`
    // and returns the dialog reply.
    //
    // 0x4d9b30, `ret 4` with `this` UNUSED - retail never reads ECX.
    // This Complete-only combination-artifact prompt has no ViewStat
    // identity; its name is provisional.
    int showDisassembleArtifactDialog(int artifact);
    // 0x4d9cc0, the ASSEMBLE partner of the row above and the same
    // shape: `ret 4`, `this` unused, one artifact id in. It resolves the
    // component's targetCombo, describes the COMPONENT and asks general
    // text 733 with the assembled artifact's name formatted in. The old DC
    // bracket assignment to ViewArtifact is disproved by that name's exact
    // retail identity at 0x4d9a00; this retail-only name is provisional.
    int showAssembleArtifactDialog(int artifact);
    // The Windows body passes the artifact's one-word address and never
    // treats it as optional.
    void ViewArtifact(const type_artifact& artifact, int isQuickView);
    // 0x4e16d0 - repaints the hero screen's four primary-stat texts and
    // its luck and morale icon frames.
    void UpdateStats();

    // 0x4e2550, RETAIL-ONLY (no DC row), `ret 8`: the placement test
    // hero::canReplaceArtifactInSlot wraps. It changes nothing: it answers
    // whether `artifact` fits `slot` (any slot for -1), counting the
    // positions combination artifacts lock. Name provisional.
    bool canEquipArtifactInEmptySlot(long artifact, long slot);
    // 0x4e2840, RETAIL-ONLY (no DC row), `ret 8`: decides whether the
    // artifact being dragged may drop into an equipment slot.
    // THeroScreenWindow::update_slot calls it THISCALL on gpCurrentHero
    // with both ids on the stack. It is NOT DC's artifactAllowedInSlot
    // (dc 0x37d88, the artifact.h free inline): this member uses that
    // primitive and adds occupancy/combination checks and displaced-slot
    // restoration. Name provisional.
    bool canReplaceArtifactInSlot(long artifact, long slot);
    // 0x4e5550 - checks spell access, mana, boat reachability and pool space.
    bool can_summon_boat() const;
    void UpgradeCreatures(int sourceCreatureType, int destCreatureType);
    long GetNavigationFactor() const;
    // Dreamcast hero.cpp:5709/5734; ordinary movement helpers expanded here.
    float GetLogisticsFactor() const;
    float GetSorceryFactor() const;
    // The mobility pair at 0x4e4990 / 0x4e4d90: the no-arg form reads
    // the boat bit out of `flags` and forwards to the other.
    int GetMobility(bool sea_movement) const;
    int GetMobility() const;
    // 0x4e5960 - the four primary skills, each clamped to 0..99, with
    // slots 2 and 3 floored at 1.
    short get_primary_skill_total() const;
    // 0x4e59a0 - enables overland flight and charges its terrain-adjusted
    // per-mastery mana cost.
    void Fly(int level);
    // 0x4e5dd0 - one-argument setter for waterWalkLevel.
    void WalkOnWater(int level);
    // 0x4e5e10 - tests whether a packed map point is inside Visions range.
    bool IsInIdentifyRange(const type_point& location) const;

private:
    // 0x4e5ce0 - checks terrain, passability and blocking trigger objects.
    bool can_land() const;

public:
    TSkillMastery getIdentifyLevel() const;
    void applyCreatureStatBonuses(int creatureType,
                         TCreatureTypeTraits* traits) const;
    class playerData* get_player() const;
    // 0x4d9050 / 0x4e56b0, the two owner-record accessors; both open
    // with the same `owner < 0` guard.
    bool belongs_to_human() const;
    // 0x4e5330 / 0x4e5380, the two status-bar gauge frames.
    int GetMobilityFrame() const;
    int GetManaFrame() const;
    static int GetExperience(int iLevel);
    // 0x4da420 - static like GetExperience, and its whole body is
    // GetExperience inlined twice.
    static int GetExperienceIncrement(int level);
    // 0x4e4390 - Estates gold per day, the int twin of the five
    // specialty-factor getters.
    int GetEstatesBonus() const;
    long get_hit_point_bonus(int creatureType) const;
    // The three backpack primitives at 0x004dbd90 / 0x004dbdb0 /
    // 0x004dbe10; all three walk `backpack` above.
    long get_last_backpack_index() const;
    // 0x004e56e0 - the patrol test: Manhattan distance from the patrol
    // anchor, same level, against patrolRadius.
    bool is_in_patrol_radius(struct type_point point) const;
    // 0x004e2d50 - the fourth backpack primitive; closes the hole a
    // removed slot leaves and drops `backpackCount`.
    void remove_backpack_artifact(short slot);
    void rotate_backpack_left();
    void rotate_backpack_right();
    void ApplyBattleWinTemps();
    void ApplyBattleLossTemps();
    // 0x004e2bd0 - unequips ONE equipped slot. Dreamcast and HD Android
    // both type the parameter TArtifactSlot (the overload beside the
    // TArtifact one); Complete's nineteenth position passes through it as
    // an ordinal, as artifact.h describes.
    void remove_artifact(TArtifactSlot slot);
    // 0x004e2a00 - equips an artifact record into an ordinal slot;
    // negative slot selects the first legal position.
    bool equip_artifact(const type_artifact& artifact, long slot);
    // 0x004dc070 - disassembles the combination artifact in one equipped
    // slot, then equips each component into its first legal position.
    void disassembleCombinationArtifact(long slot);

    // DrawHeroPart and its shadow twin call this header
    // helper at each sprite draw; inlined.
    DC_ADDRESS(0x01fbc8, 0x14)
    DC_LOC(334, 1)
    bool GetHflip()
    {
        return facing > MAP_DIRECTION_SOUTH;
    }
    // 0x004d9110 - the idle frame for the hero's current facing.
    hero_seqid GetStandSequence();
    // 0x004e2f90 - inserts an artifact into the backpack, shifting the
    // tail up when the requested slot is occupied. `slot` < 0 means
    // "first free".
    bool add_to_backpack(const type_artifact& artifact, long slot);
    // 0x004d9260 - drops the artifact backing a war machine when the
    // machine dies.
    void DestroySiegeWeaponArtifact(int creature_type);
    std::string get_backpack_error(TArtifact artifact) const;
    // Dreamcast's ?GiveArtifact@hero@@QAAXABUtype_artifact@@H_N@Z is
    // (artifact, int bCheckEnd, bool equip_it), with equip_it gating the
    // equip attempt. Complete always equips first; its byte gates the
    // combination-assembly offer (announce) and its bool the end-game check
    // (parameter-differences.tsv). An int moves the body (99.84%): Complete
    // passes the byte.
    unsigned char GiveArtifact(const type_artifact& artifact,
                               unsigned char announce,
                               bool bCheckEnd);
    // 0x004d92d0 - spends mana and refreshes the local adventure hero
    // locators while that manager is active.
    void UseSpell(int cost);
    // 0x004d7890 - consumes this hero from one player's tavern offers,
    // charges the standard gold cost and places the hero on the map.
    void hire(int iPlayer, type_point point);
    const char* getClassName();
    bool VisitedArena(const NewmapCell* cell) const;
    void SetVisitedArena(const NewmapCell* cell);
    unsigned char IsWieldingArtifact(int whichArtifact) const;
    // 0x004e2dd0 - the by-id overload: finds the artifact in the
    // backpack first, then in the equipped slots, and unequips it.
    bool remove_artifact(TArtifact artifact);
    // 0x004e23d0 - drains another hero's equipped slots and backpack
    // into this hero's backpack.
    void TransferArtifacts(hero* src);
    // 0x4e5f30 - "this hero can still be given an order this turn".
    // Declared for playerData::NextHero, which inlines nothing of it -
    // it is a real call from game.obj.
    bool IsMobile() const;
    const char* GetSpecificAbilityText();
    const char* GetSpecificAbilityTextShort();
    int valueOfSpell(SpellID spell) const;
    // hero.obj OWNS both definitions (0x4dcac0 / 0x4dc320).
    std::basic_string<char, std::char_traits<char>, std::allocator<char> >
        get_luck_description() const;
    std::basic_string<char, std::char_traits<char>, std::allocator<char> >
        get_morale_description() const;
    int GetLuck(const hero* otherHero, bool on_cursed_ground,
                bool apply_limits) const;
    int GetMorale(const hero* otherHero, bool on_cursed_ground,
                  bool apply_limits) const;
    int MoraleIncreaseValue(int value);
    int LuckIncreaseValue(int value);
    int getSeerSkillRewardValue(int skill, int level);
    void reset_artifacts();
    int GiveRandomArtifact();
    int GetSpellDurationBonus() const;
    int GiveExperience(int howMuch, int bCheckLevel,
                       bool show_cap_window);
    void GiveResource(int whichRes, int howMuch);
    int GetVisibility() const;
    float GetMagicResistanceFactor() const;
    // The rest of the specialty factor family, all one shape (see the
    // note over GetOffenseFactor in src/Game/hero.cpp): 0x4e42b0 / 0x4e4310 /
    // 0x4e48b0 / 0x4e4920.
    float GetArcheryFactor() const;
    float GetEagleEyeChance() const;
    // 0x4e4840, claimed in hero.cpp - cmbtmgr's
    // CalculateGainedExperience (0x46a350) scales the whole award by it
    // with a single-precision fmul.
    float GetExperienceBonusFactor() const;
    int GetMysticismBonus() const;
    TAdventureObjectType getSpecialTerrainObjectType();
    long get_combat_speed_bonus() const;

    void obscure_cell();

    int GetMaxMana() const;
    // Original ViewStat is the ordinary hero.cpp:1709 body at 0x4d9990.
    void ViewStat(int whichStat, int isQuickView);
    int GiveSS(int iWhichSS, int iNumLevelsToGive);
    // The secondary-skill trio at 0x4e2210 / 0x4e2250 / 0x4e22d0; SetSS
    // dispatches to the other two, so all three need the declaration.
    void SetSS(int iWhichSS, int iLevelToSet);
    int TakeSS(int iWhichSS, int iNumLevelsToTake);
    int CreatureTypeCount(int creatureType);
    int GetNthSS(int iWhich);

    inline town* GetOccupiedTown();
    float GetSurrenderCostFactor() const;
    float GetOffenseFactor() const;
    float GetDefenseFactor() const;
    float GetIntelligenceFactor() const;
    float GetFirstAidFactor() const;

    void AdjustPrimarySkill(int skill, int amount);

    int GetPrimarySkill(int skill) const;

    void SetPrimarySkill(int skill, int amount);

    bool IsFlying(bool check_terrain) const;

    bool CanWalkOnWater(bool check_terrain) const;

    // Dreamcast declares IsDisguised here and never calls it; no native image has a
    // body.
    bool IsDisguised() const;
    int get_special_terrain() const;
    // Claimed in src/Game/hero.cpp (0x4e5760 / 0x4e5ff0); declared here so
    // ai_combat's inlined get_spell_damage / get_resurrection_value can
    // call them.
    long modify_spell_damage(SpellID spell, int damage, const class army* target_army) const;

    type_point get_target() const;

    float get_aggression() const;

    // Dreamcast declares set_aggression here and never calls it; no native image has a
    // body.
    void set_aggression();

    const type_artifact& get_artifact(TArtifactSlot slot) const;

    const type_artifact& get_backpack(long slot) const;
    TSkillMastery get_spell_level(SpellID spell, int magicTerrain) const;

    TSkillMastery get_spell_level(SpellID spell) const;

    long get_value_of_duration() const;

    long get_value_of_knowledge() const;

    long get_value_of_power() const;

    long get_value_of_spring() const;

    long get_value_of_well() const;

    bool is_in_spellbook(SpellID spell) const;

    void set_value_of_duration(long arg);

    void set_value_of_knowledge(long arg);

    void set_value_of_power(long arg);

    void set_value_of_spring(long arg);

    void set_value_of_well(long arg);
    TSkillMastery GetSpellSchoolLevel(TSpellSchool school_mask,
                                      int magicTerrain) const;

    TSkillMastery GetSpellSchoolLevel(TSpellSchool school_mask) const;
    TSpellSchool GetHighestSchool(TSpellSchool school_mask) const;

    bool SpellIsAvailable(int spell) const;
    int GetManaCost(int iWhichSpell, const class armyGroup* enemy,
                    int magicTerrain) const;

    int GetManaCost(int iWhichSpell) const;
    float get_combat_value_modifier() const;

    bool HasArmy(TCreatureType type) const;

    int GetExperienceIncrement() const;

    TSkillMastery get_secondary_skill(TSecondarySkill skill) const;
    float GetNecromancyFactor(bool apply_limit) const;
    int GetHeroSpellBonus(SpellID spell_id, int target_level, int value) const;

    bool IsMale() const;
    TCreatureType getNecromancyCreature();
    const char* getBiography();
    bool hasCombinationArtifactComponents(int combination);
    // 0x4dbf30, the two-argument member of the combination family:
    // strips every worn component of `combination` (plus whatever sits
    // in `slot`) and equips the assembled artifact. Name provisional.
    bool assembleCombinationArtifact(int combination, long slot);
    // 0x4dc100, the family's NOTIFIER: called after a slot changes, it
    // records the assembled combination the artifact belongs to, or -
    // when every component of a combination is now worn - offers the
    // assembly through a NormalDialog and calls hero::assembleCombinationArtifact on yes.
    // Name provisional.
    void offerCombinationArtifactAssembly(long slot);
    boat* find_summonable_boat() const;
    void PlaceInMap(int iPlayer, type_point point, bool reset_flags);
    void loadUnversioned(TAbstractFile* infile);
    int load(TAbstractFile* infile, int saveVersion);
    int save(TAbstractFile* outfile);

};
// sizeof(hero) == 1170 (0x492), byte-proven THREE independent ways:
//   - the save walk at 0x4be841 runs `lea edi,[gpGame+0x21620]` and
//     then `add edi,0x492` / `inc eax` / `cmp eax,0x9c` / `jb` - a
//     156-iteration stride-0x492 sweep of the hero array, which pins
//     the element size and the array bound in one loop;
//   - five town.obj bodies index `gpGame + 0x21620 + 1170*id` with the
//     shl 6 / add / lea x8 / lea x2 chain (65*9*2 == 1170);
//   - two `push 0x492` / `call operator new` sites at 0x4af225 and
//     0x4af26c, each immediately followed by `call hero::hero`.
// 0x548 is army, not hero: it has ZERO `operator new` sites image-wide.
SIZE(hero, 0x492);

// Header inline at E:\gamedcs\Hero.h:634; Dreamcast calls it from both
// hero-screen functions and the combat sub-window update, and Complete
// inlines those sites.
DC_ADDRESS(0x0669fc, 0x3c)
DC_LOC(634, 2)
inline int hero::GetMaxMana() const
{
    return static_cast<int>(
        GetPrimarySkill(ePriSkillKnowledge) * 10 * GetIntelligenceFactor());
}

// Hero.h source helpers called by Dreamcast and inlined in Complete's
// AI_AttemptMove and cursor movement family. check_terrain is honored by
// the Hero.h:645/654 can_land call.
DC_ADDRESS(0x01fbdc, 0x98)
DC_LOC(641, 6)
inline bool hero::IsFlying(bool check_terrain) const
{
    return !(flags & HERO_FLAG_IN_BOAT)
        && (flightLevel != eMasteryInvalid || IsWieldingArtifact(eArtifactAngelWings))
        && (!check_terrain || !can_land());
}

DC_ADDRESS(0x01fc74, 0x98)
DC_LOC(650, 6)
inline bool hero::CanWalkOnWater(bool check_terrain) const
{
    return !(flags & HERO_FLAG_IN_BOAT)
        && (waterWalkLevel != eMasteryInvalid || IsWieldingArtifact(eArtifactBootsOfLevitation))
        && (!check_terrain || !can_land());
}

// Dreamcast emits this header helper from
// overview.obj; ProcessIconSelect inlines it and keeps the
// get_obscured_town call.
DC_ADDRESS(0x10a1f8, 0x18)
DC_LOC(664, 2)
inline town* hero::GetOccupiedTown()
{
    return get_obscured_town();
}

// The floor is an if/return pair (DC hero.h:677 opens it). VC6 emits
// the same setge for the ternary, but only the branch form lets an
// inlined loop caller (TBottomViewHero, TQuickHeroWindow) replace the
// `skill >= 2` test with its own induction cursor.
VA(0x005bde40, 0x31)  // exact body + sole caller above
DC_ADDRESS(0x02c668, 0x28)
DC_LOC(669, 9)
inline int hero::GetPrimarySkill(int skill) const
{
    if (stats[skill] > 99)
        return 99;
    if (stats[skill] > 0)
        return stats[skill];
    if (skill >= ePriSkillPower)
        return 1;
    return 0;
}

DC_ADDRESS(0x01fd0c, 0x24)
DC_LOC(682, 3)
inline void hero::obscure_cell()
{
    type_obscuring_object::obscure_cell(HERO, id);
}

// DC-attested header inline (E:\gamedcs\hero.h:687, params `skill` and
// `amount` both T_INT4). combatManager::DoVictory hands it three
// combatManager ints; the int parameter is why each is loaded as a dword
// before the byte store.
DC_ADDRESS(0x070a1c, 0x10)
DC_LOC(687, 5)
inline void hero::SetPrimarySkill(int skill, int amount)
{
    stats[skill] = amount;
}

// `?AdjustPrimarySkill@hero@@QAAXHH@Z`, a Hero.h inline the Dreamcast
// build calls out of line. The DC line table for
// advManager::DoEventLibrary (source lines 2120..2123) shows FOUR separate
// statements resolving to this decoration: the Library of
// Enlightenment's four +2 awards are four calls in the source, not four
// `stats[i] += 2` expressions. No clamp - the byte read-modify-write is
// all there is.
DC_ADDRESS(0x063a30, 0x12)
DC_LOC(695, 4)
inline void hero::AdjustPrimarySkill(int skill, int amount)
{
    stats[skill] += amount;
}

// The header helper used by GetManaCost's own-stack discount
// (armyGroup::IsMember).
DC_ADDRESS(0x0d58f8, 0x1c)
DC_LOC(702, 2)
inline bool hero::HasArmy(TCreatureType type) const
{
    return heroArmy.IsMember(type);
}

DC_ADDRESS(0x023058, 0x34)
DC_LOC(707, 2)
inline int hero::GetManaCost(int iWhichSpell) const
{
    return GetManaCost(
        iWhichSpell, NULL,
        get_special_terrain());
}

// Complete's two-argument member accepts the terrain id so the four
// expansion magic terrains remain distinct from Magic Plains.
DC_ADDRESS(0x0d5914, 0x30)
DC_LOC(712, 2)
inline TSkillMastery hero::GetSpellSchoolLevel(TSpellSchool school_mask) const
{
    return GetSpellSchoolLevel(school_mask, get_special_terrain());
}

DC_ADDRESS(0x02308c, 0x30)
DC_LOC(718, 2)
inline TSkillMastery hero::get_spell_level(SpellID spell) const
{
    return get_spell_level(spell, get_special_terrain());
}

// Dreamcast retains this header helper as a
// standalone inline body; Complete stores the resolved sex on the live
// hero and inlines this test at its spells.cpp caller.
DC_ADDRESS(0x1581a0, 0x18)
DC_LOC(724, 2)
inline bool hero::IsMale() const
{
    return m_sex == 0;
}

// DC-attested inline accessor (ai_combat.h roster); inlined in
// AI_value_of_combat.
DC_ADDRESS(0x02c690, 0x8)
DC_LOC(960, 2)
inline float hero::get_aggression() const
{
    return aggression;
}

// LF_MFUNCTION returns const type_artifact&, with TArtifactSlot as the
// equipped-slot domain. UI-decoded indices convert to that domain at use.
DC_ADDRESS(0x027e8c, 0x10)
DC_LOC(965, 2)
inline const type_artifact& hero::get_artifact(TArtifactSlot slot) const
{
    return equipped[slot];
}

DC_ADDRESS(0x027e9c, 0x10)
DC_LOC(970, 2)
inline const type_artifact& hero::get_backpack(long slot) const
{
    return backpack[slot];
}

// Dreamcast keeps this const header wrapper as a
// separate public; Complete inlines it at each use.
DC_ADDRESS(0x002e60, 0x1c)
DC_LOC(976, 2)
inline int hero::GetExperienceIncrement() const
{
    return GetExperienceIncrement(Level);
}

// Dreamcast records this exact typed boundary;
// the byte-backed skillLevel array is widened by the inline return.
DC_ADDRESS(0x037db4, 0x10)
DC_LOC(981, 2)
inline TSkillMastery hero::get_secondary_skill(TSecondarySkill skill) const
{
    // skillLevel is the packed byte-backed persistence array.  The
    // original typed facade necessarily widens that stored ordinal back
    // into its CodeView-proven enum domain at this boundary.
    return TSkillMastery(SSLevel[skill]);
}

// SetHeroContext preserves this header-inline
// helper in source; inlined in SetHeroContext and move_hero.
DC_ADDRESS(0x01fd30, 0x60)
DC_LOC(986, 3)
inline type_point hero::get_target() const
{
    return type_point(targetX, targetY, targetZ);
}

// DC hero.h:991 and the class signature record the const
// long-returning duration accessor used by AI reward valuation.
DC_ADDRESS(0x037dc4, 0x8)
DC_LOC(991, 2)
inline long hero::get_value_of_duration() const
{
    return value_of_duration;
}

DC_ADDRESS(0x037dcc, 0x8)
DC_LOC(996, 2)
inline long hero::get_value_of_knowledge() const
{
    return value_of_knowledge;
}

// Dreamcast hero.h:1001/1006; both one-field accessors are inlined in
// get_skill_value.
DC_ADDRESS(0x037dd4, 0x8)
DC_LOC(1001, 2)
inline long hero::get_value_of_power() const
{
    return value_of_power;
}

// DC hero.h:1006/1011; each is one cached-value load, inlined in the
// philai callers.
DC_ADDRESS(0x114b88, 0x8)
DC_LOC(1006, 2)
inline long hero::get_value_of_spring() const
{
    return value_of_spring;
}

DC_ADDRESS(0x114b90, 0x8)
DC_LOC(1011, 2)
inline long hero::get_value_of_well() const
{
    return value_of_well;
}

// DC hero.h:1016: a source-visible header inline.
DC_ADDRESS(0x037ddc, 0x10)
DC_LOC(1016, 2)
inline bool hero::is_in_spellbook(SpellID spell) const
{
    return in_spellbook[spell];
}

// Dreamcast keeps these five source-visible setter boundaries; inlined in
// AI_set_hero_bonuses.
DC_ADDRESS(0x114b98, 0x8)
DC_LOC(1021, 2)
inline void hero::set_value_of_duration(long arg)
{
    value_of_duration = arg;
}

DC_ADDRESS(0x114ba0, 0x8)
DC_LOC(1026, 2)
inline void hero::set_value_of_knowledge(long arg)
{
    value_of_knowledge = arg;
}

DC_ADDRESS(0x114ba8, 0x8)
DC_LOC(1031, 2)
inline void hero::set_value_of_power(long arg)
{
    value_of_power = arg;
}

DC_ADDRESS(0x114bb0, 0x8)
DC_LOC(1036, 2)
inline void hero::set_value_of_spring(long arg)
{
    value_of_spring = arg;
}

DC_ADDRESS(0x114bb8, 0x8)
DC_LOC(1041, 2)
inline void hero::set_value_of_well(long arg)
{
    value_of_well = arg;
}

// DC-attested inline helper; inlined in SetShrineHelpText.
DC_ADDRESS(0x01fd90, 0x1a)
DC_LOC(1046, 3)
inline bool hero::SpellIsAvailable(int spell) const
{
    return available_spells[spell];
}

#pragma pack(pop)


// Dreamcast names this public aggregate and its retail producer preserves the
// exact layout: 21 land-speed entries, four Navigation masteries, then five
// movement bonuses. Complete keeps the Stables bonus in the preceding cell.
struct type_movement_constants {
public:
    int m_land[21];
    int m_sea[4];
    int m_equestriansGlovesBonus;
    int m_bootsOfSpeedBonus;
    int m_oceanGuidanceBonus;
    int m_seaCaptainsHatBonus;
    int m_lighthouseBonus;
};
SIZE(type_movement_constants, 0x78);
extern type_movement_constants move_constants;

// E:\gamedcs\hero.cpp:267
std::bitset<kNumSpells> markArtifactSpells(int artifactId);
int HeroView(int iHeroID, int bNoDismiss, int bAlreadyFaded,
             bool bQuickView);

// Retail hero-screen state. The first datum is an actual type_artifact:
// its adjacent dword is initialized to -1 by the same static initializer,
// and every artifact-drag path treats the pair as one artifact record.
// The second is the selected army slot used by the hero-screen message
// paths. Both spellings are role-derived because no retail symbols survive.
extern type_artifact holding_artifact;
extern int giHeroScreenSrcIndex;
// The hero on screen is hero.cpp's own static (g_currentHero there).
// HeroView stores GetLocalPlayer()->FindHero(gpCurrentHero->id) here before
// SetupHeroView. UpdateHeroLocator compares it with topHero + locator index.
extern int g_selectedHeroIndex;
// HeroView's second argument, stashed on entry (0x4e1809 stores EDX
// straight into this cell). SetupHeroView reads it as the "dismiss button
// stays dead" latch, a full DWORD. The name is role-derived from
// HeroView's own parameter and is PROVISIONAL.
extern int gbNoDismiss;
// HeroView's FIRST argument, stashed on entry beside the one above
// (0x4e1805 stores ECX straight into this cell). Role-derived from that
// parameter and PROVISIONAL for the same reason.
extern int iOrigHeroViewID;

// The vtable and destructor prove direct CAdvPopup inheritance. Complete
// carries nineteen equipped positions, one more than the DC TArtifactSlot
// roster; keep the refresh argument as the retail-proven ordinal index.
class THeroScreenWindow : public CAdvPopup {
public:
    enum EArtifactSlotBounds {
        ARTIFACT_SLOT_FIRST = 0,
        ARTIFACT_SLOT_COUNT = kNumArtifactSlots + 1
    };
    // The hero screen's widget ids, as UpdateHeroScreenStatusBar's switch
    // surfaces them in message::codeY. Decoded from the three dispatch
    // nodes at 0x4db682 / 0x4dba4f / 0x4dbbb0 and their byte-index and
    // jump tables at 0x4dbce4 / 0x4dbcbc / 0x4dbd58. Enumerated
    // exhaustively even across consecutive runs, the
    // TCombatOptionsWindow::*_ID precedent - and required, because raw
    // hex `case` labels trip the magic-case-label cleanliness floor.
    // The three label/value/icon triplets are told apart by what
    // SetupHeroView writes into them (the specialty icon frame is the hero
    // id, the experience and mana values are formatted there) and by the
    // WindowHandler arm each triplet shares (specialty text, experience and
    // spell-point dialogs). The buttons' roles follow from their handlers and
    // hotkeys: Q quest log, D dismiss, L/T formation, and the tactics toggle
    // SetupHeroView enables only for a hero with Battle Tactics.
    enum EHeroScreenWidgetId {
        ARTIFACT_SLOT_0_ID = 0x02,  ARTIFACT_SLOT_1_ID,  ARTIFACT_SLOT_2_ID,
        ARTIFACT_SLOT_3_ID,  ARTIFACT_SLOT_4_ID,  ARTIFACT_SLOT_5_ID,
        ARTIFACT_SLOT_6_ID,  ARTIFACT_SLOT_7_ID,  ARTIFACT_SLOT_8_ID,
        ARTIFACT_SLOT_9_ID,  ARTIFACT_SLOT_10_ID, ARTIFACT_SLOT_11_ID,
        ARTIFACT_SLOT_12_ID, ARTIFACT_SLOT_13_ID, ARTIFACT_SLOT_14_ID,
        ARTIFACT_SLOT_15_ID, ARTIFACT_SLOT_16_ID, ARTIFACT_SLOT_17_ID,
        ARTIFACT_SLOT_18_ID,
        BACKPACK_SLOT_0_ID = 0x28, BACKPACK_SLOT_1_ID, BACKPACK_SLOT_2_ID,
        BACKPACK_SLOT_3_ID, BACKPACK_SLOT_4_ID,
        PORTRAIT_ID = 0x2d,
        PRIMARY_SKILL_0_ID = 0x32, PRIMARY_SKILL_1_ID, PRIMARY_SKILL_2_ID,
        PRIMARY_SKILL_3_ID,
        ARMY_SLOT_0_ID = 0x44, ARMY_SLOT_1_ID, ARMY_SLOT_2_ID,
        ARMY_SLOT_3_ID, ARMY_SLOT_4_ID, ARMY_SLOT_5_ID, ARMY_SLOT_6_ID,
        // The two backpack pagers, byte-proven by WindowHandler: its
        // WIDGET_DESELECT arms for these two ids expand
        // rotate_backpack_left / rotate_backpack_right respectively.
        BACKPACK_SCROLL_LEFT_ID = 0x4d, BACKPACK_SCROLL_RIGHT_ID = 0x4e,
        SKILL_ICON_FIRST_ID  = 0x4f, SKILL_ICON_LAST_ID  = 0x56,
        SKILL_NAME_FIRST_ID  = 0x57, SKILL_NAME_LAST_ID  = 0x5e,
        SKILL_LEVEL_FIRST_ID = 0x5f, SKILL_LEVEL_LAST_ID = 0x66,
        SPECIALTY_LABEL_ID = 0x6b, EXPERIENCE_LABEL_ID = 0x6c,
        MANA_LABEL_ID = 0x6d,
        EXPERIENCE_TEXT_ID = 0x70, MANA_TEXT_ID = 0x71,
        STATUS_BAR_BORDER_ID = 0x72,
        STATUS_BAR_ID = 0x73,
        MORALE_ID = 0x74,
        LUCK_ID = 0x75,
        SPECIALTY_ICON_ID = 0x76, EXPERIENCE_ICON_ID = 0x77,
        MANA_ICON_ID = 0x78,
        FORMATION_LOOSE_ID = 0x7a, FORMATION_TIGHT_ID = 0x7c,
        TACTICS_ID = 0x7e,
        // The split button: its deselect arm arms divideStatus,
        // under which an army-slot click splits the selected stack.
        SPLIT_ID = 0x7f,
        QUEST_LOG_ID = 0x80,
        DISMISS_ID = 0x81,
        SPECIALTY_TEXT_ID = 0x8b,
        // The eight hero locators down the right edge. WindowHandler's
        // second jump table routes exactly 0x82..0x89 to one arm that
        // indexes the local player's hero list by `topHero + (codeY -
        // 0x82)`, and SetupHeroView's own locator loop runs 0..7.
        HERO_LOCATOR_0_ID = 0x82, HERO_LOCATOR_1_ID, HERO_LOCATOR_2_ID,
        HERO_LOCATOR_3_ID, HERO_LOCATOR_4_ID, HERO_LOCATOR_5_ID,
        HERO_LOCATOR_6_ID, HERO_LOCATOR_7_ID,
        EXIT_ID = 0x7800
    };
    // The "no army slot selected" sentinel gHeroScreenArmySlot carries.
    enum { HERO_SCREEN_NO_ARMY_SLOT = -1 };
    // Constructor-initialized hero-list scroll origin. Locator i displays
    // localPlayer->heroes[topHero + i].
    int m_topHero;  // +0x60
    // +0x64. Retail constructor 0x4de7e6 reads the vector end, then
    // dereferences end-1 before the first widget push. The base constructors
    // do not populate the vector, so this does not establish a background
    // or last-base-widget role. Keep the semantic name unresolved.
    widget* m_field64;
    THeroScreenWindow();
    virtual ~THeroScreenWindow();
    virtual int WindowHandler(struct message& msg);
    void update_slot(TArtifactSlot slot);
    void update_all_slots();
    void HeroMessageUpdate(char* cText);
    void UpdateHeroScreenStatusBar(struct message* msg);
    void UpdateHeroLocator(int iWhich);
    void UpdateHeroLocators();
    // 0x4e1a50, thiscall with no arguments and NOT virtual (absent from
    // vtable 0x63eae8). It dereferences no THeroScreenWindow member at
    // all - `this` only ever feeds member calls - so the layout above
    // needs nothing for it.
    void SetupHeroView();
    virtual int ExitDialog(struct message& msg);
};
SIZE(THeroScreenWindow, 0x68);

// The live hero-screen window. HeroView (0x4e1800) stores its
// `new THeroScreenWindow` result here (0x4e181c) before calling
// SetupHeroView, and every hero-screen updater in this compiland
// broadcasts through it - 49 retail references, all inside hero.obj's
// hero-screen block plus hero::hero's clear. Spelling role-derived; no
// public symbol survives for it.
extern THeroScreenWindow* heroWin;
// Retail 0x698a44, the hero screen's split mode: the SPLIT button raises
// it and the army-slot arms clear it once they have split. HeroView
// clears it on entry; the army repaint at 0x4d97f0 uses it to mark empty
// slots and stacks of the same type as split targets.
extern int divideStatus;

#endif  /* HOMM3_HERO_H */
