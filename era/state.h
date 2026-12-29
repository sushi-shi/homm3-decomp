#ifndef ERA_STATE_H
#define ERA_STATE_H

struct type_point;

namespace Era {
// Saved identifiers are stable. Append new fields and keep the meaning of
// each index local to its rule. A zero value is represented by absence.
enum Field { ShrineDay = 1, DisableNecromancy, PrimaryCredit, CarriedCredit, Peons, MineDays, Mithril, AITarget,
             MonsterLoot, LootChoice, ScholarPool, CarriedScholar, TavernReturn,
             SiteOwner, ScholarSeen, CoverWeek, CoverExpiry, CoverVisitors, CoverKnown,
             TyrantPlayer, InvaderTeam, BannerExpiry, BannerSpeed, Variation,
             BannedVisit, BannedSubtype, BannedUntil, DrainMana, DrainGold,
             DrainMovement, SealedSlot, DragonNames, Credit, Debt, DailyDue, Interest, BankDate,
             LoanResource, LoanDebt, StackType, StackCount, StackXP, StackBanner,
             BannerOrdersSaved, BannerCount, Reborn, CarriedReborn, Outlaws, OutlawDay, PriceOnHead, WantedNotice,
             Achievements, NightEvents, AssassinsHired, NeutralOwner, EstateChoice, BankNoMorale, LandmarkState, PersonalState, BorrowedSkill, LandmarkDay, LandmarkRoll, KarmicBattles, ScriptSeed, RuneSpell, SummonedWeek, WeekSchedule, WanderingTroops, Coffer, CofferSeed, ChestHex, HermitWealth, AsmodeusPower, CommanderState, CarriedCommander, GearSeed, GearDisabled, TrainedType, HenchState, HenchOverride, CarriedHench, MithrilCache, SpeciesProgress, CaveGoods, CaveWeek, RoguePlans, RogueLead, MineBoost, TownTerrain, EnhancedSite, ChangedOffer, MachineLevel, MachineDisabled, MachineStock, MachineWeek, WorkshopDay, WorkshopCount, CarriedMachine, TavernScore, TavernDate, ContractsWeek, OfferedBand, HiredBand, FortGuard, ExpansionDate, TownInvestment, SpyRecord, RejectRogues, EstateGoods,
             RuleMask, RogueRaid, OriginalItem, GuardedBanner,
             ConstructionDay, ConstructionCount, ReadSign, MessageMask, PrayerWeek, BankTimer, TrainingBaseline, CheatMode, EditorUses, TrainerState, MixedFormation, AITownVisit, AIUnsafe, AILith, CareerState, CarriedCareer, ScholarDate, NobleGrowth, PlunderedTown, OfficerUnlock, TreatedUnit, CurrentMagicWeek, PreviousStock, ChallengeChoice, NeutralCapDay, NeutralExcess, EnhancementOptions,
             MarketTeam, CampTeam, CampWeek, CampQuantity,
             ResearchLocks, ResearchPending, ResearchDay, ResearchQueue,
             FestivalSeed, LevelNotice, LastField };
int tile(const type_point& point);
int read(Field field, int index);
void store(Field field, int index, int value);
}
#endif
