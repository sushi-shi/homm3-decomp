// Real extension modules run before a scenario, with the selected profile.
#include "era_dwelling_types.h"
#include "era_generation.h"
#include "era_generation_settings.h"
#include "era_profile.h"
#include "era_translation.h"

static void checkGenerationOrder()
{
    check(akCreatureTypeTraits[eCreatureCentaur].numShots == 12,
          "an experience listener alone does not impose rank-based Centaur shooting");
    Era::endScenario();
    const char* file = Era::profileConfig();
    if (!file || !Era::prepareMenu()) {
        check(false, "prepare the generation extension profile");
        return;
    }
    std::bitset<kNumHeroes> pool;
    const unsigned before = Era::menuRevision();
    const int seed = lastSeed();
    const TRmgKind arena(ARENA, 0);
    const TRmgKindRule initial = { true, 32, 7, 3000, 50 };
    TRmgKindRule rule = initial;
    check(!Era::running() && Era::generationHeroes(false, pool) && pool[eHeroAdrienne] && Era::generationRule(arena, rule) &&
          rule.m_weight == 114 && rule.m_zoneLimit == 5,
          "setting zero remains selected and tied modifiers add before doubling");
    rule = initial;
    rule.m_value = 999;
    Headless::expectedReport = "generation_second onGenerationEdit: invalid density integer";
    check(Era::generationRule(arena, rule) && Headless::expectedReport.empty() &&
          rule.m_weight == 57 && rule.m_zoneLimit == 3 && rule.m_value == 999,
          "an invalid second density also discards its zone change");
    Headless::expectedReport = "";

    Era::loadTableOverrides();
    const TCreatureType* home = Era::dwellingCreatures(CREATURE_GENERATOR_1, 301);
    check(home && *home == eCreaturePikeman &&
          Era::dwellingPortrait(CREATURE_GENERATOR_1, 301).frame == 100,
          "a mod declares a high dwelling and selects its creature and portrait");

    rule = initial;
    check(Era::replaceFile(file, "generation_second\ngeneration_first 0\n") &&
          Era::prepareMenu() && Era::menuRevision() != before && Era::generationRule(arena, rule) &&
          rule.m_weight == 107 && rule.m_zoneLimit == 3,
          "reversing tied modules doubles the base density before adding");
    rule = initial;
    check(Era::replaceFile(file, "# no custom generation rules\n") &&
          Era::prepareMenu() && Era::generationHeroes(false, pool) && !pool[eHeroAdrienne] &&
          Era::generationRule(arena, rule) &&
          rule.m_weight == 50 && rule.m_zoneLimit == 7 && !Era::running() && lastSeed() == seed,
          "removing both modules restores the defaults without a scenario or game rolls");
}
