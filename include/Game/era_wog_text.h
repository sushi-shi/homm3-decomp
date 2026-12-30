#ifndef HOMM3_ERA_WOG_TEXT_H
#define HOMM3_ERA_WOG_TEXT_H

namespace Era {
namespace Wog {
// The installed zmess00.txt supplies these messages in the player's language.
// Keep the original sheet positions explicit so adding a name cannot shift others.
enum Message {
    SpellReadyMany = 34,
    SpellReadyOne = 35,
    AcidBreath = 36,
    HalflingLuck = 37,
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
    VisitForbidden = 124,
    FollowersForbidden = 125,
    PyramidName = 194,
    SphinxName = 196,
    ChooseAttackOrder = 227,
    Melee = 228,
    MeleeAndReturn = 229,
    Shoot = 230,
    StrikeAndReturn = 231,
    StrikeAndStay = 232,
    CastSpell = 233,
};

const char* emissarySkill(int kind);
const char* curseName(int kind);
const char* powerStoneName(int subtype);
bool russianSpellDescriptions();
}

const char* wogText(Wog::Message message);
}
#endif
