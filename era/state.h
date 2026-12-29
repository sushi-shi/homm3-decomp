#ifndef ERA_STATE_H
#define ERA_STATE_H

struct type_point;

namespace Era {
// Saved identifiers are stable. Append new fields and keep the meaning of
// each index local to its rule. A zero value is represented by absence.
// Gaps are retired slots. Keep each following field at its saved offset.
enum Field { ShrineDay = 1, DisableNecromancy, PrimaryCredit, CarriedCredit, Peons, MineDays, Mithril,
             AITarget, MonsterLoot, ScholarPool = 11, CarriedScholar, TavernReturn, SiteOwner,
             ScholarSeen, CoverWeek, CoverExpiry, CoverVisitors, CoverKnown, TyrantPlayer, InvaderTeam,
             Variation = 24, DragonNames = 32, StackType = 40, StackCount, StackXP, StackBanner,
             BannerOrdersSaved, BannerCount, Reborn, CarriedReborn, Outlaws, OutlawDay, PriceOnHead,
             WantedNotice, Achievements, NightEvents, AssassinsHired, NeutralOwner, BankNoMorale = 57,
             LandmarkState, PersonalState, BorrowedSkill, LandmarkDay, LandmarkRoll, KarmicBattles,
             ScriptSeed, RuneSpell, SummonedWeek, WeekSchedule, WanderingTroops, Coffer, CofferSeed,
             ChestHex, HermitWealth, AsmodeusHero, CommanderState, CarriedCommander, GearSeed,
             GearDisabled, TrainedType, HenchState, HenchOverride, CarriedHench, MithrilCache,
             SpeciesProgress, CaveGoods, CaveWeek, RoguePlans, RogueLead, MineBoost, EnhancedSite = 90,
             ChangedOffer, MachineLevel, MachineDisabled, MachineStock, MachineWeek, WorkshopDay,
             WorkshopCount, CarriedMachine, TavernScore, TavernDate, ContractsWeek, OfferedBand,
             HiredBand, FortGuard, ExpansionDate, TownInvestment, SpyRecord, RejectRogues,
             RuleMask = 110, RogueRaid, OriginalItem, GuardedBanner, ConstructionDay, ConstructionCount,
             ReadSign, MessageMask, PrayerWeek, BankTimer, TrainingBaseline, TrainerState = 123,
             MixedFormation, AITownVisit, AIUnsafe, AILith, CareerState, CarriedCareer, ScholarDate,
             OfficerUnlock = 133, TreatedUnit, CurrentMagicWeek, PreviousStock,
             ChallengeChoice, NeutralCapDay, NeutralExcess, EnhancementOptions, MarketTeam, CampTeam,
             CampWeek, CampQuantity, ResearchLocks, ResearchPending, ResearchDay, ResearchQueue,
             FestivalSeed, LevelNotice, Preparation, StepStart, GatheredTroops, PrayerGroup,
             MinorArtifacts, RobbedMine, AIRoster, AIOutfit, LostUpgrade, StackPace, LastAnswer,
             AlternateAttack, GivenTown, LastEscape, BanditHero = 167, AssassinsIdle, TownGate,
             TowerTraining, LeftTroops, ClassPicture, SpellDrift, CastPending, DruidDraw, MasterMemory,
             KeptMachines, TentHealed, BattleOwner, BankFight, EnemyLuck, SharedRank, SkeletonCount,
             MarketHero, LastShot = 187, SpellWard, SpeciesLessons, CatapultDisabled = 191, FactoryOwner,
             TurnStart, MinutesPlayed, ScoutGoods, TownRuin, EasyBuilding, MachinesBefore, ManaArrowHit,
             RebornDraws, GodsHome, BookClosed, WorldSight, RuleSettings, CommanderDue, TrainedPlayer,
             Fates, PlaceLocks, TrainingBegun, BirthCount, EmissaryPoints, CarriedEmissary, AbyssVisit,
             MarketSpell, MarketVisit, ForestFire, BattleBookmark, TrainingChoices, WarfareShown,
             HermitStudent, BankRewardState, SiteReplay, StartingAlliance, LegacySiteOwner,
             AISearchRadius, ArtifactBans, ModuleName, ModuleValue, CaveTreasure, MachineStockpile = 231,
             CurseItem, AIGrowthWeek, RuleDawn, RuleDusk, RuleCredits, RulePractice,
             AsmodeusPower = 239, GuardSight, LocatorOrder,
             AttachedState, AttachedPersonal, AttachedRoll, AttachedDay, LastField };
// Saved ArtifactBans[0] always maps bits 0..26 to IDs 144..170, even if the table grows.
enum { FirstExtraBan = 144, ExtraBanCount = 27 };
int tile(const type_point& point);
int read(Field field, int index);
void store(Field field, int index, int value);
void restoreSearchDistance();
}
#endif
