#ifndef ERA_RULE_API_H
#define ERA_RULE_API_H

#include "era_choices.h"

// Private game/DLL boundary. Only api/game.luau is visible to an author.
// The game owns identities, eligibility, costs and the final world projection.
// The DLL runs pure rules, resolves distributions and owns their typed records.
#ifndef _WIN32
#ifndef __cdecl
#define __cdecl
#endif
#endif

#pragma pack(push, 4)
namespace Era {
struct Error;
struct NativeGame;
namespace Rules {
enum {
    Resources = 8, Skills = 28, Creatures = 197, Items = 171, ArmySize = 7,
    MaxChoices = 16, MaxCalls = 64, MaxBranches = 256, MaxEffects = 32,
    MaxState = 4096, MaxSave = 4 * 1024 * 1024
};

enum Moment { Value, Use, Dawn, Dusk, Deploy, Round, Hit, Acted, Result, Gain, Moments };
enum Controller { EitherController, HumanController, ComputerController };
enum Owner { Stateless, Player, Hero, Site, Species, Companion, BattleStack, SideTargetRound, Owners };
enum Source {
    Physical, Spell, Roster, Mastery, Experience, Recovery, Price,
    Project, Market, Visit, Journey, Training,
    Income, Service, ClosePlayer, CloseHero, Deployment, NewRound,
    Melee, Defending, Strike, MoveOrder, MeleeOrder, ShootOrder, CastOrder,
    EncounterEnd, Earned, Attribute, Sources
};
// A named ability owns a subset of these numerical attributes. Their
// values have no write authority. Chance uses basis points.
enum Metric { Cost, Reward, Power, Chance, Limit, Duration, Growth, Health, Metrics };
// Creature prices use the seven resources in the game table.
enum UnitStat { UnitAttack, UnitDefense, UnitHealth, UnitSpeed, UnitShots, UnitGrowth, UnitCost,
                UnitStats = UnitCost + 7 };
enum Operation { Resource, Pool, Recruit, Item, Advance, Apply, Fight, Summon, Recover, Act, Operations };
enum PoolId { Mana, Movement };
enum Track {
    Xp = CatalogTrackExperience, Level = CatalogTrackLevel, Credit = CatalogTrackCredit,
    Practice = CatalogTrackPractice, AttackPoints = CatalogTrackAttack, DefensePoints = CatalogTrackDefense,
    PowerPoints = CatalogTrackPower, KnowledgePoints = CatalogTrackKnowledge, Tracks = CatalogTrackNamesCount
};
enum Condition {
    Stunned = CatalogConditionStunned, Braced = CatalogConditionBraced, Blessed = CatalogConditionBlessed,
    Blind = CatalogConditionBlind, Petrified = CatalogConditionPetrified, Paralyzed = CatalogConditionParalyzed,
    Afraid = CatalogConditionAfraid, FearWard = CatalogConditionFearWard, Poison = CatalogConditionPoison,
    Enraged = CatalogConditionEnraged, Silenced = CatalogConditionSilenced, Berserk = CatalogConditionBerserk,
    Conditions = CatalogConditionNamesCount
};
enum Ability { Bolt = CatalogAbilityBolt, Shot = CatalogAbilityShot, Pursue = CatalogAbilityPursue, Abilities = CatalogAbilityNamesCount };
enum Outcome { Win, Loss, Retreat, Surrender, Peace, Outcomes };
enum Direction { Bearer, Opponent };
enum Placement { Crypt, Garden, Treasury, Shrine, Stone, Hut, Windmill, Placements };

// A trigger describes a real attachment. A negative filter means unrestricted.
// Indices, source and ownership are internal. No handle or slot reaches Luau.
struct Trigger {
    int binding;
    Moment moment;
    Owner owner;
    Source source;
    int skill, worn, creature, object, subtype, track, encounter, stat;
    int rank, living, permanent, companion, defender;
    Controller controller;
    // A single status reaction first checks immunity on its recipient.
    int status;
    Direction recipient;
    // A native site can choose the command before asking the rule for
    // a quote. Ordinary visits expose their commands on the public menu.
    int staged;
    int low, high, choiceCount;
    // A party selection quotes a quantity of the chosen kind. A negative
    // growth rate means all of that kind.
    int troopRate, minimumTroops;
    char name[96], title[80];
    unsigned scatter;
    char choices[MaxChoices][33];
    char labels[MaxChoices][96];
    int bill[Resources];
};

struct Encounter {
    char name[65];
    int creature[ArmySize], count[ArmySize];
};

struct Party {
    int level, power, mana, maxMana, movement;
    int experience, specialty;
    int inTown, garrison, guild, schools;
    int skills[Skills], worn[Items], troops[Creatures];
};

struct DayView {
    int day, funds[Resources], income[Resources];
    int players, levelLimit, mithril;
    int choice, quantity, price[Resources];
};

// Optional catalog entries are one-based here so an empty snapshot
// can be zero-initialized by both compilers.
struct Amount {
    int creature, resource, quantity;
};

inline Amount unitsOf(int unit, int count=1)
{
    Amount result = {unit + 1, 0, count};
    return result;
}

inline Amount priceOf(int material, int unit=-1)
{
    Amount result = {unit + 1, material + 1, 1};
    return result;
}

struct Facts {
    int hero;
    Party party;
    int base, rank;
    Amount amount;
    DayView day;
    int round;
    int sourceHP, targetHP, lostHP;
    int kills, distance;
    int outcome, worth, experience, difficulty;
    int opposition[Creatures];
    int before, after;
};

// Construct with zero initialization. The engine stamps a subject separately
// from the owner, e.g. two heroes serving the same treasury.
struct Call {
    int trigger;
    unsigned owner, subject;
    Facts view;
};

struct Batch {
    const Call* calls;
    unsigned count;
    int minimum, maximum; // native bounds for a single quantity
};

struct Effect {
    int call;
    Operation op;
    int id, amount;
    Direction to;
};

// All pointers below belong to the quote until discard. The game checks every
// reachable outcome, including the empty ones, before asking for a commit.
struct Branch {
    int value;
    double probability; // presentation and AI only
    unsigned count;
    const Effect* effects;
    const char* receipt; // disclosed fields of a proposed account or personal record
};

struct Quote {
    void* token;
    unsigned count;
    const Branch* branches;
};

enum Receipt { Stale = -1, AlreadyAccepted = -2, Refused = -3 };

// No allocations, callbacks or exception objects cross the compiler boundary.
// The game checks its actor, native costs and capacity again before accept.
// A successful accept returns an index into this quote, including index zero.
struct Api {
    void* session;
    void (__cdecl *close)(void*);
    int (__cdecl *setting)(void*, const char*);
    unsigned triggerCount;
    const Trigger* triggers;
    unsigned encounterCount;
    const Encounter* encounters;
    int (__cdecl *prepare)(void*, const Batch*, Quote*, Error*);
    // Evaluate a dependent scalar on a proposed branch without applying
    // its records, e.g. the new attack strength offered for a species.
    int (__cdecl *project)(void*, const Quote*, unsigned, const Batch*, int*, Error*);
    int (__cdecl *accept)(void*, const Batch*, Quote*, Error*);
    void (__cdecl *discard)(Quote*);
    void (__cdecl *start)(void*, unsigned seed);
    int (__cdecl *save)(void*, void*, unsigned, Error*);
    int (__cdecl *load)(void*, const void*, unsigned, Error*);
    int (__cdecl *battle)(void*, int phase, Error*);
    void (__cdecl *expire)(void*, Owner, unsigned identity);
    // Only the native menu for the principal can ask for its own choice
    // label, switch state or explicitly disclosed receipt fields.
    int (__cdecl *describe)(void*, unsigned trigger, unsigned identity, char*, unsigned capacity);
    const NativeGame* game;
    void (__cdecl *configure)(void*, const char*, int);
    int (__cdecl *measure)(void*, const char*, Metric, int, int, int, int, int, const Amount*, Error*);
};
enum BattlePhase { Enter, Retry, Settle, Abandon, EndRound };
typedef int (__cdecl *OpenRules)(unsigned schema, unsigned size, const char* pack, const char* profile,
                                 unsigned length, Api* api, Error* error);
}
}
#pragma pack(pop)
#endif
