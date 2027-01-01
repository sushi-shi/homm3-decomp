#ifndef ERA_STATE_H
#define ERA_STATE_H

struct type_point;

namespace Era {
// Saved identifiers are stable. Append new fields and keep the meaning of
// each index local to its rule. A zero value is represented by absence.
// Gaps are retired slots. Keep each following field at its saved offset.
enum Field { Mithril = 7,
             MonsterLoot = 9, SiteOwner = 14,
             CoverExpiry = 17,
             ScriptSeed = 64, WanderingTroops = 68, MithrilCache = 81,
             CarriedMachine = 98,
             TrainerState = 123,
             MixedFormation,
             CurrentMagicWeek = 135,
             LevelNotice = 150, StepStart = 152,
             BankFight = 180,
             WorldSight = 203, UnsettledExperience = 205,
             Fates = 207, EmissaryPoints = 211, CarriedEmissary, ForestFire = 216, BattleBookmark, JoinedSkillShown = 219,
             BankRewardState = 221, SiteReplay, StartingAlliance, LegacySiteOwner,
             ArtifactBans = 226, MachineStockpile = 231,
             CurseItem,
             WideCreature = 246, LastField };
// Saved ArtifactBans[0] always maps bits 0..26 to IDs 144..170, even if the table grows.
enum { FirstExtraBan = 144, ExtraBanCount = 27 };
int tile(const type_point& point);
int read(Field field, int index);
void store(Field field, int index, int value);
// False if so many more numbers would pass the limit of a saved game.
bool fitsState(int change);
}
#endif
