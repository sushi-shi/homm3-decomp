// Hero.h - the campaign editor's copy of the map editor's hero header
// (Editor/Hero.h), cut down to the name tables the campaign editor reads:
// the primary skill names and the secondary skill mastery names. The hero
// objects, prototypes and their traits rows are the map editor's and are not
// here (see CampaignEditor/Town.h for why the campaign editor keeps copies).
#ifndef HOMM3_CAMPAIGN_EDITOR_HERO_H
#define HOMM3_CAMPAIGN_EDITOR_HERO_H

class THero {
public:
    // One name per row of priskill.txt (PrimarySkillTraits.cpp).
    struct TPrimarySkillTraits {
        const char* m_name;
    };

    // One name per row of skilllev.txt, basic mastery first
    // (SkillMasteryTraits.cpp).
    typedef TPrimarySkillTraits TSkillMasteryTraits;
};

// The primary skill names (PrimarySkillTraits.cpp) and the skill mastery
// names (SkillMasteryTraits.cpp).
extern THero::TPrimarySkillTraits* akHeroPrimarySkillTraits;
extern THero::TSkillMasteryTraits* akHeroSkillMasteryTraits;

void InitializePrimarySkillTraitsTable();
void InitializeSkillMasteryTraitsTable();

#endif  /* HOMM3_CAMPAIGN_EDITOR_HERO_H */
