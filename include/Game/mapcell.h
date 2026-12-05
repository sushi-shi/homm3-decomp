#ifndef HOMM3_MAPCELL_H
#define HOMM3_MAPCELL_H

#include "playercount.h"
#include "va.h"
#include "objectmask.h"

#include <string>
#include <vector>

#include "artifact.h"
#include "domains.h"
#include "herospec.h"
#include "primaryskill.h"
#include "secondaryskill.h"
#include "terrain_type.h"
#include "town.h"

class BlackBoxData;
struct type_creature_bank;
struct type_university;
struct tagRECT;

class CObject;

#include "adventureobjecttype.h"

// The save-version <25 extra-info layouts read by mapcell.cpp's retail-only
// compatibility pass. They are published by the Dreamcast CodeView record;
// the pass writes the converted fields through NewmapCell's current typed
// extra-info members.
struct LegacyArtifactInfo {
public:
    signed long m_price : 4;
    TCreatureType m_guard : 8;
    EGameResource m_resourcePrice : 4;
    unsigned long m_guardQty : 15;
    unsigned long m_custom : 1;
};

struct LegacySkeletonInfo {
public:
    unsigned long m_id : 5;
    unsigned long m_unused : 1;
    unsigned long m_artifact : 7;
    unsigned long m_hasTreasure : 1;
    unsigned long m_tail : 18;
};

struct LegacyMonsterInfo {
public:
    unsigned long m_qty : 12;
    signed long m_disposition : 5;
    unsigned long m_neverFlee : 1;
    unsigned long m_dontGrow : 1;
    unsigned long m_index : 12;
    unsigned long m_custom : 1;
};

struct LegacyPyramidInfo {
public:
    unsigned long m_guarded : 1;
    unsigned long m_unused : 3;
    unsigned long m_visitedBits : 8;
    signed long m_spell : 8;
    unsigned long m_tail : 12;
};

struct LegacyTreasureInfo {
public:
    signed long m_artifact : 8;
    unsigned long m_isArtifact : 1;
    unsigned long m_goldAmount : 4;
    unsigned long m_tail : 19;
};

struct LegacyWagonInfo {
public:
    unsigned long m_resourceAmount : 5;
    unsigned long m_visitedBits : 8;
    unsigned long m_full : 1;
    unsigned long m_hasArtifact : 1;
    TArtifact m_artifact : 8;
    EGameResource m_resource : 4;
    unsigned long m_tail : 5;
};

struct LegacyTombInfo {
public:
    unsigned long m_full : 1;
    unsigned long m_unused : 4;
    unsigned long m_visitedBits : 8;
    signed long m_artifact : 8;
    unsigned long m_tail : 11;
};

struct ShipyardInfo {
public:
    enum { NO_BOAT = 0xff };
    // Original Dreamcast ShipyardInfo bit-fields.
    signed int owner : 8;
    unsigned int boatX : 8;
    unsigned int boatY : 8;
    unsigned int unused : 8;
};
SIZE(ShipyardInfo, 4);

// The wandering-monster arm of the cell's extra-info dword. The Dreamcast
// publishes the arm (`ExtraInfoUnion::MonsterInfo monster_info`) and all
// six member names - qty, disposition, never_flee, dont_grow, index,
// custom - and advManager::DoWanderingMonsterResult (0x4a7740) fixes every
// position and signedness against retail:
//   * bits 0..11  UNSIGNED qty                `and ebx, 0xfff`
//   * bits 12..16 SIGNED disposition          `shl esi,0xf / sar esi,0x1b`
//   * bit  17     never_flee                  `test dword [esi], 0x20000`
//   * bit  18     dont_grow                   (named by the DC, unread here)
//   * bits 19..26 index                       `shr eax,0x13 / and eax,0xff`
//   * bit  31     custom                      `shr edx,0x1f / test dl,1`
// Dreamcast's older index is 12 bits. Complete uses an eight-bit index and
// clears the intervening four bits explicitly; Windows readMonsterData's
// 0x87fbffff mask and Mac code0+0x123e64..0x123e6c prove that clearing.
// Native Mac readMonsterData keeps the same numeric bit positions: qty at
// word bits 0..11 (halfword +2), disposition at 12..16, and custom at 31.
// CodeWarrior's default bitfield direction differs; scope its supported
// layout setting to this numeric extra-info view. Other cell flags use the
// default Mac direction. The declaration and Windows layout stay unchanged.
#if defined(__MWERKS__)
#pragma reverse_bitfields on
#endif
struct MonsterInfo {
public:
    unsigned long qty : 12;
    signed long disposition : 5;
    unsigned long never_flee : 1;
    unsigned long dont_grow : 1;
    unsigned long index : 8;
    // The weekly growth's fraction in sixteenths of a creature: PerWeek
    // grows (m_qty << 4) + this by a tenth and keeps the low four bits.
    unsigned long m_growthRemainder : 4;
    unsigned long custom : 1;
};
#if defined(__MWERKS__)
#pragma reverse_bitfields off
#endif
SIZE(MonsterInfo, 4);

// The treasure chest's arm. advManager::DoEventTreasure (0x4a6520) fixes
// three lanes: a SIGNED ten-bit artifact id at bits 0..9 (`shl eax,0x16 /
// sar eax,0x16`), the "this chest holds an artifact" flag at bit 10 (`shr
// ecx,0xa / test cl,1`) and a four-bit UNSIGNED gold count at bits 11..14
// (`shr eax,0xb / and eax,0xf`) in units of 500. Dreamcast CodeView
// (0x2da5) names the three lanes artifact, is_artifact and gold_amount;
// Complete widens its eight-bit artifact to ten bits.
struct TreasureInfo {
public:
    signed long artifact : 10;
    unsigned int is_artifact : 1;
    unsigned int gold_amount : 4;
};
SIZE(TreasureInfo, 4);

// The scholar's arm - four lanes, one per award kind plus the selector.
// advManager::DoEventScholar (0x4a4dc0) reads every one of them SIGNED:
// the award at bits 0..2 (`shl ecx,0x1d / sar ecx,0x1d`), the primary
// skill at bits 3..5 (`shl edi,0x1a / sar edi,0x1d`), the secondary skill
// at bits 6..12 (`shl eax,0x13 / sar eax,0x19`) and the spell at bits
// 13..22 (`shl eax,9 / sar eax,0x16`). Only ONE of the three payload lanes
// is ever read on a given visit, which is what the award selects.

enum ScholarAwards {
    const_scholar_primary_skill = 0,
    const_scholar_secondary_skill = 1,
    const_scholar_spell = 2
};

// Dreamcast CodeView (0x2f83) names the lanes award_type, primary_skill,
// secondary_skill and spell.
struct ScholarInfo {
public:
    signed long award_type : 3;
    signed long primary_skill : 3;
    signed long secondary_skill : 7;
    signed long spell : 10;
};
SIZE(ScholarInfo, 4);

// The shrine's arm, and the only lane of it any retail body writes.
// readObject's (0x502e00) SHRINE1/2/3 arm sign-extends the stream byte
// (`movsx ecx, byte`), masks it to ten bits and shifts it thirteen up,
// clearing the same window first (`and edx, 0xff801fff`) - a SIGNED ten-bit
// field at bits 13..22, which is bit-for-bit where ScholarInfo puts its own
// `spell`. Carried as its own arm rather than borrowed from the scholar's:
// the two objects share a lane, not a record. Dreamcast CodeView (0x2f8d)
// names the lanes below the spell unused and visited_bits.
struct ShrineInfo {
public:
    unsigned int unused : 5;
    unsigned int visited_bits : 8;
    signed long spell : 10;
};
SIZE(ShrineInfo, 4);

// MapCell.h's artifact-price domain, published in full by Dreamcast.  It
// lives beside MapArtifactInfo rather than in events.h: the enum is part of
// the packed map-cell representation and is also the return type of
// ExtraInfoUnion::GetArtifactPrice.
enum ArtifactPrices {
    const_free_artifact = 0,
    const_artifact_costs_2000 = 1,
    const_artifact_requires_wisdom = 2,
    const_artifact_requires_leadership = 3,
    const_artifact_costs_2500 = 4,
    const_artifact_costs_3000 = 5,
    const_artifact_defended = 6
};

// events.obj needs the plain packed dword arm plus the object views its
// reconstructed handlers actually read. Keeping this narrow avoids
// importing the remaining eighteen bitfield views into its TU.

// do_event_water_wheel (0x4a7de0) loads bits 0..4 with `mov al,[cell] /
// and eax,0x1f`, multiplies the result by 500 and clears the same bits
// again with `and al,0xe0` after paying - an UNSIGNED five-bit count of
// 500-gold units. Dreamcast CodeView (0x2fa0): amount, visited_bits.
struct WaterWheelInfo {
public:
    unsigned int amount : 5;
    unsigned int visited_bits : 8;
};
SIZE(WaterWheelInfo, 4);

// do_event_windmill (0x4a7fc0) reads a SIGNED four-bit resource id at
// bits 0..3 (`shl eax,0x1c / sar eax,0x1c`) and an UNSIGNED four-bit
// amount at bits 13..16 (`shr esi,0xd / and esi,0xf`); the payout
// clears both with `and eax,0xfffe1ff0` and re-inserts the resource.
// Dreamcast CodeView (0x2fa4): resource, unused:1, visited_bits:8, amount.
struct WindMillInfo {
public:
    EGameResource resource : 4;
    unsigned int unused : 1;
    unsigned int visited_bits : 8;
    unsigned int amount : 4;
};
SIZE(WindMillInfo, 4);

// DoEventLeanTo (0x4a31a0) reads a five-bit id at bits 0..4 (`mov al,
// [cell] / and eax,0x1f`), an UNSIGNED four-bit amount at bits 6..9 and
// an UNSIGNED four-bit resource id at bits 10..13 (`shr eax,N / and
// eax,0xf` both times). Emptying the lean-to rewrites all three fields at
// once - `and eax,0xffffc020 / or eax,id` - which is what pins bit 5 as
// nobody's. Dreamcast CodeView LeanToInfo (0x2f76) names the four lanes.
struct LeanToInfo {
public:
    unsigned int id : 5;
    unsigned int unused : 1;
    unsigned int amount : 4;
    unsigned int resource : 4;
};
SIZE(LeanToInfo, 4);

// DoEventMagicSpring (0x4a3590) shares the same id lane and carries one
// "still full" bit at 6 (`shr eax,6 / test al,1`); drinking clears it
// alone (`and dword ptr [cell], 0xffffffbf`).
// Dreamcast CodeView MagicSpringInfo (0x2f78).
struct MagicSpringInfo {
public:
    unsigned int id : 5;
    unsigned int unused : 1;
    unsigned int full : 1;
};
SIZE(MagicSpringInfo, 4);

// DoEventMysticalGarden (0x4a3bc0) shares the id lane but puts a SIGNED
// four-bit resource at bits 6..9 (`shl edi,0x16 / sar edi,0x1c`) and a
// one-bit "still full" flag at bit 10 (`shr eax,0xa / test al,1`);
// emptying it clears that bit alone (`and ah,0xfb`).
// Dreamcast CodeView MysticGardenInfo (0x2f7b).
struct MysticGardenInfo {
public:
    unsigned int id : 5;
    unsigned int unused : 1;
    EGameResource resource : 4;
    unsigned int full : 1;
};
SIZE(MysticGardenInfo, 4);

// do_event_warrior_tomb (0x4a7c30) reads a ONE-BIT occupancy flag at bit 0
// (`test byte ptr [cell],1`) and a SIGNED ten-bit artifact id at bits
// 13..22 (`shl eax,9 / sar eax,0x16`); emptying the tomb clears bit 0
// alone (`and al,0xfe` over the whole dword), so the two lanes are
// separate fields rather than one packed value. Dreamcast CodeView TombInfo
// (0x2f9e): full, unused:4, visited_bits:8, artifact; Complete widens the
// artifact from eight to ten bits.
struct TombInfo {
public:
    unsigned int full : 1;
    unsigned int unused : 4;
    unsigned int visited_bits : 8;
    signed long artifact : 10;
};
SIZE(TombInfo, 4);

// do_event_witch_hut (0x4a8080) reads a SIGNED seven-bit secondary-skill
// id at bits 13..19 (`shl esi,0xc / sar esi,0x19`) and compares it with
// -1 - the all-ones encoding this header already names
// WitchHutNoSkillMask (0x000fe000), i.e. exactly these seven bits.
// Dreamcast CodeView WitchHutInfo (0x2fa7): unused, visited_bits, skill.
struct WitchHutInfo {
public:
    unsigned int unused : 5;
    unsigned int visited_bits : 8;
    signed long skill : 7;
};
SIZE(WitchHutInfo, 4);

// The Fountain of Fortune's luck tier, a SIGNED four-bit field at bits
// 13..16. DoEventFountain (0x4a2480) proves both ends of it: the value
// reads are `shl eax,0xf / sar eax,0x1c`, the signature of a signed
// bitfield at bit 13, and the range check that guards the jump table is
// `lea eax,[luck+1] / cmp eax,4 / ja`, i.e. a dense -1..3 domain.
// Dreamcast CodeView FountainOfFortuneInfo (0x2f5c): unused, visited_bits,
// luck_bonus.
struct FountainOfFortuneInfo {
public:
    unsigned int unused : 5;
    unsigned int visited_bits : 8;
    int luck_bonus : 4;
};
SIZE(FountainOfFortuneInfo, 4);

// Dreamcast CodeView MapIdInfo (0x2f59), the generic arm: the object's id,
// the eight-bit team-visibility lane SetCellVisited writes, and the custom
// treasure index. The visibility width is proven from the READER side:
// do_event_warrior_tomb's inlined PlayerKnowsCell narrows the AND to one
// byte (`mov ecx,[cell] / shr ecx,5 / test cl,al`), which is only legal
// because the field is exactly eight bits wide. readArtifactData's
// `(index | 0xfffff000) << 19` keeps the twelve-bit index and the custom
// bit in Complete.
struct MapIdInfo {
public:
    unsigned int id : 5;
    unsigned int visited_bits : 8;
    unsigned int unused : 6;
    unsigned int custom_index : 12;
    unsigned int custom : 1;
};
SIZE(MapIdInfo, 4);

// Dreamcast CodeView BlackBoxInfo (0x2f65): the BlackBoxList index of a
// Pandora's box; advManager::get_black_box (0x4a0c20) masks it to ten bits.
struct BlackBoxInfo {
public:
    unsigned int index : 10;
};
SIZE(BlackBoxInfo, 4);

// Dreamcast CodeView EventInfo (0x2f72). readEventData (0x5008b0) writes
// allow_player at bits 10..17, allow_computer at 18 and cancel_after_visit
// at 19 in Complete too.
struct EventInfo {
public:
    unsigned int index : 10;
    unsigned int allow_player : 8;
    unsigned int allow_computer : 1;
    unsigned int cancel_after_visit : 1;
};
SIZE(EventInfo, 4);

// Dreamcast CodeView CustomMapArtifactInfo (0x2f6e) and
// CustomSpellScrollInfo (0x2f91). readArtifactData (0x4ff120) and
// readSpellScrollData (0x4ff2f0) keep the index at bits 19..30, the custom
// flag at 31 and the scroll's spell in the low byte.
struct CustomMapArtifactInfo {
public:
    unsigned int unused : 19;
    unsigned int index : 12;
    unsigned int custom : 1;
};
SIZE(CustomMapArtifactInfo, 4);

struct CustomSpellScrollInfo {
public:
    unsigned int spell : 8;
    unsigned int unused : 11;
    unsigned int index : 12;
    unsigned int custom : 1;
};
SIZE(CustomSpellScrollInfo, 4);

// The Pyramid's guarded flag at bit 0 and signed eight-bit spell lane at
// bits 13..20. Retail's out-of-line set_pyramid merges the two bitfield
// assignments into one dword read-modify-write.
// The pyramid's arm. advManager::do_event_pyramid (0x4a4230) reads a
// one-bit guarded flag at bit 0 - as a plain byte test (`test byte
// ptr [cell],1`), which is what a bool-returning accessor over a bit-0
// field folds to - and a SIGNED eight-bit spell at bits 13..20 (`shl
// esi,0xb / sar esi,0x18`). Emptying it writes both at once: `and
// edx,0xffe01ffe / or edx,(spell & 0xff) << 0xd`, and that mask names the
// two lanes and nothing between them.
// Dreamcast CodeView (0x2d36): guarded, unused:4, visited_bits:8, spell.
struct type_pyramid_info {
public:
    unsigned long guarded : 1;
    unsigned long unused : 4;
    unsigned long visited_bits : 8;
    signed long spell : 8;
};
SIZE(type_pyramid_info, 4);

// DoEventWagon (0x4a69b0) packs five lanes into the one dword and the
// arm proves every width: an UNSIGNED five-bit resource amount at bits
// 0..4, read with a BYTE load because the field ends inside the first
// byte (`mov al,[cell] / and eax,0x1f`); a "still loaded" flag at bit 13
// and a "carries an artifact" flag at bit 14, both `shr / test cl,1`
// against the SAME cached dword; a SIGNED ten-bit artifact id at bits
// 15..24 (`shl eax,7 / sar eax,0x16`); and a SIGNED four-bit resource id
// at bits 25..28 (`shl esi,3 / sar esi,0x1c`). Emptying the wagon clears
// bit 13 alone - `and ah,0xdf` over the dword, the same one-byte
// read-modify-write SetGardenEmpty produces at bit 10.
// CodeView WagonInfo's six fields, the first four unsigned int.
// The linked artifact field type is unresolved, but its original getter and
// setter both name TArtifact. Complete widens that lane from 8 to 10 bits.
struct WagonInfo {
    unsigned int resource_amount : 5;
    unsigned int visited_bits : 8;
    unsigned int full : 1;
    unsigned int has_artifact : 1;
    TArtifact artifact : 10;
    EGameResource resource : 4;
};
SIZE(WagonInfo, 4);

// DoEventSkeleton (0x4a5480) - the Corpse, adventure object 22, whose
// per-player flag game.h already names DeadGuyFlags. Three lanes: a
// five-bit UNSIGNED item id at bits 0..4, read with a BYTE load
// (`mov cl,[cell] / and ecx,0x1f`); a SIGNED ten-bit artifact at bits
// 6..15 (`shl eax,0x10 / sar eax,0x16`); and the "still holds something"
// flag at bit 16 (`shr eax,0x10 / test al,1`). Bit 5 belongs to nobody,
// and the emptying write is what proves it: SetSkeleton folds its three
// stores into `and eax,0xfffeffe0 / xor eax,id / or eax,0xffc0`, a mask
// that spares bit 5 while clearing the id lane and bit 16, and an OR
// rather than a masked insert because the artifact is set to -1.
// Dreamcast CodeView SkeletonInfo (0x2f8b) uses unsigned int for id, unused
// and has_treasure; Complete widens and signs the intervening artifact lane.
struct SkeletonInfo {
public:
    unsigned int id : 5;
    unsigned int unused : 1;
    signed long artifact : 10;
    unsigned int has_treasure : 1;
};
SIZE(SkeletonInfo, 4);

// Dreamcast CodeView publishes all five MapArtifactInfo fields and their
// order. Complete retains that record but expands the guard lane from eight
// to nine bits for its larger creature domain; AI_value_of_event proves the
// resulting retail positions directly: signed price 0..3, signed guard
// 4..12, signed resource 13..16, a 14-bit guard count, and custom at bit 31.
struct MapArtifactInfo {
public:
    ArtifactPrices price : 4;
    TCreatureType guard : 9;
    EGameResource resource_price : 4;
    unsigned long guard_qty : 14;
    unsigned long custom : 1;
};
SIZE(MapArtifactInfo, 4);

// Original DC WiseTreePrices enum and WiseTreeInfo (LF_STRUCTURE 0x2f94).
// The id and visit fields occupy bits 0..4 and 5..12; RandomizeWiseTree
// writes them before the signed three-bit price at 13..15 (DC 4682..4684,
// Mac d685c..d688c). DoEventTreeOfKnowledge reads the same id through
// GetItemId and sign-extends the price in retail at 0x4a6710.
enum WiseTreePrices {
    const_tree_wants_nothing = 0,
    const_tree_wants_gold,
    const_tree_wants_gems,
    const_tree_price_count
};

struct WiseTreeInfo {
    unsigned int id : 5;
    unsigned int visited_bits : 8;
    WiseTreePrices price : 3;
};
SIZE(WiseTreeInfo, 4);

// DC type 0x2d41: unused:5, visited_bits:8, index:12, empty:1,
// all unsigned int. RandomizeEvents 5121..5123 clears visits, writes the
// index and clears empty separately. Mac 0xd75c4..0xd75d4 and the getter
// at 0x5fc0 retain numeric index bits 13..24 and empty bit 25.
#if defined(__MWERKS__)
#pragma reverse_bitfields on
#endif
struct type_creature_bank_info {
public:
    unsigned int unused : 5;
    unsigned int visited_bits : 8;
    unsigned int index : 12;
    unsigned int empty : 1;
};
SIZE(type_creature_bank_info, 4);

// DC type 0x2f7d: qty:19, index:12, custom:1. The RESOURCE arm in
// RandomizeEvents preserves the upper 13 bits while assigning qty;
// Mac 0xd7e44..0xd7e4c uses the same numeric low-19-bit lane.
struct CustomResourceInfo {
public:
    unsigned int qty : 19;
    unsigned int index : 12;
    unsigned int custom : 1;
};
SIZE(CustomResourceInfo, 4);
#if defined(__MWERKS__)
#pragma reverse_bitfields off
#endif

// Retail's university getter extracts bits 13..24 as a pool index.
// Dreamcast CodeView (0x2f96): unused, visited_bits, index.
struct type_university_info {
public:
    unsigned long unused : 5;
    unsigned long visited_bits : 8;
    unsigned long index : 12;
};
SIZE(type_university_info, 4);

// The sea chest's arm. advManager::DoEventSeaChest (0x4a5030) reads a
// SIGNED three-bit reward kind at bits 0..2 (`shl edi,0x1d / sar
// edi,0x1d`) and a SIGNED ten-bit artifact at bits 3..12 (`shl eax,0x13 /
// sar eax,0x16`) - the artifact lane starts one bit above the selector,
// where the scholar's payload lanes start six and thirteen bits up.
struct SeaChestInfo {
public:
    signed long reward : 3;
    signed long artifact : 10;
};
SIZE(SeaChestInfo, 4);

// CodeView LF_STRUCTURE 0x2fc4: ExtraInfoUnion is a four-byte struct
// with overlapping arms, not a union type. LF_CLASS 0x1a64 gives NewmapCell
// this public base at +0. Retail passes the cell pointer unchanged to
// SetCellVisited (0x4fbf90) and get_black_box (0x405de0).
struct ExtraInfoUnion {
public:
    // Dreamcast CodeView names every arm and their order; it has no campfire
    // arm (GetCampfireSize and GetCampfireResource shift extraInfo).
    union {
        unsigned long extraInfo;
        MapIdInfo item_id;
        FountainOfFortuneInfo fountain_of_fortune_info;
        ShipyardInfo shipyard_info;
        BlackBoxInfo black_box_info;
        MapArtifactInfo artifact_info;
        type_creature_bank_info creature_bank_info;
        CustomMapArtifactInfo custom_artifact_info;
        EventInfo event_info;
        LeanToInfo lean_to_info;
        MagicSpringInfo magic_spring_info;
        MonsterInfo monster_info;
        MysticGardenInfo mystic_garden_info;
        type_pyramid_info pyramid_info;
        CustomResourceInfo custom_resource_info;
        ScholarInfo scholar_info;
        SeaChestInfo sea_chest_info;
        SkeletonInfo skeleton_info;
        ShrineInfo shrine_info;
        CustomSpellScrollInfo custom_spell_scroll_info;
        TreasureInfo treasure_info;
        WiseTreeInfo tree_info;
        type_university_info university_info;
        WagonInfo wagon_info;
        TombInfo tomb_info;
        WaterWheelInfo water_wheel_info;
        WindMillInfo wind_mill_info;
        WitchHutInfo witch_hut_info;
    };
    bool IsCustomized() const;
    TCreatureType GetArtifactDefender() const;
    ArtifactPrices GetArtifactPrice() const;
    bool IsDefendedArtifact() const;
    enum EGameResource GetArtifactResourceCost() const;
    // Dreamcast declares these creature-bank, lean-to, tree and university
    // members at these places in the class record and never calls them; no
    // native image has a body.
    short GetBankBalance() const;
    short GetBankGuardCount() const;
    BlackBoxData* get_black_box() const;
    short GetCampfireSize() const;
    enum EGameResource GetCampfireResource() const;
    type_creature_bank& get_creature_bank() const;
    void clear_visited_bits();
    short GetItemId() const;
    short get_custom_index() const;
    bool PlayerKnowsCell(short player) const;
    void SetCellVisited(short player);
    void FillGarden(EGameResource resource);
    bool GardenIsFull() const;
    enum EGameResource GetGardenResource() const;
    void SetGarden(short id, EGameResource resource);
    void SetGardenEmpty();
    void ClearLeanTo();
    short GetLeanToAmount() const;
    EGameResource GetLeanToResource() const;
    void SetLeanTo(short id, short amount, EGameResource resource);
    bool MagicSpringIsFull() const;
    void FillMagicSpring(bool full);
    void SetMagicSpring(short id, bool full);
    ESpellId get_pyramid_spell() const;
    bool pyramid_is_guarded() const;
    void set_pyramid(bool guards, ESpellId newSpell);
    ScholarAwards GetScholarAward() const;
    TPrimarySkill GetScholarPrimarySkill() const;
    TSecondarySkill GetScholarSecondarySkill() const;
    SpellID GetScholarSpell() const;
    void SetScholar(ScholarAwards award, TPrimarySkill primary,
                    TSecondarySkill secondary, SpellID spell);
    int GetSeaChestReward() const;
    TArtifact GetSeaChestArtifact() const;
    ESpellId GetShrineSpell() const;
    bool SkeletonHasTreasure() const;
    // Dreamcast types the artifact return and the id parameter short; short
    // moves DoEventSkeleton (94.46%) and game::RandomizeEvents: Complete
    // passes ints.
    int GetSkeletonArtifact() const;
    void SetSkeleton(int id, bool hasTreasure, short artifact);
    TArtifact GetTreasureArtifact() const;
    short GetTreasureSize() const;
    bool TreasureIsArtifact() const;
    WiseTreePrices GetTreePrice() const;
    bool PlayerKnowsTree(short player) const;
    void SetTreeVisited(short player);
    long get_university_index() const;
    type_university* get_university() const;
    void EmptyWagon();
    short GetWagonAmount() const;
    TArtifact GetWagonArtifact() const;
    enum EGameResource GetWagonResource() const;
    bool WagonHasArtifact() const;
    bool WagonIsFull() const;
    void SetWagon(EGameResource resource, short amount);
    void SetWagon(TArtifact artifact);
    void empty_tomb();
    TArtifact get_tomb_artifact() const;
    unsigned char tomb_is_full() const;
    void set_tomb(TArtifact artifact);
    short get_wheel_gold() const;
    void set_wheel_gold(short amount);
    short get_windmill_amount() const;
    enum EGameResource get_windmill_resource() const;
    void set_windmill(enum EGameResource resource, short amount);
    TSecondarySkill get_witch_skill() const;
    void set_witch_skill(TSecondarySkill skill);
};
SIZE(ExtraInfoUnion, 4);

// MapCell.h owns the retained object record and runtime object type.
// DC CodeView supplies the three field names and order. Retail widens the
// STL string from 12 to 16 bytes, then proves the flag at +0x10 and the
// armyGroup at +0x14 in NewfullMap::saveTreasureData; 0x14 + 0x38 closes
// the independently proven 0x4c vector stride exactly. The three alignment
// bytes before Guardians stay implicit so generated copies skip them.
class TreasureData {
public:
    std::basic_string<char, std::char_traits<char>, std::allocator<char> > Message;
    unsigned char HasCustomGuardians;
    armyGroup Guardians;

    DC_ADDRESS(0x0f4790, 0x3c)
    DC_LOC(333, 1)
    TreasureData() : HasCustomGuardians(0) {}
};
SIZE(TreasureData, 0x4c);

// DC CodeView names every field in the derived record. Retail independently
// proves their +4-shifted offsets (its Dinkumware string/vector objects are
// four bytes wider than STLport's) through BlackBoxData's destructor.
// Preserve the CodeView TSecondarySkill/TSkillMastery member types.
// loadBlackBox widens each serialized byte into its four-byte enum slot.
struct SecondarySkillData {
public:
    TSecondarySkill type;
    TSkillMastery level;
};
SIZE(SecondarySkillData, 8);

class BlackBoxData : public TreasureData {
public:
    typedef std::vector<SecondarySkillData> TSecSkillList;
    typedef std::vector<TArtifact> TArtifactList;
    // DC types 0x2f4a/0x63be name TSpellList and public Spells as a vector
    // of enum SpellID. ESpellId owns that domain; the legacy SpellID alias
    // is int and would select a different vector specialization.
    typedef std::vector<ESpellId> TSpellList;

    unsigned char HasCustomTreasure;  // +0x4c
    int ExperienceBonus;  // +0x50
    int ManaBonus;  // +0x54
    char MoraleBonus;  // +0x58
    char LuckBonus;  // +0x59
    int ResQty[NUM_RESOURCES];  // +0x5c
    char PrimarySkillBonus[kNumPrimarySkills];  // +0x78
    TSecSkillList SecondarySkills;  // +0x7c
    // CodeView preserves vector<TArtifact> and vector<SpellID>.
    // loadBlackBox widens the serialized identifiers at the read boundary.
    TArtifactList Artifacts;  // +0x8c
    TSpellList Spells;  // +0x9c
    armyGroup Creatures;  // +0xac

    // loadBlackBoxList's resize temp proves the constructor: after the
    // TreasureData base and the three vectors have run their own, the only
    // remaining store is a zero into +0x4c.
    DC_ADDRESS(0x0f47cc, 0xf0)
    DC_LOC(364, 1)
    BlackBoxData() : HasCustomTreasure(0) {}

    // Implicit destructor; CodeView dc 0xf4bfc compgenx.
};
SIZE(BlackBoxData, 0xe4);

class TAbstractFile;

// Dreamcast CodeView supplies the shared member names. Retail widens the
// leading STL string to 16 bytes and adds ApplyToHuman before the DC-attested
// ApplyToComputer byte; TTimedEvent::Save/Load prove both bytes and every
// remaining offset, while saveTimedEventList closes the 0x34-byte stride.
// The alignment byte before FirstTime is deliberately implicit: naming it
// makes VC6's generated copies treat retail padding as a real member.
class TTimedEvent {
public:
    std::basic_string<char, std::char_traits<char>, std::allocator<char> > Message;
    int ResQty[NUM_RESOURCES];
    unsigned char PlayerFlags;
    unsigned char m_applyToHuman;
    unsigned char ApplyToComputer;
    unsigned short FirstTime;
    unsigned short Interval;
    // `ret 8`: the map file's format version is a second argument, gating
    // the apply-to-human flag at MAP_FORMAT_SHADOW_OF_DEATH (Load's save
    // version gate is 42).
    int Read(TAbstractFile* infile, int mapVersion);
    int Save(TAbstractFile* outfile);
    int Load(TAbstractFile* infile, int saveVersion);

};
SIZE(TTimedEvent, 0x34);

// DC CodeView names the derived town-event payload. Retail's four-byte-wider
// base shifts the three fields to +0x34/+0x38/+0x40; saveTownEventList proves
// those offsets, the seven-word generator band, and the 0x50-byte stride.
// Alignment before BuildBuildings and the tail rounding are likewise left
// implicit so generated copies do not copy padding bytes.
class TTownEvent : public TTimedEvent {
public:
    char TownNum;
    __int64 BuildBuildings;
    unsigned short generatorBonuses[7];

    // MapCell.h:400 in the DC roster - a header-inline default constructor.
    // loadTownEventList's resize temp proves its whole body: after the base
    // string is tidied it zeroes the eight bytes of BuildBuildings and
    // nothing else, TownNum and the generator band staying uninitialized.
    DC_ADDRESS(0x0f48d8, 0x30)
    DC_LOC(400, 1)
    TTownEvent() { BuildBuildings = 0; }
    // Complete forwards the additional version argument to the base reader.
    int Read(TAbstractFile* infile, int mapVersion);
    int Save(TAbstractFile* outfile);
    int Load(TAbstractFile* infile, int saveVersion);
};
SIZE(TTownEvent, 0x50);

struct TObjectType;
// Canonical Random declaration needed by CObject's inline construction.
int __fastcall Random(int min, int max);

class CObjectType {
public:
    // The DC field list names every member of this record - ImageName,
    // Width, Height, then the FOUR 48-cell masks PlacementMask,
    // PassableMask, ShadowMask, TriggerMask, then Type/Extra/IsUnderlay -
    // at DC offsets 0/12/13/16/24/32/40/48/52/56. Retail widens the leading
    // string from 12 to 16 bytes and every offset after it moves by four,
    // which saveObjectType then confirms one Write at a time.
    std::basic_string<char, std::char_traits<char>, std::allocator<char> >
        ImageName;
    // Dreamcast field list 0x309c records Width/Height as T_RCHAR.
    char Width;
    char Height;
    // +0x12..+0x13 is alignment before the first bitset.  Keep it implicit:
    // retail's generated assignment skips these bytes.
    std::bitset<OBJECT_MASK_CELLS> PlacementMask;
    std::bitset<OBJECT_MASK_CELLS> PassableMask;
    std::bitset<OBJECT_MASK_CELLS> ShadowMask;
    // Fourth 48-cell mask, byte-proven at +0x2c by FindTrigger. The prior
    // padding spelling incorrectly conflated it with shadowCells at +0x24.
    std::bitset<OBJECT_MASK_CELLS> TriggerMask;

    // Dreamcast retains an out-of-line copy; Complete inlines this header
    // helper at the view-world draw-cell test. DC's _getBitPos (spelling
    // proven) and Mac 0x127c38 (subfic 6-y, slwi 3, subf x, addi -1) both
    // compute the reversed-row form, TObjectType::_getBitPos's formula.
    DC_ADDRESS(0x01f958, 0x1a)
    MAC_ADDRESS(0x127c38, 0x14)
    DC_LOC(565, 1)
    static unsigned _getBitPos(unsigned x, unsigned y)
    {
        return (OBJECT_MASK_HEIGHT - y) * OBJECT_MASK_WIDTH - x - 1;
    }
    // Complete adds the conversion constructor at 0x506080. Its user
    // declaration suppresses implicit default construction, so C++98 needs
    // this written empty default for the existing resize temporaries.
    // DC class 0x309b has only generated default/copy constructors (0x103).
    CObjectType() {}
    // The table loader converts an existing record; no nullable source is
    // used. Const-reference ownership is inferred; DC lacks this overload.
    CObjectType(const TObjectType& source);  // 0x506080
    // +0x34, FOUR bytes and unchanged in layout, but not padding: the
    // default constructor CObjectType's `resize` temporary runs calls SIX
    // sub-constructors, and the sixth targets this slot through
    // std::bitset<10>::_Tidy at 0x506880 (`and eax,0x3ff` - _Trim with
    // 10 % 32 = 10), where the four masks above go through the
    // bitset<48> _Tidy at 0x4e66c0. `char pad_34[4]` emits five and cannot
    // produce the sixth. It also resolves the Dreamcast offset arithmetic:
    // DC's Type at 48 maps to retail 52 = 0x34, yet saveObjectType
    // byte-proves objectType at 0x38 - retail inserted one 4-byte member
    // the DC record does not have, and this is it.

    // Complete conversion copies TObjectType's recommended-terrain mask
    // here (Mac 0x128d44..0x128d6c). setObjectType uses it to choose a
    // terrain-appropriate template. Map serialization omits this cache.
    // Original member spelling is unknown.
    std::bitset<kNumTerrainTypes> m_recommendedTerrainMask;
    // loadObjectType stores one full dword at +0x38. A scalar preserves
    // that field and its single generated copy; no alternative view exists.
    TAdventureObjectType Type;
    int Extra;
    // Dreamcast IsUnderlay: the constructor copies TObjectType's
    // getBUnderlay() and DrawUnderlay draws exactly these objects.
    unsigned char IsUnderlay;
    // +0x41 remains implicit alignment, but retail's generated assignment
    // explicitly copies a word at +0x42; the old pad_41[3] hid that real
    // field and also made VC6 copy the otherwise-skipped +0x41 byte.
    unsigned short m_objectTypeIndex;
};
SIZE(CObjectType, 0x44);

// CodeView CObject records 0x30aa and 0x6401 both give the public
// ExtraInfoUnion base at +0, x/y/z at +4/+5/+6, TypeID at +8 and frameOffset
// at +0xa. Complete's readers/writers use the same payload and offsets.
class CObject : public ExtraInfoUnion {
public:
    unsigned char x;
    unsigned char y;
    unsigned char z;
    unsigned short TypeID;
    unsigned char frameOffset;
    void FindTrigger(int& result_x, int& result_y) const;
    // MapCell.cpp:1119/1131. Dreamcast publishes both members as const;
    // FindTrigger's AAH parameters are references, and get_trigger is the
    // source helper which retail expands into get_trigger_cell.
    type_point get_trigger() const;
    CObjectType* get_object_type_ptr() const;
    TAdventureObjectType get_type() const;

    // loadMapObjects' vector resize expands the distinct default ctor;
    // the recorded overload is not a five-argument ctor with defaults.
    DC_ADDRESS(0x0f4944, 0x60)
    DC_LOC(587, 5)
    CObject() : x(0xff), y(0xff), z(0xff), TypeID(0xffff)
    {
        extraInfo = 0xffffffff;
        frameOffset = static_cast<unsigned char>(Random(0, 255));
    }

    // game::InsertObject expands this coordinate/type/extra-info overload.
    DC_ADDRESS(0x0bc868, 0x74)
    DC_LOC(595, 5)
    CObject(unsigned char _x, unsigned char _y, unsigned char _z,
            unsigned short _type, unsigned long _extraInfo)
    {
        x = _x;
        y = _y;
        z = _z;
        TypeID = _type;
        extraInfo = _extraInfo;
        frameOffset = static_cast<unsigned char>(Random(0, 255));
    }
};
SIZE(CObject, 0xc);

// Stride 38 (0x26), byte-proven by game::get_cell's `*19` then `*2`
// address math. A 38-byte record cannot be 4-aligned, which is also how
// the 4-byte object-type field lands at the odd-dword offset 0x1e that
// find_magus_hut_value reads - hence the pack. The DC layout (36 B, an
// STLport vector at +16) does not transfer; only the fields a retail
// reader touches are named.
#pragma pack(push, 1)
class NewmapCell : public ExtraInfoUnion {
public:
    // The inherited extra-info dword occupies +0x00. Retail's arena and
    // shipyard readers use this same base address (0x4e53c0 / 0x4e53e0
    // and PlayerDead); the typed arms belong to ExtraInfoUnion above.
    // +0x04 and +0x08: two int allocation units of SIGNED 8-BIT
    // BITFIELDS. findpath's CalcTerrainCost
    // (0x4b1740) reads BOTH units as `mov eax, dword; shl eax, 0x18;
    // sar eax, 0x18` - a 32-bit load whose low byte is sign-extended,
    // which is what VC6 emits for a signed 8-bit bitfield at bit 0 of
    // an int unit and NOT what it emits for a `char` member (that
    // would be `movsx eax, byte`). The bit-0 field of the first unit
    // is the terrain id the old `terrain` byte named:
    // check_shipyard_square (town.obj 0x5c0c90) accepts a dock tile
    // only when it equals 8 and terrain.h's ten-mask permutation pins
    // Water at TTerrainType 8. Names and the six-way split are the
    // Dreamcast fieldlist's - GroundSet/GroundIndex/RiverSet/RiverIndex
    // all at DC offset 4, RoadSet/RoadIndex at DC offset 8 - and retail
    // corroborates the two the code reaches: GroundSet is the terrain
    // and RoadSet indexes findpath's four-entry road-row table.
    // The three tileset fields are enum bitfields. Dreamcast's bitfield
    // records for GroundSet, RiverSet and RoadSet (type 0x3e11, 0x3e13,
    // 0x3e15) name three distinct non-primitive base types where the three
    // index fields name int; the linker left such an index module-local, as
    // for the map records' artifact, spell, skill and resource fields
    // (MapArtifactInfo's guard and resource_price). In puzzlewindow's module
    // the same three indices type type_AI_puzzle_tile's terrain, river and
    // road, which its constructor assigns from these fields, and
    // CalcTerrainCost takes TRoadType and TTerrainType (DC 0x9f034), its
    // terrain local included. An enum bitfield is signed under VC6, so
    // Complete's sign-extending reads are unchanged.
    // The equality compare in check_shipyard_square stays a BYTE
    // compare through the bitfield: VC6 folds
    // `field == small_constant` on a byte-aligned 8-bit field into
    // `cmp byte ptr`, so the slice costs nothing there.
    TTerrainType GroundSet : 8;
    int GroundIndex : 8;
    TRiverType RiverSet : 8;
    int RiverIndex : 8;
    TRoadType RoadSet : 8;
    int RoadIndex : 8;
    // Dreamcast gives RoadSet/RoadIndex eight bits each in the unit at +8,
    // then starts cellFlags at +0xc. NH3API confirms that +0xa and +0xb are
    // unused. Retain the retail-proven int allocation unit.
    // Dreamcast CodeView record 0x6174 puts cellFlags and all thirteen
    // named bits at +0x0c. Retail reads the word in check_shipyard_square
    // and updates individual bits in readMapLayer.
    union {
        struct {
            unsigned short GroundFlippedHorizontal : 1;
            unsigned short GroundFlippedVertical : 1;
            unsigned short RiverFlippedHorizontal : 1;
            unsigned short RiverFlippedVertical : 1;
            unsigned short RoadFlippedHorizontal : 1;
            unsigned short RoadFlippedVertical : 1;
            unsigned short Passable : 1;
            unsigned short Animated : 1;
            unsigned short IsBlocked : 1;
            unsigned short IsBeachBorder : 1;
            unsigned short unused_bit : 1;
            unsigned short can_build_ship : 1;
            unsigned short is_trigger : 1;
        };
        unsigned short cellFlags;
    };
    // Retail mapcell.obj constructs and destroys a Dinkumware vector here.
    // Its empty allocator occupies +0x0e..+0x11 and its first/last/end
    // pointers are the three dwords at +0x12/+0x16/+0x1a. The four-byte
    // element stride is independently proven by the object renderers.

    // events.obj joins the view for advManager::EraseObj (0x4aabb0), which
    // walks this vector element by element looking for the object it is
    // erasing and then splices it out - `_First` at +0x12, `_Last` at
    // +0x16, a four-byte stride and the SIXTEEN-BIT objectIndex compare are
    // all in that one body.
    struct TObjectCell {
        // Dreamcast objectIndex / ObjectIndex: the two spellings denoted the
        // same unsigned word, not alternative representations.
        unsigned short ObjectIndex;
        signed char CellX : 4;
        signed char CellY : 4;
        char Height;

        CObject* get_object() const;
    };
    typedef std::vector<TObjectCell> TObjectCellList;
    TObjectCellList ObjectCellList;
    // loadMapLayer widens the serialized unsigned short into this enum.
    TAdventureObjectType type;  // +0x1e
    short objectIndex;  // +0x22
    short object_type_index;  // +0x24

    // The retained vector-construction callback belongs to this header body
    // (emitted in mapcell.obj after NewfullMap::Init).
    VA(0x004fd650, 0x3E)
    DC_ADDRESS(0x0f49a4, 0xac)
    MAC_ADDRESS(0x11f354, 0x80)
    DC_LOC(685, 16)
    NewmapCell()
    {
        GroundSet = eTerrainDirt;
        GroundIndex = 0;
        RiverSet = eRiverNone;
        RiverIndex = 0;
        RoadSet = eRoadNone;
        RoadIndex = 0;
        cellFlags = 0;
        type = NOTHING;
        objectIndex = -1;
        extraInfo = 0;
        object_type_index = -1;
    }
    TAdventureObjectType get_special_terrain() const;
    // Implicit destructor; CodeView dc 0xf4bdc compgenx.
    const bool HasTriggerableEvent() const;
    int getMagicTerrainType();
    TArtifact GetArtifactIndex() const;
    NewmapCell* get_trigger_cell();
    bool is_diggable() const;
    TAdventureObjectType get_map_object() const;
    unsigned long get_map_extraInfo() const;
    bool cell_is_trigger() const;
};
#pragma pack(pop)

// Dreamcast CodeView supplies the member names and order. Retail keeps the
// seven-dword resource array but widens the leading STL string from 12 to 16
// bytes, placing Artifact at +0x2c; saveMonsterData independently proves both
// the array base/extent and that final offset.
// The map file's five wandering-monster quantity presets.  PROVISIONAL
// NAMES: no Dreamcast enum covers this domain, so each is named for the roll
// readMonsterData performs on it (0x5013b0's five-arm jump table).  Grade 0
// stores the sentinel -4 and is resolved elsewhere.
enum EMonsterQuantityPreset {
    MONSTER_QTY_UNRESOLVED = 0,
    MONSTER_QTY_RANDOM_1_7 = 1,
    MONSTER_QTY_RANDOM_1_10 = 2,
    MONSTER_QTY_RANDOM_4_10 = 3,
    MONSTER_QTY_FIXED_10 = 4
};

class MonsterData {
public:
    std::basic_string<char, std::char_traits<char>, std::allocator<char> > Message;
    int ResQty[NUM_RESOURCES];
    // DC type 0x30cb records public TArtifact Artifact. The map and save
    // formats encode different widths; decode those at the stream boundary.
    TArtifact Artifact;

    DC_ADDRESS(0x0f4a50, 0x28)
    DC_LOC(735, 3)
    MonsterData() { Artifact = eArtifactNone; }
};
SIZE(MonsterData, 0x30);

// 0x4fe6c0, RETAIL-ONLY: no Dreamcast function counterpart exists (the DC
// roster for mapcell.cpp is exhausted), so the NAME remains provisional and
// is taken from the now-reconstructed body. loadMapLayer hands it every cell
// it finishes, together with the save version, and it returns at once unless
// that version is below 25; older saves go through a seven-arm jump table on
// the cell's object type that repacks extraInfo's bitfields into their current
// positions.

// A free function, so /Gr makes it __fastcall - which is what retail emits:
// the cell in ECX, the save version in EDX.
void upgradeCellExtraInfo(NewmapCell* cell, int saveVersion);

// Retail .rdata 0x660428 stores a pointer to sixteen bytes per adventure-
// object type. can_land proves byte zero as the trigger-object landing veto;
// the remaining bytes stay opaque.

// --- type_obscuring_object ---

// MapCell.h owns the map container and its inline accessors. These object
// records are complete at the out-of-line constructor/destructor definitions.
class CObjectType;
class CSprite;
class TreasureData;
class MonsterData;
class TSeerHut;
class TQuestGuard;
class TTimedEvent;
class TTownEvent;
struct HeroPlaceholderData;
struct RandomDwellingData;
class CMapObjectData;

class NewfullMap {
public:
    // advManager::EraseObj indexes objects with a TWELVE-byte stride out of
    // +0x14 and objectTypes with a SIXTY-EIGHT-byte one out of +0x04, which
    // is sizeof(CObject) and sizeof(CObjectType) exactly; the three vectors
    // fill the same 0x30 the pad did.
    std::vector<CObjectType> ObjectTypes;  // +0x00, first at +0x04
    std::vector<CObject> Objects;  // +0x10, first at +0x14
    std::vector<CSprite*> Sprites;  // +0x20
    std::vector<TreasureData> CustomTreasureList;  // +0x30, first at +0x34
    // +0x40, first at +0x44. DoWanderingMonsterResult indexes it with the
    // cell's eight-bit custom-record field and a 48-byte stride, which is
    // exactly sizeof(MonsterData) once the Dinkumware string is 16 wide;
    // the record's own +0x04/+0x08 are that string's _Ptr and _Len. The
    // DC roster names the member CustomMonsterList and carries the
    // matching std::vector<MonsterData> operator[]/begin rows in
    // events.obj.
    std::vector<MonsterData> CustomMonsterList;
    std::vector<BlackBoxData> BlackBoxList;  // +0x50, first at +0x54
    std::vector<TSeerHut> SeerHutList;  // +0x60
    std::vector<TQuestGuard> m_questGuardList;  // +0x70
    std::vector<TTimedEvent> TimedEventList;  // +0x80
    std::vector<TTownEvent> TownEventList;  // +0x90
    // +0xa0 and +0xc0, proven by readObject: it appends a sixteen-byte
    // record to each through push_back's `insert(_Last, 1, x)`, reading
    // _Last at +0xa8 and +0xc8.
    std::vector<HeroPlaceholderData> m_heroPlaceholders;
    std::vector<CMapObjectData*> m_mapObjectData;  // +0xb0
    std::vector<RandomDwellingData> m_randomDwellings;  // +0xc0

private:
    NewmapCell* cellData;
    int Size;
    unsigned char HasTwoLevels;

public:
    std::vector<CObjectType> m_objectTypeIndex[232];
    // DC records this public const MapCell.h accessor; retail callers
    // read the same size member used by zCell's row and level strides.
    // Retail callers read the size used by the map stride calculations.
    // The DC declaration survives, but no body source location does.
    // Header ownership is provisional; no source order is claimed.
    // @dc-declaration-only: 0x345c
    int GetMapSize() const { return Size; }
    const NewmapCell* cell(int x, int y, int z) const;
    NewmapCell* cell(int x, int y, int z);
    NewmapCell* cell(type_point point);
    int GetNumLevels();

private:
    const NewmapCell* zCell(int x, int y, int z) const;
    NewmapCell* zCell(int x, int y, int z);

public:
    int Load(TAbstractFile* infile, int size, unsigned char twoLayers,
             int saveVersion);
    int Save(TAbstractFile* outfile, int size, unsigned char twoLayers);
    // `ret 0x10`: FOUR arguments, one more than Save's three. The fourth is
    // the map version, and Read forwards it verbatim to readMapObjects and
    // readTimedEventList and reads it nowhere else.
    int Read(TAbstractFile* infile, int size, unsigned char twoLayers,
             int mapVersion);

private:
    int readMapObjects(TAbstractFile* infile, int mapVersion);
    // `ret 4`: ONE argument, unlike readMapObjects' two - the save stream
    // carries no map version.
    int loadMapObjects(TAbstractFile* infile);

public:
    // Load reaches it, and only when the save version is at least 25.
    //
    // 0x4fd950, `ret 8`. One of the four retail-only rows this compiland's
    // span audit already flags as having no Dreamcast counterpart.
    void loadQuestGuardList(TAbstractFile* infile, int saveVersion);
    // 0x5042c0, nullary. Reached by BOTH readMapObjects and loadMapObjects,
    // right after the object-type list is deserialized. It rebuilds the
    // per-class object-type index: the 232-entry array of vectors at +0xdc.
    // This role-based name is provisional: the Dreamcast roster has no
    // corresponding procedure between loadObjectType and readMapObjects.
    void rebuildObjectTypeIndex();
    void resolveRandomDwellings();
    void initializeShipyardBoatPositions();
    int readObjectType(TAbstractFile* infile, CObjectType& tempObjectType);
    int saveObjectType(TAbstractFile* outfile, CObjectType* tempObjectType);
    int loadObjectType(TAbstractFile* infile, CObjectType* tempObjectType);
    int saveObject(TAbstractFile* outfile, CObject& tempObject);
    int loadObject(TAbstractFile* infile, CObject* tempObject);

private:
    void Init(int size, unsigned char two_layers);
    void Close();  // mapcell.cpp:537, dc 0xec724.
    // `ret 0xc`: the layer index is the third argument, and the return is
    // the cell count (size * size), not a status.
    int readMapLayer(TAbstractFile* infile, int size, int layer);
    int saveMapObjects(TAbstractFile* outfile);
    // `ret 0x10`: a fourth argument, the save version, which reaches only
    // the per-cell upgrade pass.
    int loadMapLayer(TAbstractFile* infile, int size, int layer,
                     int saveVersion);

public:
    int readTreasureData(TAbstractFile* infile, TreasureData* treasure);
    int saveBlackBox(TAbstractFile* outfile, BlackBoxData* thisBox);
    int saveTreasureData(TAbstractFile* outfile, TreasureData* thisTreasure);
    int saveMonsterData(TAbstractFile* outfile, MonsterData* thisMonster);

private:
    int saveMapLayer(TAbstractFile* outfile, int size, int layer);

public:
    int loadBlackBoxList(TAbstractFile* infile, int saveVersion);
    int loadBlackBox(TAbstractFile* infile, BlackBoxData& thisBox,
                     int saveVersion);
    int loadMonsterList(TAbstractFile* infile);
    int loadSeerList(TAbstractFile* infile, int saveVersion);
    int saveSeerList(TAbstractFile* outfile);
    void saveQuestGuardList(TAbstractFile* outfile);
    // `ret 8`: NewfullMap::Read's map format version rides along to
    // TTimedEvent::Read.
    int readTimedEventList(TAbstractFile* infile, int mapVersion);
    int loadTimedEventList(TAbstractFile* infile, int saveVersion);
    int saveTimedEventList(TAbstractFile* outfile);
    int saveTownEventList(TAbstractFile* outfile);
    int saveBlackBoxList(TAbstractFile* outfile);
    // Canonical mapcell.cpp members, expanded by Complete's save/load drivers.
    // CodeView source lines: 1293, 1362, 1729, 2695 and 2768 respectively.
    int saveTreasureList(TAbstractFile* outfile);
    int loadTreasureData(TAbstractFile* infile, TreasureData& thisTreasure);
    int saveMonsterList(TAbstractFile* outfile);
    int loadMonsterData(TAbstractFile* infile, MonsterData& thisMonster);
    int loadTownEventList(TAbstractFile* infile, int saveVersion);
    int readArtifactData(TAbstractFile* infile, CObject* artifactObject);
    int readResourceData(TAbstractFile* infile, CObject* resourceObject);
    // Ordinary mapcell.cpp readers expanded in Complete's readObject.
    // DC source lines 1095, 1199, 1224 and 2383; pointer object parameters.
    int readBoatData(TAbstractFile* infile, CObject* boatObject);
    int readGeneratorData(TAbstractFile* infile, CObject* generatorObject);
    int readSpellScrollData(TAbstractFile* infile, CObject* scrollObject);
    int readHolyGrailData(TAbstractFile* infile, CObject* grailObject);
    int readShrineData(TAbstractFile* infile, CObject* shrineObject);
    int readShipyardData(TAbstractFile* infile, CObject* shipyardObject);
    // Three arguments, readGarrisonData's divergence again: retail's `ret 0xc`
    // against the Dreamcast's two, and mapVersion again picks the creature
    // field's width. readBlackBoxData carries it only to pass it through.
    int readBlackBox(TAbstractFile* infile, BlackBoxData& thisBox,
                     int mapVersion);
    int readBlackBoxData(TAbstractFile* infile, CObject* blackboxObject,
                         int mapVersion);
    int readEventData(TAbstractFile* infile, CObject* eventObject,
                      int mapVersion);
    int readMonsterData(TAbstractFile* infile, CObject* monsterObject);
    int readScholarData(TAbstractFile* infile, CObject* scholarObject);
    int readSeerData(TAbstractFile* infile, CObject* seerObject);
    void readHeroPlaceholderData(TAbstractFile* infile, CObject* tempObject);
    void readRandomDwellingData(TAbstractFile* infile, CObject* object);
    void readRandomDwellingLevelData(TAbstractFile* infile, CObject* object);
    void readRandomDwellingFactionData(TAbstractFile* infile, CObject* object);
    void readQuestGuardData(TAbstractFile* infile, CObject* tempObject);
    // The map-object dispatcher. `ret 0xc`: three arguments, and the third
    // is the map version every version-sensitive reader below takes - it is
    // forwarded verbatim to readTownData, readHeroData, readEventData,
    // readBlackBoxData and readGarrisonData and read nowhere else.
    int readObject(TAbstractFile* infile, CObject* tempObject, int mapVersion);
    // Three arguments, readGarrisonData's divergence again: readObject
    // pushes the map version to both of these as well.
    int readTownData(TAbstractFile* infile, CObject* townObject,
                     int mapVersion);
    int readHeroData(TAbstractFile* infile, CObject* heroObject,
                     int mapVersion);
    int readGarrisonData(TAbstractFile* infile, CObject* garrisonObject,
                         int mapVersion);
    // 0x505a10. advManager::EraseObj re-derives every touched cell's extra
    // info through it once the object's entry has been spliced out.
    void CalculateCellExtra(NewmapCell* thisCell, unsigned char setExtraInfo);
    int readSignData(TAbstractFile* infile, CObject* signObject);
    int readMineData(TAbstractFile* infile, CObject* mineObject);
    int readAbandonedMineData(TAbstractFile* infile, CObject* mineObject);
    int loadTreasureList(TAbstractFile* infile);

private:
    void calc_cell_extra(NewmapCell* thisCell, unsigned char setExtraInfo);

public:
    // Role-based names. DoCombat (0x4ad470) broadcasts the defeated hero
    // and winning player at 0x4ae45a/0x4ae483; monster removal broadcasts
    // the defeated/joined/fled stack's location. Quest slots +0x24/+0x28
    // implement the same notifications (hero_defeated/monster_defeated).
    void notifyHeroDefeated(int heroId, int player);
    void notifyMonsterDefeated(type_point point, int player);
    void loadObjectTypeTemplates();
    // Its behavior selects or appends the matching object-type/sprite pair
    // and writes the resulting type index.
    //
    // Retail-only helper at 0x505f20. No surviving symbol names it;
    // setObjectType describes its retail role.
    void setObjectType(CObject* object, int objectType,
                               int objectIndex, int terrain);
    // Used by ConvertObject and hiscore. It scans
    // object_type_index[objectType] backwards for a matching extra and
    // returns its address.
    //
    // Retail-only helper at 0x505ea0. The array is a Complete addition
    // absent in CodeView NewfullMap type 0x3450. No surviving symbol names
    // the helper; findObjectType is a provisional role-based name.
    CObjectType* findObjectType(int objectType, int extra);
    NewfullMap();
    ~NewfullMap();
    void StampObject(NewmapCell* thisCell, NewmapCell::TObjectCell* objectCell);
    void GenerateHeightMap(const CObject* object, signed char heightMap[OBJECT_MASK_WIDTH][OBJECT_MASK_HEIGHT]);
    int placeObjects();
    int PlaceObject(int ObjectIndex, unsigned char setExtraInfo);
};

// Canonical inline definitions in Dreamcast MapCell.h source-line order.

// MapCell.h:769 in the DC roster, a header inline of this class with no
// retail row; advManager::ProcessDeSelect's elevation-toggle arm inlines
// it.
DC_ADDRESS(0x002e48, 0xa)
DC_LOC(769, 1)
inline int NewfullMap::GetNumLevels() { return HasTwoLevels + 1; }

// Const route lookup retains the recovered helper and level arithmetic.
DC_ADDRESS(0x0bc8dc, 0x52)
DC_LOC(847, 1)
inline const NewmapCell* NewfullMap::zCell(int x, int y, int z) const
{
    return cellData + x + y * Size + z * Size * Size;
}

// MapCell.h:850. This worker is the retail body, including the boat callers'
// retained zero-coordinate lookup; there is no zCell bounds test on either
// platform.
VA(0x00408770, 0x31)  // exact body + anchor-callees
DC_ADDRESS(0x01f974, 0x52)
DC_LOC(850, 1)
inline NewmapCell* NewfullMap::zCell(int x, int y, int z)
{
    return cellData + x + y * Size + z * Size * Size;
}

DC_ADDRESS(0x0bc930, 0x2c)
DC_LOC(889, 4)
inline const NewmapCell* NewfullMap::cell(int x, int y, int z) const
{
    return zCell(x, y, z);
}

// THE TWO MAP-SQUARE ACCESSORS (DC MapCell.h:895/906).

// cell(type_point) has NO retail body - the DC row at dc 0x1f9f4 is the
// WinCE build's out-of-line copy of a header inline - so it is a header
// inline for EVERY compiland. DC line 907 calls zCell directly.

// DC MapCell.h:897 calls zCell (the unrecorded line 896 does not prove a
// release VERIFY).
DC_ADDRESS(0x01f9c8, 0x2c)
DC_LOC(895, 4)
inline NewmapCell* NewfullMap::cell(int x, int y, int z)
{
    return zCell(x, y, z);
}

DC_ADDRESS(0x01f9f4, 0x4c)
DC_LOC(906, 3)
inline NewmapCell* NewfullMap::cell(type_point point)
{
    return zCell(point.x, point.y, point.z);
}

// DC public decoration `?PlayerKnowsCell@ExtraInfoUnion@@QBA_NF@Z`. The
// visited-player mask is eight bits at +5.
VA(0x00529690, 0x33)  // hd-crossbuild + anchor-callee x3
DC_ADDRESS(0x01fa40, 0x40)
DC_LOC(914, 7)
inline bool ExtraInfoUnion::PlayerKnowsCell(short player) const
{
    if (player < 0 || player >= kNumPlayers)
        return false;
    return (item_id.visited_bits & (1 << player)) != 0;
}

// MapCell.h:923-945. These are source-real accessors: Dreamcast publishes
// their decorated signatures and bodies, and Complete inlines them into the
// artifact event/appraisal paths. The value-returning helper tests the top
// bit.
DC_ADDRESS(0x09c778, 0x8)
DC_LOC(923, 2)
inline bool ExtraInfoUnion::IsCustomized() const { return artifact_info.custom != 0; }

DC_ADDRESS(0x09c780, 0xa)
DC_LOC(928, 2)
inline TCreatureType ExtraInfoUnion::GetArtifactDefender() const
{
    return H3_ENUM_DECODE(TCreatureType, artifact_info.guard);
}

DC_ADDRESS(0x09c78c, 0xc)
DC_LOC(933, 2)
inline ArtifactPrices ExtraInfoUnion::GetArtifactPrice() const
{
    return H3_ENUM_DECODE(ArtifactPrices, artifact_info.price);
}

DC_ADDRESS(0x09c798, 0xa)
DC_LOC(938, 3)
inline enum EGameResource ExtraInfoUnion::GetArtifactResourceCost() const
{
    return artifact_info.resource_price;
}

DC_ADDRESS(0x09c7a4, 0x10)
DC_LOC(944, 2)
inline bool ExtraInfoUnion::IsDefendedArtifact() const
{
    return artifact_info.price == const_artifact_defended;
}

// DC MapCell.h:959/964. Dreamcast has no campfire arm: its bodies shift
// and mask extraInfo (`shlr2; shlr2; exts.w` and `and #15`), and
// advManager::DoEventCampfire (0x4a1120) reads the same unsigned four-bit
// resource (`and eax,0xf`) and the short-truncated count above it (`shr
// ecx,4 / movsx edi,cx`). The DC public
// ?GetCampfireResource@ExtraInfoUnion@@QBA?AW4EGameResource@@XZ returns the
// enum; its conversion is what takes DoEventCampfire past the /Ob2 save
// cliff.
DC_ADDRESS(0x09c7b4, 0xa)
DC_LOC(959, 2)
inline short ExtraInfoUnion::GetCampfireSize() const { return static_cast<short>(extraInfo >> 4); }

DC_ADDRESS(0x09c7c0, 0x6)
DC_LOC(964, 2)
inline enum EGameResource ExtraInfoUnion::GetCampfireResource() const
{
    return EGameResource(extraInfo & 0xf);
}

DC_ADDRESS(0x0bc95c, 0x16)
DC_LOC(969, 3)
inline void ExtraInfoUnion::clear_visited_bits() { item_id.visited_bits = 0; }

// Complete narrows MonsterInfo::index from DC's 12 bits to eight; retail
// MonstersGiveReward (0x4a6b30) and DoWanderingMonsterResult (0x4a7740)
// both extract that eight-bit field before indexing the custom list.
DC_ADDRESS(0x09c7c8, 0xc)
DC_LOC(974, 2)
inline short ExtraInfoUnion::get_custom_index() const { return monster_info.index; }

// Original public ?GetItemId@ExtraInfoUnion@@QBAFXZ returns short. The
// short result is what narrows retail's id loads to a byte in DoEventSkeleton
// (0x4a55e1), aiValueOfEvent (0x528723) and QuickInfo's garden; an int
// result loses DoEventSkeleton's exact match.
DC_ADDRESS(0x01fa80, 0x12)
DC_LOC(979, 3)
inline short ExtraInfoUnion::GetItemId() const { return item_id.id; }

// Dreamcast ?SetLeanTo@ExtraInfoUnion@@QAAXFFW4EGameResource@@@Z.
DC_ADDRESS(0x09c7d4, 0x32)
DC_LOC(985, 4)
inline void ExtraInfoUnion::SetLeanTo(short id, short amount, EGameResource resource)
{
    lean_to_info.id = id;
    lean_to_info.amount = amount;
    lean_to_info.resource = resource;
}

// The lean-to trio, all three DC-published (MapCell.h:985/992/997).
// GetLeanToAmount is decorated `short`; GetLeanToResource is decorated
// EGameResource, and the field stays an unsigned bitfield (an enum bitfield
// sign-extends under VC6) with the accessor converting it. The id has no DC
// accessor and is read off the arm directly.
DC_ADDRESS(0x09c808, 0xc)
DC_LOC(992, 2)
inline short ExtraInfoUnion::GetLeanToAmount() const { return lean_to_info.amount; }

DC_ADDRESS(0x09c814, 0xa)
DC_LOC(997, 2)
inline EGameResource ExtraInfoUnion::GetLeanToResource() const
{
    return EGameResource(lean_to_info.resource);
}

// Original DC publics MagicSpringIsFull@ExtraInfoUnion@@QBA_NXZ and
// FillMagicSpring@ExtraInfoUnion@@QAAX_N@Z prove the Boolean interfaces.
// MapCell.h:1002/1007 reads or assigns the single full bit.
DC_ADDRESS(0x09c820, 0xa)
DC_LOC(1002, 2)
inline bool ExtraInfoUnion::MagicSpringIsFull() const { return magic_spring_info.full; }

DC_ADDRESS(0x09c82c, 0x14)
DC_LOC(1007, 2)
inline void ExtraInfoUnion::FillMagicSpring(bool full) { magic_spring_info.full = full; }

// DC MapCell.h:1012..1015 records the resource store followed by the full
// flag store, and game::PerWeek calls this canonical helper.
DC_ADDRESS(0x0bc974, 0x3a)
DC_LOC(1012, 4)
inline void ExtraInfoUnion::FillGarden(enum EGameResource resource)
{
    mystic_garden_info.resource = resource;
    mystic_garden_info.full = 1;
}

// Original DC public GardenIsFull@ExtraInfoUnion@@QBA_NXZ proves bool.
DC_ADDRESS(0x09c840, 0xa)
DC_LOC(1018, 2)
inline bool ExtraInfoUnion::GardenIsFull() const { return mystic_garden_info.full; }

DC_ADDRESS(0x09c84c, 0xc)
DC_LOC(1023, 2)
inline enum EGameResource ExtraInfoUnion::GetGardenResource() const
{
    return H3_ENUM_DECODE(EGameResource, mystic_garden_info.resource);
}

// Original SetGarden, MapCell.h:1028..1032.
DC_ADDRESS(0x0bc9b0, 0x54)
DC_LOC(1028, 5)
inline void ExtraInfoUnion::SetGarden(short id, EGameResource resource)
{
    mystic_garden_info.id = id;
    mystic_garden_info.resource = resource;
    mystic_garden_info.full = 1;
}

DC_ADDRESS(0x09c858, 0xc)
DC_LOC(1035, 2)
inline void ExtraInfoUnion::SetGardenEmpty() { mystic_garden_info.full = 0; }

// Original SetMagicSpring, MapCell.h:1040..1043. The native public
// ?SetMagicSpring@ExtraInfoUnion@@QAAXF_N@Z proves the Boolean flag.
DC_ADDRESS(0x0bca04, 0x48)
DC_LOC(1040, 4)
inline void ExtraInfoUnion::SetMagicSpring(short id, bool full)
{
    magic_spring_info.id = id;
    magic_spring_info.full = full;
}

// DC MapCell.h:1046/1051; do_event_pyramid proves the signed spell lane and
// bit-zero guarded flag.
// Native get_pyramid_spell/set_pyramid publics both name the SpellID enum;
// ESpellId is that domain here, unlike the legacy int alias SpellID.
DC_ADDRESS(0x09c864, 0xa)
DC_LOC(1046, 2)
inline ESpellId ExtraInfoUnion::get_pyramid_spell() const { return ESpellId(pyramid_info.spell); }

DC_ADDRESS(0x09c870, 0x6)
DC_LOC(1051, 2)
inline bool ExtraInfoUnion::pyramid_is_guarded() const { return pyramid_info.guarded; }

VA(0x004c2330, 0x27)
DC_ADDRESS(0x09c878, 0x20)
DC_LOC(1056, 3)
inline void ExtraInfoUnion::set_pyramid(bool guards, ESpellId newSpell)
{
    pyramid_info.guarded = guards;
    pyramid_info.spell = newSpell;
}

// All four scholar reward fields are signed.
DC_ADDRESS(0x09c898, 0xc)
DC_LOC(1063, 2)
inline ScholarAwards ExtraInfoUnion::GetScholarAward() const
{
    return ScholarAwards(scholar_info.award_type);
}

DC_ADDRESS(0x09c8a4, 0xc)
DC_LOC(1068, 2)
inline TPrimarySkill ExtraInfoUnion::GetScholarPrimarySkill() const
{
    return TPrimarySkill(scholar_info.primary_skill);
}

DC_ADDRESS(0x09c8b0, 0xc)
DC_LOC(1073, 2)
inline TSecondarySkill ExtraInfoUnion::GetScholarSecondarySkill() const
{
    return TSecondarySkill(scholar_info.secondary_skill);
}

DC_ADDRESS(0x09c8bc, 0xc)
DC_LOC(1078, 2)
inline SpellID ExtraInfoUnion::GetScholarSpell() const
{
    return SpellID(scholar_info.spell);
}

// E:\gamedcs\MapCell.h:1089
DC_ADDRESS(0x0bca4c, 0x7c)
DC_LOC(1084, 6)
inline void ExtraInfoUnion::SetScholar(ScholarAwards award, TPrimarySkill primary,
                                      TSecondarySkill secondary, SpellID spell)
{
    scholar_info.award_type = award;
    scholar_info.primary_skill = primary;
    scholar_info.secondary_skill = secondary;
    scholar_info.spell = spell;
}

// The corpse's four MapCell.h accessors, named and decorated by the
// Dreamcast line table over DoEventSkeleton (dc 0x95650):
// SkeletonHasTreasure is `_N`, GetItemId and GetSkeletonArtifact are
// both `F` (short) and SetSkeleton is `void (short, bool, short)` -
// MapCell.h:1104.
// GetSkeletonArtifact is spelled `int`: the sign-extended ten-bit field goes
// straight into the artifact record. SetSkeleton's id parameter is int-wide
// where the Dreamcast's is `F`: short getter, int setter parameter (the
// merge order of the three folded stores needs it).
DC_ADDRESS(0x09c8c8, 0xe)
DC_LOC(1092, 2)
inline bool ExtraInfoUnion::SkeletonHasTreasure() const { return skeleton_info.has_treasure; }

DC_ADDRESS(0x09c8d8, 0xc)
DC_LOC(1097, 2)
inline int ExtraInfoUnion::GetSkeletonArtifact() const { return skeleton_info.artifact; }

DC_ADDRESS(0x09c8e4, 0x32)
DC_LOC(1104, 4)
inline void ExtraInfoUnion::SetSkeleton(int id, bool hasTreasure, short artifact)
{
    skeleton_info.id = id;
    skeleton_info.artifact = artifact;
    skeleton_info.has_treasure = hasTreasure;
}

// DC MapCell.h:1111/1116. The original return domains
// are SeaChestRewardTypes / TArtifact; retain the existing int-wide reads.
DC_ADDRESS(0x09c918, 0xc)
DC_LOC(1111, 2)
inline int ExtraInfoUnion::GetSeaChestReward() const { return sea_chest_info.reward; }

DC_ADDRESS(0x09c924, 0xa)
DC_LOC(1116, 2)
inline TArtifact ExtraInfoUnion::GetSeaChestArtifact() const
{
    return TArtifact(sea_chest_info.artifact);
}

// Original public GetShrineSpell returns the SpellID enum (W4SpellID),
// represented here by ESpellId rather than the legacy integer alias.
DC_ADDRESS(0x01fa94, 0x14)
DC_LOC(1121, 3)
inline ESpellId ExtraInfoUnion::GetShrineSpell() const
{
    return ESpellId(shrine_info.spell);
}

// The artifact is signed; the gold amount is truncated to a short after
// multiplying the stored count by 500.
DC_ADDRESS(0x09c930, 0x4)
DC_LOC(1126, 2)  // DC stub
inline TArtifact ExtraInfoUnion::GetTreasureArtifact() const
{
    return TArtifact(treasure_info.artifact);
}

DC_ADDRESS(0x09c934, 0x14)
DC_LOC(1131, 2)
inline short ExtraInfoUnion::GetTreasureSize() const { return treasure_info.gold_amount * 500; }

DC_ADDRESS(0x09c948, 0x8)
DC_LOC(1136, 2)
inline bool ExtraInfoUnion::TreasureIsArtifact() const { return treasure_info.is_artifact; }

// Original public ?GetTreePrice@ExtraInfoUnion@@QBA?AW4WiseTreePrices@@XZ
// fixes the enum result used by the event and AI consumers.
DC_ADDRESS(0x01faa8, 0x12)
DC_LOC(1141, 3)
inline WiseTreePrices ExtraInfoUnion::GetTreePrice() const
{
    return WiseTreePrices(tree_info.price);
}

DC_ADDRESS(0x09c950, 0xc)
DC_LOC(1146, 2)
inline void ExtraInfoUnion::EmptyWagon() { wagon_info.full = 0; }

DC_ADDRESS(0x09c95c, 0x8)
DC_LOC(1151, 2)
inline short ExtraInfoUnion::GetWagonAmount() const { return wagon_info.resource_amount; }

DC_ADDRESS(0x09c964, 0xa)
DC_LOC(1156, 2)
inline TArtifact ExtraInfoUnion::GetWagonArtifact() const
{
    return wagon_info.artifact;
}

DC_ADDRESS(0x09c970, 0xc)
DC_LOC(1161, 2)
inline enum EGameResource ExtraInfoUnion::GetWagonResource() const
{
    return H3_ENUM_DECODE(EGameResource, wagon_info.resource);
}

DC_ADDRESS(0x09c97c, 0xa)
DC_LOC(1166, 2)
inline bool ExtraInfoUnion::WagonHasArtifact() const { return wagon_info.has_artifact; }

// The wagon's six MapCell.h accessors, all six named and decorated by
// the Dreamcast line table over DoEventWagon (dc 0x96784):
// WagonIsFull and WagonHasArtifact are `_N` - bool, not the unsigned
// char the tomb's twin returns - GetWagonArtifact is `?AW4TArtifact`,
// GetWagonResource `?AW4EGameResource`, GetWagonAmount `F` (short) and
// EmptyWagon `void ()`. GetWagonArtifact returns its DC TArtifact.
DC_ADDRESS(0x09c988, 0xe)
DC_LOC(1171, 2)
inline bool ExtraInfoUnion::WagonIsFull() const { return wagon_info.full; }

// DC MapCell.h:1177..1181 writes these five fields in order. Mac
// randomize_wagon expands them at 0xd6778..0xd67c4. Complete calls this
// overload at 0x4c1ecf and the artifact overload at 0x4c1efe. VC6 still
// expands this overload in RandomizeEvents (docs/cleanup/levers.md).
VA(0x004c2360, 0x27)
DC_ADDRESS(0x0bcac8, 0x74)
DC_LOC(1176, 7)
inline void ExtraInfoUnion::SetWagon(EGameResource resource, short amount)
{
    wagon_info.resource = resource;
    wagon_info.resource_amount = amount;
    wagon_info.full = 1;
    wagon_info.has_artifact = 0;
    wagon_info.visited_bits = 0;
}

// DC MapCell.h:1186..1189 assigns artifact, full, has_artifact, visited_bits
// as four named stores. Original public
// ?SetWagon@ExtraInfoUnion@@QAAXW4TArtifact@@@Z fixes the domain.
VA(0x004c2390, 0x21)
DC_ADDRESS(0x0bcb3c, 0x58)
DC_LOC(1185, 6)
inline void ExtraInfoUnion::SetWagon(TArtifact artifact)
{
    wagon_info.artifact = artifact;
    wagon_info.full = 1;
    wagon_info.has_artifact = 1;
    wagon_info.visited_bits = 0;
}

DC_ADDRESS(0x09c998, 0xa)
DC_LOC(1193, 2)
inline void ExtraInfoUnion::empty_tomb() { tomb_info.full = 0; }

DC_ADDRESS(0x09c9a4, 0xa)
DC_LOC(1198, 2)
inline TArtifact ExtraInfoUnion::get_tomb_artifact() const
{
    return TArtifact(tomb_info.artifact);
}

DC_ADDRESS(0x09c9b0, 0x6)
DC_LOC(1203, 2)
inline unsigned char ExtraInfoUnion::tomb_is_full() const { return tomb_info.full; }

// DC 1209..1211 writes artifact, fullness, visit bits; Complete widens the
// artifact to ten bits.
DC_ADDRESS(0x0bcb94, 0x48)
DC_LOC(1208, 5)
inline void ExtraInfoUnion::set_tomb(TArtifact artifact)
{
    tomb_info.artifact = artifact;
    tomb_info.full = 1;
    tomb_info.visited_bits = 0;
}

// The five MapCell.h accessors the two mill handlers inline. The wheel's
// *500 lives inside get_wheel_gold (hence the short truncation of the
// product), and set_windmill writes both fields.
//
// The Dreamcast publishes all five with their signatures - get_wheel_gold
// and get_windmill_amount return `short` (?...@@QBAFXZ),
// get_windmill_resource returns EGameResource, and both setters take
// the same pair.
DC_ADDRESS(0x01fabc, 0x1a)
DC_LOC(1220, 3)
inline short ExtraInfoUnion::get_wheel_gold() const { return water_wheel_info.amount * 500; }

DC_ADDRESS(0x09c9b8, 0x2c)
DC_LOC(1225, 3)
inline void ExtraInfoUnion::set_wheel_gold(short amount) { water_wheel_info.amount = amount / 500; }

DC_ADDRESS(0x01fad8, 0x16)
DC_LOC(1230, 3)
inline short ExtraInfoUnion::get_windmill_amount() const { return wind_mill_info.amount; }

DC_ADDRESS(0x09c9e4, 0xc)
DC_LOC(1235, 2)
inline enum EGameResource ExtraInfoUnion::get_windmill_resource() const
{
    return H3_ENUM_DECODE(EGameResource, wind_mill_info.resource);
}

DC_ADDRESS(0x09c9f0, 0x24)
DC_LOC(1240, 3)
inline void ExtraInfoUnion::set_windmill(enum EGameResource resource, short amount)
{
    wind_mill_info.resource = resource;
    wind_mill_info.amount = amount;
}

DC_ADDRESS(0x01faf0, 0x14)
DC_LOC(1246, 3)
inline TSecondarySkill ExtraInfoUnion::get_witch_skill() const
{
    return TSecondarySkill(witch_hut_info.skill);
}

// DC lines 1252/1253 assign the typed skill, then clear visits.
VA(0x004c23c0, 0x1c)
DC_ADDRESS(0x0bcbdc, 0x3c)
DC_LOC(1251, 4)
inline void ExtraInfoUnion::set_witch_skill(TSecondarySkill skill)
{
    witch_hut_info.skill = skill;
    witch_hut_info.visited_bits = 0;
}

// MapCell.h:1260. Dreamcast returns TArtifact; this foundational header
// cannot name artifact.h's enum without creating a circular include, so
// the ABI-equivalent int spelling is used at the declaration and callers
// cross into the enum domain explicitly. Dreamcast masks the older
// seven-bit object index; Complete's inlined artifact readers load the
// full signed word, proving that the later accessor preserves it.
DC_ADDRESS(0x09ca14, 0x8)
DC_LOC(1260, 2)
inline TArtifact NewmapCell::GetArtifactIndex() const
{
    // The packed signed ordinal crosses the enum boundary in this source
    // accessor; no separate artifactFromInt helper is evidenced.
    return TArtifact(objectIndex);
}

// Dreamcast retains an out-of-line copy; Complete
// inlines this header helper at its callers.
DC_ADDRESS(0x0f4a78, 0x24)
DC_LOC(1269, 3)
inline TAdventureObjectType CObject::get_type() const
{
    return get_object_type_ptr()->Type;
}

#endif  /* HOMM3_MAPCELL_H */
