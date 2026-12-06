#ifndef HOMM3_EVENTS_H
#define HOMM3_EVENTS_H

#include "armygrp.h"

class garrison;
class hero;

// The exchange dialog sorts spells by descending level, then
// alphabetically within a level.
struct spell_level_order {
    bool operator()(SpellID first, SpellID second) const;
};

// advManager::DispatchEvent's garrison arm is the one out-of-TU caller; the
// declarator lives HERE rather than in townmgr.h because townmgr.h rides in
// recruit.cpp's closure and one declarator there costs recruitUnit::Update.
void DoEventGarrison(hero* inHero, garrison* thisGarrison);

// DoCombat uses both GoSolo flags to select the replay path.
extern bool gbGoSoloTest;

// DoCombat's two AI callees, declared HERE on the DoEventGarrison
// precedent above.
class armyGroup;
class town;
class NewmapCell;

// The domain of combatManager::winner, the post-combat verdict DoCombat
// returns and switches its finish-heroes teardown on: 0 = the left
// (attacking) side won, 1 = the right (defending) side won, -1 = nobody
// did (retreat / surrender / mutual destruction). Declared HERE rather
// than in cmbtmgr.h because three enumerators in that header's closure
// change command's GetCommand (an include-set input).
enum ECombatWinner {
    COMBAT_WINNER_NONE = -1,
    COMBAT_WINNER_LEFT = 0,
    COMBAT_WINNER_RIGHT = 1
};

// The RAII turn-duration pause DoCombat holds across a whole battle.
// Both bodies are events.cpp's own.
class CTurnDurationPause {
public:
    CTurnDurationPause();
    ~CTurnDurationPause();
};

bool AI_quick_combat(hero* attacking_hero, hero* defending_hero,
                              armyGroup& defending_army, town* defending_town,
                              NewmapCell* cell);
// The public wrapper consolidates, splits and arranges before DoCombat.
void AI_arrange_army_for_combat(hero* current_hero, const hero* enemy_hero,
                  const armyGroup& enemy);

// FORMAT means the row itself contains printf conversions; PREFIX and
// SUFFIX identify rows that callers compose with other text. The rows
// run ALPHABETICALLY by adventure object, which is what makes each
// object's lines contiguous and what places every triple below exactly
// where it falls.
enum EAdventureEventText {
    // DoEventArena, and this pair is the enum's anchor: rows 0 and 1, the
    // very first in the file, because "arena" is the first adventure
    // object alphabetically. 0 is the iMBType-10 two-picture choice (+2
    // Attack against +2 Defense) and 1 the already-fought line.
    ADV_EVENT_TEXT_ARENA = 0,
    ADV_EVENT_TEXT_ARENA_VISITED = 1,
    // The ROLE is what names it: row 2 sits immediately after the arena's
    // pair rather than anywhere near an object whose name begins with a
    // letter, so it is a generic refusal rather than one object's line.
    ADV_EVENT_TEXT_BACKPACK_FULL = 2,
    ADV_EVENT_TEXT_ARTIFACT_WISDOM_FORMAT = 3,
    ADV_EVENT_TEXT_ARTIFACT_LEADERSHIP_FORMAT = 4,
    ADV_EVENT_TEXT_ARTIFACT_COST_2000_FORMAT = 5,
    ADV_EVENT_TEXT_ARTIFACT_COST_2500_FORMAT = 6,
    ADV_EVENT_TEXT_ARTIFACT_COST_3000_FORMAT = 7,
    // The sprintf format BOTH customised guarded arms pay out with -
    // DoCustomSpellScroll formats the spell name into it and
    // DoCustomArtifact the artifact name - one row after the
    // artifact-cost block.
    ADV_EVENT_TEXT_CUSTOM_GUARDED_REWARD_FORMAT = 8,
    ADV_EVENT_TEXT_ARTIFACT_FIGHT_DECLINED = 11,
    // PayForArtifact: the affordability refusal followed by the line
    // shown when the player declines the offered artifact.
    ADV_EVENT_TEXT_ARTIFACT_CANNOT_AFFORD = 12,
    ADV_EVENT_TEXT_ARTIFACT_DECLINED = 13,
    // 14 is the yes/no prompt asked with iMBType 2, 15 the line a box
    // that paid nothing shows and 16 the one its guardians get. The
    // custom MESSAGE the box may carry is not a row at all - it comes out
    // of the record's own std::string.
    ADV_EVENT_TEXT_BLACK_BOX_PROMPT = 14,
    ADV_EVENT_TEXT_BLACK_BOX_NOTHING = 15,
    ADV_EVENT_TEXT_BLACK_BOX_GUARDED = 16,
    // The rows DispatchEvent consumes directly.
    ADV_EVENT_TEXT_BORDER_GUARD_PROMPT = 17,
    ADV_EVENT_TEXT_BORDER_GUARD_DENIED = 18,
    ADV_EVENT_TEXT_BORDER_TENT = 19,
    ADV_EVENT_TEXT_BORDER_TENT_VISITED = 20,
    ADV_EVENT_TEXT_BUOY = 21,
    ADV_EVENT_TEXT_BUOY_VISITED = 22,
    // DoEventCampfire, the object's only row: one line carrying BOTH
    // payouts, the gold and the resource, as its two picture/quantity
    // pairs. 23 sits below the cover of darkness at 31, which is where the
    // alphabet puts "campfire".
    ADV_EVENT_TEXT_CAMPFIRE = 23,
    ADV_EVENT_TEXT_CARTOGRAPHER_VISITED = 24,
    ADV_EVENT_TEXT_CARTOGRAPHER_WATER = 25,
    ADV_EVENT_TEXT_CARTOGRAPHER_LAND = 26,
    ADV_EVENT_TEXT_CARTOGRAPHER_UNDERGROUND = 27,
    ADV_EVENT_TEXT_CARTOGRAPHER_NO_GOLD = 28,
    ADV_EVENT_TEXT_CLOVER_FIELD = 29,
    ADV_EVENT_TEXT_CLOVER_FIELD_VISITED = 30,
    // DoEventCoverOfDarkness, the object's only row - it has nothing to
    // report but the fact of the visit. 31 sits below the defense
    // tower's 39.
    ADV_EVENT_TEXT_COVER_OF_DARKNESS = 31,
    ADV_EVENT_TEXT_CREATURE_BANK_PROMPT_FORMAT = 32,
    ADV_EVENT_TEXT_CREATURE_BANK_EMPTY_FORMAT = 33,
    ADV_EVENT_TEXT_CREATURE_BANK_REWARD_FORMAT = 34,
    ADV_EVENT_TEXT_DWELLING_RECRUIT_ONE_FORMAT = 35,
    ADV_EVENT_TEXT_DWELLING_RECRUIT_MULTIPLE_FORMAT = 36,
    // DoEventSkeleton - the Corpse, whose per-player band game.h names
    // DeadGuyFlags. 37 is a sprintf FRAGMENT joined to the artifact name
    // by the pooled "%s %s", 38 the nothing-here line. The pair sits
    // between the cover of darkness at 31 and the defense tower at 39/40,
    // i.e. one rung ABOVE where a strict sort on "corpse" would put it -
    // the second wobble this enum records in the 31..47 window (the
    // refugee camp's 44 is the other), and unlike the 39..173 run the low
    // band is not in handler-address order either.
    ADV_EVENT_TEXT_SKELETON_ARTIFACT_PREFIX = 37,
    ADV_EVENT_TEXT_SKELETON_EMPTY = 38,
    // DoEventDefenseTower; the reward line carries picture 0x20, the +1
    // Defense icon.
    ADV_EVENT_TEXT_DEFENSE_TOWER = 39,
    ADV_EVENT_TEXT_DEFENSE_TOWER_VISITED = 40,
    ADV_EVENT_TEXT_DERELICT_SHIP_PROMPT = 41,
    ADV_EVENT_TEXT_DERELICT_SHIP_EMPTY = 42,
    ADV_EVENT_TEXT_DERELICT_SHIP_TREASURE = 43,
    // DoEventRefugeeCamp, and this object is where the alphabetical run
    // BREAKS. Its offer line lands at 112, directly after the rally flag's
    // pair, exactly where "refugee camp" belongs - but its empty line is
    // 44, out in the "d" band between the defense tower's pair at 39/40 and
    // the dragon city's 47. The ROLE is what names it, as with
    // WITCH_HUT_NO_SKILL at 190 below.
    ADV_EVENT_TEXT_REFUGEE_CAMP_EMPTY_FORMAT = 44,
    ADV_EVENT_TEXT_ARTIFACT_NAME_WITH_ARTICLE_FORMAT = 45,
    // do_event_dragon_city, asked with iMBType 2 - the yes/no form whose
    // answer comes back out of heroWindowManager::dialogReturn. The utopia
    // has only this ONE advevent.txt row: its already-emptied line comes
    // out of genrltxt.txt instead (textresource.h's
    // GENERAL_TEXT_DRAGON_CITY_EMPTIED). 47 lands between the defense
    // tower's pair at 39/40 and the fountain of youth's at 57/58 - between
    // DoEventDefenseTower and DoEventFaerieRing. The two orderings agree
    // again.
    ADV_EVENT_TEXT_DRAGON_CITY_PROMPT = 47,
    ADV_EVENT_TEXT_EYE_OF_MAGI = 48,
    ADV_EVENT_TEXT_FAERIE_RING = 49,
    ADV_EVENT_TEXT_FAERIE_RING_VISITED = 50,
    // DoEventFlotsam, and the flotsam is the only object in this enum
    // with FOUR contiguous rows besides the stables: its four sizes
    // each have their own line, 51 the empty one and 52..54 the three
    // payouts. The run sits between the dragon city's 47 and the
    // fountain of fortune's 55, which is where the alphabet puts
    // "flotsam".
    ADV_EVENT_TEXT_FLOTSAM_NOTHING = 51,
    ADV_EVENT_TEXT_FLOTSAM_WOOD = 52,
    ADV_EVENT_TEXT_FLOTSAM_WOOD_AND_GOLD = 53,
    ADV_EVENT_TEXT_FLOTSAM_LARGE = 54,
    // DoEventFountain, the Fountain of FORTUNE - 55 is the reward and
    // 56 the already-drunk line, immediately before the fountain of
    // youth's own pair.
    ADV_EVENT_TEXT_FOUNTAIN_OF_FORTUNE = 55,
    ADV_EVENT_TEXT_FOUNTAIN_OF_FORTUNE_VISITED = 56,
    // The reward carries picture 0x0e, the same morale icon
    // do_event_watering_hole shows, and the pair is reward-then-visited
    // like the rest of this block.
    ADV_EVENT_TEXT_FOUNTAIN_OF_YOUTH = 57,
    ADV_EVENT_TEXT_FOUNTAIN_OF_YOUTH_VISITED = 58,
    ADV_EVENT_TEXT_GARDEN = 59,
    ADV_EVENT_TEXT_GARDEN_VISITED = 60,
    ADV_EVENT_TEXT_HUT_OF_MAGI = 61,
    // ONE reward row serves all three arms - the pictures are what
    // differ - and 63 is the already-visited line.
    ADV_EVENT_TEXT_IDOL = 62,
    ADV_EVENT_TEXT_IDOL_VISITED = 63,
    // 64 is the payout - a resource picture and its amount - and 65 the
    // picked-clean line.
    ADV_EVENT_TEXT_LEAN_TO = 64,
    ADV_EVENT_TEXT_LEAN_TO_EMPTY = 65,
    // 66 is the reward, 67 the already-read line and 68 the refusal a
    // hero gets while `level + 2*diplomacy` is under ten.
    ADV_EVENT_TEXT_LIBRARY = 66,
    ADV_EVENT_TEXT_LIBRARY_VISITED = 67,
    ADV_EVENT_TEXT_LIBRARY_UNWORTHY = 68,
    ADV_EVENT_TEXT_LIGHTHOUSE = 69,
    ADV_EVENT_TEXT_LITH_ONEWAY_EXIT_BLOCKED = 70,
    // DoEventMagicSchool - the School of Magic - and its rows sit under M,
    // immediately before the magic spring's, which is where the INTERNAL
    // name puts it and not where the displayed one would. 71 is the
    // two-picture choice offered with iMBType 10 (+1 Spell Power against
    // +1 Knowledge, pictures 0x21 and 0x22), 72 the already-taught line
    // and 73 the "under 1000 gold" refusal - the same triple, in the same
    // roles.
    ADV_EVENT_TEXT_MAGIC_SCHOOL_CHOOSE = 71,
    ADV_EVENT_TEXT_MAGIC_SCHOOL_VISITED = 72,
    ADV_EVENT_TEXT_MAGIC_SCHOOL_NO_GOLD = 73,
    // DoEventMagicSpring and DoEventMagicWell, two contiguous triples in
    // the same alphabetical run. Each spends one row on the refill, one
    // on the object being spent for the week or the day, and one on a
    // hero whose mana was already at its cap.
    ADV_EVENT_TEXT_MAGIC_SPRING = 74,
    ADV_EVENT_TEXT_MAGIC_SPRING_EMPTY = 75,
    ADV_EVENT_TEXT_MAGIC_SPRING_NO_ROOM = 76,
    ADV_EVENT_TEXT_MAGIC_WELL = 77,
    ADV_EVENT_TEXT_MAGIC_WELL_VISITED = 78,
    ADV_EVENT_TEXT_MAGIC_WELL_NO_ROOM = 79,
    ADV_EVENT_TEXT_MERC_CAMP = 80,
    ADV_EVENT_TEXT_MERC_CAMP_VISITED = 81,
    ADV_EVENT_TEXT_MERMAID_VISITED = 82,
    ADV_EVENT_TEXT_MERMAID = 83,
    // DoEventMine, and the mine is the one object in this enum whose rows
    // are SPLIT across the file. 84 is the prompt an unowned,
    // monster-guarded mine asks with iMBType 2 and 85 the line its cleared
    // tile shows; both sit between the mercenary camp's 80/81 and the
    // mystical garden's 92/93, which is where the alphabet puts "mine".
    // 187 is the same prompt for a mine that belongs to an ENEMY - a
    // single-consumer row out past the witch hut's block, so the ROLE is
    // what names it, as with WITCH_HUT_NO_SKILL at 190.
    ADV_EVENT_TEXT_MINE_GUARDED_PROMPT = 84,
    ADV_EVENT_TEXT_MINE_CLEARED = 85,
    // The wandering-stack outcome handlers, and the run is contiguous
    // because "monster" is a single alphabetical entry: 86 is the join
    // offer monsters_join asks with iMBType 2, 91 the surrender line
    // monsters_flee asks the same way, and both are sprintf formats
    // taking the creature name alone. 87 is SHARED by monsters_join and
    // monsters_sell_out - the line either refusal shows when the stack
    // wanted to fight anyway. 88..90 are monsters_sell_out's prompt,
    // split by count: 88 is the single-creature form taking (name,
    // gold), while for a real stack 89 is strcpy'd whole and 90 -
    // taking (count, name, gold) - is formatted into a 300-byte local
    // and strcat'd onto it.
    ADV_EVENT_TEXT_MONSTERS_JOIN_FORMAT = 86,
    ADV_EVENT_TEXT_MONSTERS_INSULTED = 87,
    ADV_EVENT_TEXT_MONSTERS_SELL_OUT_ONE_FORMAT = 88,
    ADV_EVENT_TEXT_MONSTERS_SELL_OUT_PREFIX = 89,
    ADV_EVENT_TEXT_MONSTERS_SELL_OUT_MANY_FORMAT = 90,
    ADV_EVENT_TEXT_MONSTERS_FLEE_FORMAT = 91,
    // 92 is the payout, 93 the already-harvested line.
    ADV_EVENT_TEXT_MYSTICAL_GARDEN = 92,
    ADV_EVENT_TEXT_MYSTICAL_GARDEN_EMPTY = 93,
    // DoEventOasis, and this pair is REVERSED against every other one
    // in this enum: 94 is the already-visited line and 95 the reward.
    ADV_EVENT_TEXT_OASIS_VISITED = 94,
    ADV_EVENT_TEXT_OASIS = 95,
    ADV_EVENT_TEXT_OBELISK = 96,
    ADV_EVENT_TEXT_OBELISK_VISITED = 97,
    ADV_EVENT_TEXT_OBSERVATORY = 98,
    ADV_EVENT_TEXT_PILLAR_OF_FIRE = 99,
    // DoEventPowerSchool, picture 0x21 = +1 Spell Power - the fourth
    // member of the primary-skill quartet above.
    ADV_EVENT_TEXT_POWER_SCHOOL = 100,
    ADV_EVENT_TEXT_POWER_SCHOOL_VISITED = 101,
    // DoEventPrison: the rescue line, the eight-hero refusal and the line
    // an already-emptied prison shows.
    ADV_EVENT_TEXT_PRISON_RESCUE = 102,
    ADV_EVENT_TEXT_PRISON_HERO_LIMIT = 103,
    ADV_EVENT_TEXT_PRISON_EMPTY = 104,
    // do_event_pyramid, and the pyramid has the longest run in this enum
    // after the stables: 105 is the yes/no prompt asked with iMBType 2,
    // 106 the sprintf FRAGMENT the spell name is quoted onto with the
    // pooled "%s'%s'.", 107 the -2 luck line an already-robbed pyramid
    // shows with the luck picture TWICE, 108 the strcat'd tail for a hero
    // whose wisdom is too low and 109 the one for a hero with no
    // spellbook. The run sits between the power school's 100/101 and the
    // rally flag's 110/111, which is where the alphabet puts "pyramid".
    ADV_EVENT_TEXT_PYRAMID_PROMPT = 105,
    ADV_EVENT_TEXT_PYRAMID_SPELL_PREFIX = 106,
    ADV_EVENT_TEXT_PYRAMID_ROBBED = 107,
    ADV_EVENT_TEXT_PYRAMID_NO_WISDOM_SUFFIX = 108,
    ADV_EVENT_TEXT_PYRAMID_NO_SPELLBOOK_SUFFIX = 109,
    // DoEventRallyFlag, and this pair is REVERSED like the oasis: 110
    // is the already-visited line and 111 the reward, which shows the
    // morale and luck pictures side by side.
    ADV_EVENT_TEXT_RALLY_FLAG_VISITED = 110,
    ADV_EVENT_TEXT_RALLY_FLAG = 111,
    ADV_EVENT_TEXT_REFUGEE_CAMP_RECRUIT_FORMAT = 112,
    // The resource-pile pickup line, SHARED by DoEventResource and the
    // customised-cell handler it delegates to. It is a sprintf format
    // taking the resource's own name with its first letter lower-cased,
    // which is why the handler copies the name out of gResourceNames
    // instead of passing it through. 113 sits directly after the refugee
    // camp's 112, which is where the alphabet puts "resource".
    ADV_EVENT_TEXT_RESOURCE_PICKUP_FORMAT = 113,
    ADV_EVENT_TEXT_SANCTUARY = 114,
    // DoEventScholar, and ONE row serves all three awards - the pictures
    // and their quantities are what differ, spell class 9 for a spell,
    // class 0x14 with a computed icon index for a secondary skill, and the
    // primary-skill picture 0x1f + skill for a stat point. 115 sits
    // directly after the resource pile's 113, which is where the alphabet
    // puts "scholar".
    ADV_EVENT_TEXT_SCHOLAR = 115,
    // DoEventSeaChest: 116 is the empty chest, 117 the sprintf format
    // taking the artifact name - the only row in this enum whose dialog
    // shows THREE pictures, the artifact plus a 0x24/1000 pair - and 118
    // the plain 1500-gold line. The run sits directly after the scholar's
    // 115, which is where the alphabet puts "sea chest".
    ADV_EVENT_TEXT_SEA_CHEST_EMPTY = 116,
    ADV_EVENT_TEXT_SEA_CHEST_ARTIFACT_FORMAT = 117,
    ADV_EVENT_TEXT_SEA_CHEST_GOLD = 118,
    ADV_EVENT_TEXT_SEPULCHER_PROMPT = 119,
    ADV_EVENT_TEXT_SEPULCHER_EMPTY = 120,
    ADV_EVENT_TEXT_SEPULCHER_TREASURE = 121,
    ADV_EVENT_TEXT_SHIPWRECK_PROMPT = 122,
    ADV_EVENT_TEXT_SHIPWRECK_EMPTY = 123,
    ADV_EVENT_TEXT_SHIPWRECK_TREASURE = 124,
    // DoEventSurvivor, the shipwreck survivor: 125 is a sprintf format
    // taking the artifact name, 126 the line a hero with all sixty-four
    // backpack slots full gets - and unlike every other artifact-bearing
    // object in this enum the survivor's cell carries the artifact id in
    // its RAW extra-info dword. The pair sits below the sirens' block,
    // which is where the alphabet puts "shipwreck survivor".
    ADV_EVENT_TEXT_SHIPWRECK_SURVIVOR_ARTIFACT_FORMAT = 125,
    ADV_EVENT_TEXT_SHIPWRECK_SURVIVOR_BACKPACK_FULL = 126,
    ADV_EVENT_TEXT_SHRINE1_PREFIX = 127,
    ADV_EVENT_TEXT_SHRINE2_PREFIX = 128,
    ADV_EVENT_TEXT_SHRINE3_PREFIX = 129,
    ADV_EVENT_TEXT_SHRINE_NO_WISDOM_SUFFIX = 130,
    ADV_EVENT_TEXT_SHRINE_NO_SPELLBOOK_SUFFIX = 131,
    // 132 is a sprintf format taking the experience the drowned troops
    // were worth, 133 the already-visited line and 134 the row a hero
    // with nothing to lose gets. The trio sits just below the stables'
    // block, which is where the alphabet puts "sirens".
    ADV_EVENT_TEXT_SIRENS_EXPERIENCE_FORMAT = 132,
    ADV_EVENT_TEXT_SIRENS_VISITED = 133,
    ADV_EVENT_TEXT_SIRENS_NO_LOSS = 134,
    // The scroll pickup line, SHARED by DoEventSpellScroll and the
    // customised-cell handler it delegates to. It is a sprintf format
    // taking the SPELL's name out of akSpellTraits, not an artifact name,
    // and the dialog shows it with picture class 9 - the spell class -
    // where every other artifact row in this enum uses 8.
    ADV_EVENT_TEXT_SPELL_SCROLL_FORMAT = 135,
    // DoEventStables, and this is the only object in the enum with FOUR
    // contiguous rows: the handler accumulates what it actually did into
    // a two-bit value and switches over it, so every combination of
    // "granted the movement" and "upgraded the Cavaliers" has its own
    // line. The two upgrade rows carry picture class 0x15 with extra 11,
    // the Champion.
    ADV_EVENT_TEXT_STABLES_NOTHING = 136,
    ADV_EVENT_TEXT_STABLES_MOVEMENT = 137,
    ADV_EVENT_TEXT_STABLES_UPGRADE = 138,
    ADV_EVENT_TEXT_STABLES_BOTH = 139,
    // ONE reward row serves both arms - the Sunday visit differs only
    // in showing the morale picture twice - and 141 is the
    // already-worshipped line.
    ADV_EVENT_TEXT_TEMPLE = 140,
    ADV_EVENT_TEXT_TEMPLE_VISITED = 141,
    ADV_EVENT_TEXT_THIEVES_DEN = 142,
    // The reward line carries picture 0x11 and the experience amount as
    // its quantity.
    ADV_EVENT_TEXT_TRAINING_GROUNDS = 143,
    ADV_EVENT_TEXT_TRAINING_GROUNDS_VISITED = 144,
    // DoEventTreasure, the treasure chest: 145 is the sprintf format
    // taking the artifact name. Its twin 146 belongs to DoTreasureDialog.
    // 145 sits directly after the training grounds' pair at 143/144,
    // which is where the alphabet puts "treasure chest".
    ADV_EVENT_TEXT_TREASURE_ARTIFACT_FORMAT = 145,
    ADV_EVENT_TEXT_TREASURE_GOLD_OR_EXPERIENCE = 146,
    // DoEventTreeOfKnowledge, the longest run in this enum after the
    // pyramid's: 147 is the already-taught line and then the three prices
    // take two rows apiece - 148 the free tree, 149/150 the 2000-gold
    // prompt and its refusal, 151/152 the ten-gems pair. The run sits
    // directly after the treasure chest's 145/146, which is where the
    // alphabet puts "tree of knowledge".
    ADV_EVENT_TEXT_TREE_OF_KNOWLEDGE_VISITED = 147,
    ADV_EVENT_TEXT_TREE_OF_KNOWLEDGE_FREE = 148,
    ADV_EVENT_TEXT_TREE_OF_KNOWLEDGE_GOLD_PROMPT = 149,
    ADV_EVENT_TEXT_TREE_OF_KNOWLEDGE_NO_GOLD = 150,
    ADV_EVENT_TEXT_TREE_OF_KNOWLEDGE_GEMS_PROMPT = 151,
    ADV_EVENT_TEXT_TREE_OF_KNOWLEDGE_NO_GEMS = 152,
    ADV_EVENT_TEXT_SUBTERRANEAN_BLOCKED = 153,
    // DoEventWagon, the run directly below the war school's - which is
    // where the alphabet puts "wagon" - and the only object in this enum
    // whose reward comes in TWO flavours: 154 is the resource payout (a
    // resource picture and its amount), 155 the sprintf format taking the
    // artifact name and 156 the already-looted line.
    ADV_EVENT_TEXT_WAGON_RESOURCE = 154,
    ADV_EVENT_TEXT_WAGON_ARTIFACT_FORMAT = 155,
    ADV_EVENT_TEXT_WAGON_EMPTY = 156,
    ADV_EVENT_TEXT_WAR_MACHINE_FACTORY_PROMPT = 157,
    // 158 is the two-picture choice offered with iMBType 10 (+1 Attack
    // against +1 Defense), 159 the already-trained line and 160 the
    // "under 1000 gold" refusal.
    ADV_EVENT_TEXT_WAR_SCHOOL_CHOOSE = 158,
    ADV_EVENT_TEXT_WAR_SCHOOL_VISITED = 159,
    ADV_EVENT_TEXT_WAR_SCHOOL_NO_GOLD = 160,
    // 161 is asked with iMBType 2 - the yes/no form whose answer the
    // handler reads back out of heroWindowManager::dialogReturn - 162 is a
    // sprintf format taking the artifact name, and 163 is the empty-tomb
    // line that costs -3 morale.
    ADV_EVENT_TEXT_WARRIOR_TOMB_PROMPT = 161,
    ADV_EVENT_TEXT_WARRIOR_TOMB_ARTIFACT_FORMAT = 162,
    ADV_EVENT_TEXT_WARRIOR_TOMB_EMPTY = 163,
    ADV_EVENT_TEXT_WATER_WHEEL_GOLD = 164,
    ADV_EVENT_TEXT_WATER_WHEEL_EMPTY = 165,
    ADV_EVENT_TEXT_WATERING_HOLE = 166,
    ADV_EVENT_TEXT_WATERING_HOLE_VISITED = 167,
    ADV_EVENT_TEXT_WHIRLPOOL = 168,
    ADV_EVENT_TEXT_WINDMILL_EMPTY = 169,
    ADV_EVENT_TEXT_WINDMILL_RESOURCE = 170,
    // All three take the secondary-skill name through sprintf; only the
    // first one actually teaches, and the roles follow from which arm of
    // the cascade reaches each row.
    ADV_EVENT_TEXT_WITCH_HUT_LEARN_FORMAT = 171,
    ADV_EVENT_TEXT_WITCH_HUT_KNOWN_FORMAT = 172,
    ADV_EVENT_TEXT_WITCH_HUT_FULL_FORMAT = 173,
    ADV_EVENT_TEXT_SHRINE_SPELL_KNOWN_SUFFIX = 174,
    ADV_EVENT_TEXT_BLACK_BOX_REWARD_FORMAT = 175,
    ADV_EVENT_TEXT_BLACK_BOX_LOSE_MANA_FORMAT = 176,
    ADV_EVENT_TEXT_BLACK_BOX_GAIN_MANA_FORMAT = 177,
    ADV_EVENT_TEXT_BLACK_BOX_LOSE_MORALE_FORMAT = 178,
    ADV_EVENT_TEXT_BLACK_BOX_GAIN_MORALE_FORMAT = 179,
    ADV_EVENT_TEXT_BLACK_BOX_LOSE_LUCK_FORMAT = 180,
    ADV_EVENT_TEXT_BLACK_BOX_GAIN_LUCK_FORMAT = 181,
    ADV_EVENT_TEXT_BLACK_BOX_LOSE_TREASURE_FORMAT = 182,
    ADV_EVENT_TEXT_BLACK_BOX_GAIN_TREASURE_FORMAT = 183,
    ADV_EVENT_TEXT_BLACK_BOX_LEARN_SPELL_FORMAT = 184,
    ADV_EVENT_TEXT_BLACK_BOX_CREATURE_JOINS_FORMAT = 185,
    ADV_EVENT_TEXT_BLACK_BOX_CREATURES_JOIN_FORMAT = 186,
    ADV_EVENT_TEXT_MINE_DEFENDED_PROMPT = 187,
    ADV_EVENT_TEXT_BLACK_BOX_LEARN_SPELLS_FORMAT = 188,
    ADV_EVENT_TEXT_ABANDONED_SHIPYARD = 189,
    // The row the same handler shows when the cell carries no skill at
    // all (the WitchHutNoSkillMask encoding, i.e. a -1 in the seven-bit
    // field). It sits well outside the witch hut's own alphabetical run,
    // so the ROLE is what names it.
    ADV_EVENT_TEXT_WITCH_HUT_NO_SKILL = 190
};

// The Fountain of Fortune's luck tiers, and the domain is closed by
// construction. The VALUES are the luck the fountain grants, which is why
// the enumerators are spelled as the amounts; only the cursed tier and
// the three positive ones carry a hero flag bit, so 0 has no arm.
enum EFountainLuck {
    FOUNTAIN_LUCK_CURSED = -1,
    FOUNTAIN_LUCK_NONE = 0,
    FOUNTAIN_LUCK_PLUS_1 = 1,
    FOUNTAIN_LUCK_PLUS_2 = 2,
    FOUNTAIN_LUCK_PLUS_3 = 3
};

// The tree-price selector enum WiseTreePrices lives with WiseTreeInfo in
// mapcell.h. DoEventTreeOfKnowledge switches over it with the decrement
// chain and sends anything else straight to the experience award, which
// is why the count enumerator has no arm of its own.

// The domain is closed by construction: DoEventSeaChest switches over it
// with the decrement chain and sends anything else straight to the
// pick-up.
enum SeaChestRewardTypes {
    const_sea_chest_nothing = 0,
    const_sea_chest_gold = 1,
    const_sea_chest_artifact = 2
};

// The scholar's award selector enum ScholarAwards lives in mapcell.h.

// DoEventFlotsam's size selector, held in the cell's own extra-info
// dword. The domain is closed by construction. The enumerators are
// spelled for what each slot pays, which is what the four advevent.txt
// rows above describe.
enum EFlotsamSize {
    FLOTSAM_NOTHING = 0,
    FLOTSAM_WOOD = 1,
    FLOTSAM_WOOD_AND_GOLD = 2,
    FLOTSAM_LARGE = 3
};

// DoEventStables' report selector: a two-bit accumulator the handler
// builds as it goes - bit 0 set when the movement bonus was granted, bit
// 1 when a stack of Cavaliers was upgraded - and then switches over to
// pick one of the four advevent.txt rows above. The domain is complete
// and closed by construction.
enum EStablesResult {
    STABLES_NOTHING = 0,
    STABLES_MOVEMENT = 1,
    STABLES_UPGRADE = 2,
    STABLES_MOVEMENT_AND_UPGRADE = 3
};

// DoCombat raises it across the whole interactive battle (set to 1
// right after the mouse pointer swap, cleared just before the final
// ShowPointer) - an "a combat is on screen" latch by role.
extern int gbInCombat;

// advManager::FizzleCenter's sound selector, also the second argument of
// advManager::HeroLoses.
enum EFizzleSound {
    FIZZLE_SOUND_KILL_FADE = 0,
    FIZZLE_SOUND_PICKUP = 1
};

#endif
