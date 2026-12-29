#ifndef HOMM3_ERA_WOG_TEXT_H
#define HOMM3_ERA_WOG_TEXT_H

namespace Era {
namespace Wog {
// The installed zmess00.txt supplies these messages in the player's language.
// Keep the original sheet positions explicit so adding a name cannot shift others.
enum Message {
    DemolitionWarning = 1,
    ConfirmDemolition = 2,
    RemoveGhosts = 3,
    GhostsNotReady = 4,
    RestoreHall = 5,
    ConfirmRestoration = 6,
    NoGhosts = 7,
    PayInhabitants = 8,
    ConfirmPayment = 9,
    NotEnoughGold = 10,
    FightInhabitants = 11,
    Salvage = 12,
    InhabitantsWon = 13,
    ChooseFaction = 14,
    MoreSalvage = 15,
    DailyDemolitionLimit = 16,
    VisitorRequired = 17,
    NotEnoughMovement = 18,
    ArmyTooWeak = 19,
    RuinClosed = 22,
    RuinOpen = 23,
    HeroTooInexperienced = 30,
    RecoverGrail = 31,
    BackpackFull = 32,
    RuinBlocked = 33,

    SpellReadyMany = 34,
    SpellReadyOne = 35,
    AcidBreath = 36,
    HalflingLuck = 37,
    DwellingStocked = 41,
    DwellingCaptured = 42,
    DwellingClaimedToday = 43,
    DwellingEmpty = 44,
    EmissaryAlreadyPresent = 45,
    EmissaryGreeting = 46,
    EmissaryJoined = 47,
    EmissaryGone = 48,
    DismissEmissary = 49,
    EmissaryNeedsHero = 50,
    OneEmissaryPerHero = 51,
    LoseEmissaryPoints = 52,
    NoBlessing = 53,
    EmissaryBlessing = 54,
    PeacefulEmissary = 59,
    NoCurses = 70,
    CurseDuration = 71,
    PermanentCurse = 72,

    Fear = 121,
    AnswerRiddle = 122,
    VisitForbidden = 124,
    FollowersForbidden = 125,
    CorrectAnswer = 190,
    WrongAnswer = 191,
    PyramidName = 194,
    SphinxName = 196,
    PowerStoneCaption = 205,
    ChooseAttackOrder = 227,
    Melee = 228,
    MeleeAndReturn = 229,
    Shoot = 230,
    StrikeAndReturn = 231,
    StrikeAndStay = 232,
    CastSpell = 233,
    CombineSylvanCentaurs = 234,
    WerewolfBiteOne = 235,
    WerewolfBiteMany = 236
};

const char* emissarySkill(int kind);
const char* curseName(int kind);
const char* powerStoneName(int subtype);
const char* powerStoneNotice(int stone, bool dead);
const char* powerStoneHint(int stone, bool dead);
bool russianSpellDescriptions();
}

const char* wogText(Wog::Message message);
}
#endif
