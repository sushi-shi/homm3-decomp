// The two kinds of artifact changes made alongside secondary skills.
extern THeroSpecificAbility g_heroSpecificAbilitiesImp[kNumHeroes];

namespace SkillFindings {

// WoG 3, 912-960. Options 776 and 786 rewrite the underlying descriptions.
// The extra sentences still belong to their individual WoG options.
static void captions(bool enabled, bool limits)
{
    const char* skill = akSSkillTraits[eSecSkillEagleEye].m_levelDescriptions[0];
    const char* bonus = strstr(skill, "Bonus 1st or 2nd level spell when gaining a level");
    const char* counter = strstr(skill, "10% chance to counter enemy beneficial spell");
    check(strstr(skill, "Reduces the opponent's magic skills") &&
          (enabled ? bonus && counter && bonus < counter : !bonus && !counter),
          "Elemental Suppression keeps the Eagle Eye options in the order of the two rules");

    const char* targ = akArtifactTraits[eArtifactTargOfTheRampagingOgre].m_description;
    check((strstr(targ, "Provokes a fight with 30 Ogres") != NULL) == enabled,
          "The Targ's own description mentions the weekly fight only under option 102");
    const char* bird = akArtifactTraits[eArtifactBirdOfPerception].m_description;
    const char* griffins = strstr(bird, "Gives you 6 Royal Griffins");
    const char* end = strstr(bird, "{Suppressing Artifact}");
    check(end && strstr(bird, "all schools by 1 level") &&
          (enabled ? griffins && griffins < end && !strstr(griffins + 1, "Gives you 6 Royal Griffins") : !griffins),
          "The Bird's weekly troops appear once before the suppressing artifact label when option 102 is on");

    const char* ring = akArtifactTraits[eArtifactDiplomatsRing].m_description;
    const char* price = strstr(ring, "Reduces the surrender price by 10%");
    const char* trade = strstr(ring, "may be traded to double");
    const char* negotiation = strstr(ring, "Allows negotiation with monsters");
    const char* cap = strstr(ring, " Max at ");
    check(price && (enabled ? trade && negotiation && price < trade && trade < negotiation : !trade && !negotiation),
          "The Ring keeps bargaining first, then the weekly trade and then negotiation when enabled");
    check(limits ? negotiation && cap && negotiation < cap && strstr(cap, "100 additional units per stack") : !cap,
          "The weekly limit follows both bonuses on Impossible and stays hidden on Easy");

    const char* emblem = akArtifactTraits[eArtifactEmblemOfCognizance].m_description;
    check(strstr(emblem, "all schools by 2 level") &&
          (strstr(emblem, "15 gold per troop") != NULL) == enabled &&
          (strstr(emblem, "Max at 10000 additional gold.") != NULL) == limits,
          "The Emblem adds its weekly gold and the difficulty limit without losing suppression");
}

static void plainCaptions()
{
    captions(false, false);
}

static void enhancedCaptions()
{
    const int previous = gpGame->sSetup.difficulty;
    // The scenario applies the descriptions when it opens, before the first turn.
    if (previous != 0) {
        gpGame->sSetup.difficulty = 0;
        check(Era::beginScenario(false), "Open the Easy map with both artifact enhancements");
    }
    captions(true, false);
    gpGame->sSetup.difficulty = 4;
    check(Era::beginScenario(false), "Open the Impossible map with both artifact enhancements");
    captions(true, true);
    gpGame->sSetup.difficulty = previous;
}

// Advanced Classes 569 changes the per-level specialty coefficient only.
// Read the actual bonuses in thousandths. The game
// returns the chance of a spell getting through Resistance.
struct Factors {
    int raised, archery, eagle, success;
    explicit Factors(const hero& h)
        : raised(int(h.GetNecromancyFactor(true) * 1000 + 0.5f)),
          archery(int(h.GetArcheryFactor() * 1000 + 0.5f)),
          eagle(int(h.GetEagleEyeChance() * 1000 + 0.5f)),
          success(int(h.GetMagicResistanceFactor() * 1000 + 0.5f)) {}

    bool same(const Factors& other) const
    {
        return raised == other.raised && archery == other.archery &&
               eagle == other.eagle && success == other.success;
    }
};

static void starters(bool classes)
{
    // The class rules install their percentages after the map opens (2946).
    if (classes)
        Era::careerRates();
    check(Era::advancedClasses() == classes && Era::canLearnInBattle() == !classes,
          "Advanced Classes bypasses ordinary Eagle Eye learning despite changing its percentage");
    hero& h = *gpGame->GetHero(eHeroCuthbert);
    h.playerOwner = 0;
    h.SetSS(eSecSkillNecromancy, eMasteryBasic);
    h.SetSS(eSecSkillArchery, eMasteryBasic);
    h.SetSS(eSecSkillEagleEye, eMasteryBasic);
    h.SetSS(eSecSkillMagicResistance, eMasteryBasic);
    const Factors base(h);
    check(base.raised == (classes ? 50 : 100) && base.archery == 100 &&
          base.eagle == (classes ? 500 : 400) && base.success == (classes ? 900 : 950),
          "Basic Necromancy, Archery, Eagle Eye and Resistance use the selected profile before equipping");
    const int gain = 50;
    const TArtifact items[] = {eArtifactAmuletOfTheUndertaker, eArtifactBowOfElvenCherrywood,
                               eArtifactBirdOfPerception, eArtifactGarnitureOfInterference};
    const char* messages[] = {
        "The Amulet adds its share before Advanced Classes halves the final Necromancy factor",
        "The Bow of Elven Cherrywood adds its share only to Archery",
        "The Bird of Perception adds its share only to Eagle Eye",
        "The Garniture of Interference reduces the chance of an incoming spell succeeding"
    };
    const TSecondarySkill skills[] = {eSecSkillNecromancy, eSecSkillArchery,
                                      eSecSkillEagleEye, eSecSkillMagicResistance};
    THeroSpecificAbility& ability = g_heroSpecificAbilitiesImp[h.id];
    const THeroSpecificAbility previous = ability;
    const int level = h.Level;
    h.Level = 2;
    for (int i = 0; i < 4; ++i) {
        for (int stage = 0; stage <= 2; ++stage) {
            if (stage == 1) {
                ability.m_type = eHeroAbilitySecondarySkill;
                ability.m_skill = skills[i];
            }
            if (stage == 2)
                h.SetSS(skills[i], eMasteryAdvanced);
            const Factors before(h);
            Factors expected = before;
            if (i == 0) expected.raised += classes ? gain / 2 : gain;
            if (i == 1) expected.archery += gain;
            if (i == 2) expected.eagle += gain;
            if (i == 3) expected.success -= gain;
            check(h.equip_artifact(items[i], eArtifactSlotAny) && Factors(h).same(expected), messages[i]);
            check(h.remove_artifact(items[i]) && Factors(h).same(before),
                  "Removing the artifact restores all four unmodified factors");
        }
        ability = previous;
        h.SetSS(skills[i], eMasteryBasic);
    }
    h.Level = level;
}

static void ordinaryArtifacts() { starters(false); }
static void classArtifacts() { starters(true); }

} // namespace SkillFindings
