#ifndef ERA_STATE_H
#define ERA_STATE_H

struct type_point;

namespace Era {
// Saved identifiers are stable. Append new fields and keep the meaning of
// each index local to its rule. A zero value is represented by absence.
// TownTerrain, BannerExpiry, BannerSpeed, the fields from BannedVisit to SealedSlot, CurseKind,
// SealedItem and BlessingsGone are no longer written, only their places stay.
enum Field { ShrineDay = 1, DisableNecromancy, PrimaryCredit, CarriedCredit, Peons, MineDays, Mithril, AITarget,
             MonsterLoot, LootChoice, ScholarPool, CarriedScholar, TavernReturn,
             SiteOwner, ScholarSeen, CoverWeek, CoverExpiry, CoverVisitors, CoverKnown,
             TyrantPlayer, InvaderTeam, BannerExpiry, BannerSpeed, Variation,
             BannedVisit, BannedSubtype, BannedUntil, DrainMana, DrainGold,
             DrainMovement, SealedSlot, DragonNames, Credit, Debt, DailyDue, Interest, BankDate,
             LoanResource, LoanDebt, StackType, StackCount, StackXP, StackBanner,
             BannerOrdersSaved, BannerCount, Reborn, CarriedReborn, Outlaws, OutlawDay, PriceOnHead, WantedNotice,
             Achievements, NightEvents, AssassinsHired, NeutralOwner, EstateChoice, BankNoMorale, LandmarkState, PersonalState, BorrowedSkill, LandmarkDay, LandmarkRoll, KarmicBattles, ScriptSeed, RuneSpell, SummonedWeek, WeekSchedule, WanderingTroops, Coffer, CofferSeed, ChestHex, HermitWealth, AsmodeusHero, CommanderState, CarriedCommander, GearSeed, GearDisabled, TrainedType, HenchState, HenchOverride, CarriedHench, MithrilCache, SpeciesProgress, CaveGoods, CaveWeek, RoguePlans, RogueLead, MineBoost, TownTerrain, EnhancedSite, ChangedOffer, MachineLevel, MachineDisabled, MachineStock, MachineWeek, WorkshopDay, WorkshopCount, CarriedMachine, TavernScore, TavernDate, ContractsWeek, OfferedBand, HiredBand, FortGuard, ExpansionDate, TownInvestment, SpyRecord, RejectRogues, EstateGoods,
             RuleMask, RogueRaid, OriginalItem, GuardedBanner,
             ConstructionDay, ConstructionCount, ReadSign, MessageMask, PrayerWeek, BankTimer, TrainingBaseline, CheatMode, CheatChoice, TrainerState, MixedFormation, AITownVisit, AIUnsafe, AILith, CareerState, CarriedCareer, ScholarDate, NobleGrowth, PlunderedTown, OfficerUnlock, TreatedUnit, CurrentMagicWeek, PreviousStock, ChallengeChoice, NeutralCapDay, NeutralExcess, EnhancementOptions,
             MarketTeam, CampTeam, CampWeek, CampQuantity,
             ResearchLocks, ResearchPending, ResearchDay, ResearchQueue,
             FestivalSeed, LevelNotice, Preparation, StepStart, GatheredTroops, PrayerGroup, MinorArtifacts, RobbedMine, AIRoster, AIOutfit, LostUpgrade, StackPace, LastAnswer, AlternateAttack, GivenTown, LastEscape, CurseKind, SealedItem, BanditHero, AssassinsIdle, TownGate, TowerTraining, LeftTroops, ClassPicture, SpellDrift, CastPending, DruidDraw, MasterMemory, KeptMachines, TentHealed, BattleOwner, BankFight, EnemyLuck, SharedRank, SkeletonCount, MarketHero, EstateGift, EstateTold, LastShot, SpellWard, SpeciesLessons, BlessingsGone, CatapultDisabled, FactoryOwner, TurnStart, MinutesPlayed, ScoutGoods, TownRuin, EasyBuilding, MachinesBefore, ManaArrowHit, RebornDraws, GodsHome, BookClosed, WorldSight, ClassOptions, CommanderDue, TrainedPlayer, Fates, PlaceLocks, TrainingBegun, BirthCount,
             EmissaryPoints, CarriedEmissary, AbyssVisit, MarketSpell, MarketVisit, ForestFire,
             BattleBookmark, TrainingChoices, WarfareShown, HermitStudent, BankRewardState, SiteReplay, StartingAlliance,
             LegacySiteOwner, AISearchRadius, ArtifactBans, ModuleName, ModuleValue,
             CaveTreasure = 229, MachineStockpile = 231, CurseItem = 232, AIGrowthWeek = 233,
             RuleDawn, RuleDusk, RuleCredits, RulePractice, ArtifactWeek, AsmodeusPower, GuardSight, LocatorOrder, LastField };
// Saved ArtifactBans[0] always maps bits 0..26 to IDs 144..170, even if the table grows.
enum { FirstExtraBan = 144, ExtraBanCount = 27 };
int tile(const type_point& point);
int read(Field field, int index);
void store(Field field, int index, int value);
void restoreSearchDistance();
}
#endif
