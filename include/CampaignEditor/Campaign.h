// The campaign being edited: its scenarios, the map each scenario plays,
// what crosses over from the previous scenario, and the starting options
// with the bonuses they offer. The campaign and its scenarios are
// copy-on-write handles.
#ifndef HOMM3_CAMPAIGN_EDITOR_CAMPAIGN_H
#define HOMM3_CAMPAIGN_EDITOR_CAMPAIGN_H

#include <algorithm>
#include <bitset>
#include <iosfwd>
#include <map>
#include <memory>
#include <string>
#include <vector>

#include "fixed_ints.h"
#include "TextImport/Map.h"
#include "artifact_type.h"
#include "campaignmap.h"
#include "CampaignEditor/CampaignVersion.h"
#include "heroid.h"
#include "primaryskill.h"
#include "Editor/Army.h"
#include "Editor/Array.h"
#include "Editor/Player.h"
#include "Editor/RefCountingPtr.h"
#include "Uncopyable.h"

class TRawIStream;
class TRawOStream;

class TScenarioBonusSpell;
class TScenarioBonusCreature;
class TScenarioBonusBuilding;
class TScenarioBonusArtifact;
class TScenarioBonusSpellScroll;
class TScenarioBonusPrimarySkill;
class TScenarioBonusSecondarySkill;
class TScenarioBonusResource;

class TScenarioStartingBonus {
public:
    class TVisitor {
    public:
        virtual void visit(const TScenarioBonusSpell&) {}
        virtual void visit(const TScenarioBonusCreature&) {}
        virtual void visit(const TScenarioBonusBuilding&) {}
        virtual void visit(const TScenarioBonusArtifact&) {}
        virtual void visit(const TScenarioBonusSpellScroll&) {}
        virtual void visit(const TScenarioBonusPrimarySkill&) {}
        virtual void visit(const TScenarioBonusSecondarySkill&) {}
        virtual void visit(const TScenarioBonusResource&) {}
    };

    virtual ~TScenarioStartingBonus() {}
    virtual void accept(TVisitor& visitor) const = 0;

    std::auto_ptr<TScenarioStartingBonus> clone() const;
};

bool operator==(const TScenarioStartingBonus& lhs, const TScenarioStartingBonus& rhs);

// Owns one bonus in a vector; a copy owns a clone. A vector cannot hold
// std::auto_ptr itself: copying one empties the source, and only the library
// of Visual C++ 6.0 accepts that.
class TStartingBonusPtr {
public:
    TStartingBonusPtr(std::auto_ptr<TScenarioStartingBonus> pBonus) : m_pBonus(pBonus) {}
    TStartingBonusPtr(const TStartingBonusPtr& other);
    TStartingBonusPtr& operator=(const TStartingBonusPtr& other);

    TScenarioStartingBonus* get() const { return m_pBonus.get(); }
    TScenarioStartingBonus& operator*() const { return *m_pBonus; }
    TScenarioStartingBonus* operator->() const { return m_pBonus.get(); }

private:
    std::auto_ptr<TScenarioStartingBonus> m_pBonus;
};

// A bonus given to one hero: a hero of the map, the most powerful hero or
// the hero generated at the main town.
class TScenarioHeroBonus : public TScenarioStartingBonus {
public:
    explicit TScenarioHeroBonus(i32 hero) : m_hero(hero) {}

    i32 getHero() const { return m_hero; }

private:
    i32 m_hero;
};

class TScenarioBonusSpell : public TScenarioHeroBonus {
public:
    TScenarioBonusSpell(i32 hero, i32 spell) : TScenarioHeroBonus(hero), m_spell(spell) {}

    i32 getSpell() const { return m_spell; }

    virtual void accept(TVisitor& visitor) const { visitor.visit(*this); }

    bool operator==(const TScenarioBonusSpell& other) const
    {
        return getHero() == other.getHero() && m_spell == other.m_spell;
    }

private:
    i32 m_spell;
};

class TScenarioBonusCreature : public TScenarioHeroBonus {
public:
    TScenarioBonusCreature(i32 hero, const TCreatureStack& stack) : TScenarioHeroBonus(hero), m_stack(stack) {}

    const TCreatureStack& getStack() const { return m_stack; }

    virtual void accept(TVisitor& visitor) const { visitor.visit(*this); }

    bool operator==(const TScenarioBonusCreature& other) const
    {
        return getHero() == other.getHero() && m_stack == other.m_stack;
    }

private:
    TCreatureStack m_stack;
};

class TScenarioBonusBuilding : public TScenarioStartingBonus {
public:
    explicit TScenarioBonusBuilding(i32 building) : m_building(building) {}

    i32 getBuilding() const { return m_building; }

    virtual void accept(TVisitor& visitor) const { visitor.visit(*this); }

    bool operator==(const TScenarioBonusBuilding& other) const
    {
        return m_building == other.m_building;
    }

private:
    i32 m_building;
};

class TScenarioBonusArtifact : public TScenarioHeroBonus {
public:
    TScenarioBonusArtifact(i32 hero, i32 artifact) : TScenarioHeroBonus(hero), m_artifact(artifact) {}

    i32 getArtifact() const { return m_artifact; }

    virtual void accept(TVisitor& visitor) const { visitor.visit(*this); }

    bool operator==(const TScenarioBonusArtifact& other) const
    {
        return getHero() == other.getHero() && m_artifact == other.m_artifact;
    }

private:
    i32 m_artifact;
};

class TScenarioBonusSpellScroll : public TScenarioHeroBonus {
public:
    TScenarioBonusSpellScroll(i32 hero, i32 spell) : TScenarioHeroBonus(hero), m_spell(spell) {}

    i32 getSpell() const { return m_spell; }

    virtual void accept(TVisitor& visitor) const { visitor.visit(*this); }

    bool operator==(const TScenarioBonusSpellScroll& other) const
    {
        return getHero() == other.getHero() && m_spell == other.m_spell;
    }

private:
    i32 m_spell;
};

class TScenarioBonusPrimarySkill : public TScenarioHeroBonus {
public:
    TScenarioBonusPrimarySkill(i32 hero, const TArray<u32, kNumPrimarySkills>& skills);

    const TArray<u32, kNumPrimarySkills>& getSkills() const { return m_skills; }

    virtual void accept(TVisitor& visitor) const { visitor.visit(*this); }

    bool operator==(const TScenarioBonusPrimarySkill& other) const
    {
        return getHero() == other.getHero() && m_skills == other.m_skills;
    }

private:
    TArray<u32, kNumPrimarySkills> m_skills;
};

class TScenarioBonusSecondarySkill : public TScenarioHeroBonus {
public:
    TScenarioBonusSecondarySkill(i32 hero, i32 skill, i32 level);

    i32 getSkill() const { return m_skill; }
    i32 getLevel() const { return m_level; }

    virtual void accept(TVisitor& visitor) const { visitor.visit(*this); }

    bool operator==(const TScenarioBonusSecondarySkill& other) const
    {
        return getHero() == other.getHero() && m_skill == other.m_skill && m_level == other.m_level;
    }

private:
    i32 m_skill;
    i32 m_level;
};

class TScenarioBonusResource : public TScenarioStartingBonus {
public:
    TScenarioBonusResource(i32 resource, i32 amount);

    i32 getResource() const { return m_resource; }
    i32 getAmount() const { return m_amount; }

    virtual void accept(TVisitor& visitor) const { visitor.visit(*this); }

    bool operator==(const TScenarioBonusResource& other) const
    {
        return m_resource == other.m_resource && m_amount == other.m_amount;
    }

private:
    i32 m_resource;
    i32 m_amount;
};

// A scenario's prologue or epilogue: a movie (a row of the movie table), a
// music theme and the text shown over them.
class TScenarioPrologue {
public:
    TScenarioPrologue();
    TScenarioPrologue(i32 movie, i32 music, const std::string& text);

    i32 getMovie() const { return m_movie; }
    i32 getMusic() const { return m_music; }
    const std::string& getText() const { return m_text; }

    bool operator==(const TScenarioPrologue& other) const
    {
        return getMovie() == other.getMovie() && getMusic() == other.getMusic()
               && getText() == other.getText();
    }
    bool operator!=(const TScenarioPrologue& other) const { return !(*this == other); }

private:
    i32 m_movie;
    i32 m_music;
    std::string m_text;
};

TRawIStream& operator>>(TRawIStream& stream, TScenarioPrologue& prologue);
TRawOStream& operator<<(TRawOStream& stream, const TScenarioPrologue& prologue);

class TScenario;
class TScenarioStartingOptions;
class TCampaignScenarioMap;

// The campaign: a copy-on-write handle. Copies share one implementation
// until one of them changes it.
class TCampaign {
public:
    class TImportTextFailure : public std::exception {
    };

    // The properties dialog's edit limits.
    enum { s_kMaxNameLen = 60, s_kMaxDescriptionLen = 300 };

    explicit TCampaign(i32 type);
    TCampaign(const TCampaign& other);
    ~TCampaign();

    TCampaign& operator=(const TCampaign& other);

    void setName(const std::string& newName);
    void setDescription(const std::string& newDescription);
    void setBDifficultyChoice(bool bDifficultyChoice);
    void setMusic(i32 newMusic);
    void setScenarioMap(i32 scenario, std::auto_ptr<TCampaignScenarioMap> pMap);
    void removeScenarioMap(i32 scenario);
    void setBPrerequisite(i32 scenario, i32 prerequisite, bool bPrerequisite);
    void setScenarioStartingOptions(i32 scenario, std::auto_ptr<TScenarioStartingOptions> pOptions);
    // The scenario to change: its copy of the campaign's data becomes this
    // handle's own.
    TScenario& modifyScenario(i32 scenario);
    i32 getType() const;
    const TCampaignMapTraits& getMapTraits() const { return akCampaignMapTraits[getType()]; }
    const std::string& getName() const;
    const std::string& getDescription() const;
    bool getBDifficultyChoice() const;
    i32 getMusic() const;
    const TScenario& getScenario(i32 scenario) const;
    bool getBPrerequisite(i32 scenario, i32 prerequisite) const;
    bool getBDirectPrerequisite(i32 scenario, i32 prerequisite) const;
    void importText(std::istream& stream, i32 version);
    void exportText(std::ostream& stream, i32 version) const;

private:
    class _TImpl;

    TRefCountingPtr<_TImpl> _m_pImpl;
};

// What crosses over into the scenario from the previous one: which hero
// properties are kept, and the creatures and artifacts the heroes keep.
class TScenarioCrossover {
public:
    enum TRetained {
        eRetainExperience,
        eRetainPrimarySkills,
        eRetainSecondarySkills,
        eRetainSpells,
        eRetainArtifacts,
        kNumRetained
    };

    // The creature and artifact planes: every creature type and artifact
    // (the game's crossover reader sizes them the same way, customcampaign.cpp).
    enum { kNumCreatures = kNumCreatureTypes, kNumArtifacts = ::kNumArtifacts };
    // The planes as earlier campaign file formats stored them. The pages
    // offer the same artifacts to the older campaign versions: 129 for
    // Armageddon's Blade (the write's older plane), 127 for Restoration of
    // Erathia.
    enum {
        kNumOldCreatures = 138,
        kNumOldArtifacts = kNumABArtifacts,
        kNumOriginalArtifacts = kNumRoEArtifacts
    };

    TScenarioCrossover();

    void read(TRawIStream& stream, i32 version);
    void write(TRawOStream& stream, i32 version) const;

    bool getBRetained(TRetained retained) const { return m_retained[retained]; }
    void setBRetained(TRetained retained, bool bRetained) { m_retained[retained] = bRetained; }
    // Keep one property; the constructor sets its defaults with it.
    void setBRetained(TRetained retained) { m_retained[retained] = true; }
    // The sets are read and replaced whole, as the crossover page does.
    const std::bitset<kNumCreatures>& getCreatures() const { return m_creatures; }
    const std::bitset<kNumArtifacts>& getArtifacts() const { return m_artifacts; }
    void setCreatures(const std::bitset<kNumCreatures>& creatures) { m_creatures = creatures; }
    void setArtifacts(const std::bitset<kNumArtifacts>& artifacts) { m_artifacts = artifacts; }

    friend bool operator==(const TScenarioCrossover& lhs, const TScenarioCrossover& rhs)
    {
        return lhs.m_retained == rhs.m_retained && lhs.m_creatures == rhs.m_creatures
               && lhs.m_artifacts == rhs.m_artifacts;
    }

private:
    std::bitset<kNumRetained> m_retained;
    std::bitset<kNumCreatures> m_creatures;
    std::bitset<kNumArtifacts> m_artifacts;
};

// The number of regions, one per scenario, on a campaign map.
inline i32 getNumRegions(const TCampaignMapTraits& mapTraits)
{
    return mapTraits.m_numRegions;
}

// A scenario of a campaign: a copy-on-write handle.
class TScenario {
public:
    // The properties sheet's region text limit.
    enum { s_kMaxRegionDescLen = 600 };

    enum TDifficulty {
        eDifficultyEasy,
        eDifficultyNormal,
        eDifficultyHard,
        eDifficultyExpert,
        eDifficultyImpossible,
        kNumDifficulties
    };

    explicit TScenario(i32 numScenarios);

    void setCrossover(const TScenarioCrossover& newCrossover);
    const TCampaignScenarioMap* getMap() const;
    i32 getRegionColor() const;
    i32 getDifficulty() const;
    const std::string& getRegionDesc() const;
    const TScenarioPrologue* getPrologue() const;
    const TScenarioPrologue* getEpilogue() const;
    const TScenarioCrossover& getCrossover() const;
    const TScenarioStartingOptions* getStartingOptions() const;
    void setMap(std::auto_ptr<TCampaignScenarioMap> pMap);
    void removeMap();
    void setBPrerequisite(i32 scenario, bool bPrerequisite);
    void setStartingOptions(std::auto_ptr<TScenarioStartingOptions> pOptions);
    void removeStartingOptionsChoice(i32 index);
    bool getBPrerequisite(i32 scenario) const;
    void setRegionColor(i32 newRegionColor);
    void setDifficulty(i32 newDifficulty);
    void setRegionDesc(const std::string& newRegionDesc);
    void setPrologue(std::auto_ptr<TScenarioPrologue> pPrologue);
    void removePrologue();
    void setEpilogue(std::auto_ptr<TScenarioPrologue> pEpilogue);
    void removeEpilogue();

private:
    class _TImpl;

    TRefCountingPtr<_TImpl> _m_pImpl;
};

class TScenarioOptionsBonus;
class TScenarioOptionsCrossoverScenario;
class TScenarioOptionsStartingHero;

// TScenarioOptionsType, the starting option types as a campaign file
// numbers them, is campaignmap.h's: the game reads the same byte.

class TScenarioStartingOptions {
public:
    class TVisitor {
    public:
        virtual void visit(const TScenarioOptionsBonus&) {}
        virtual void visit(const TScenarioOptionsCrossoverScenario&) {}
        virtual void visit(const TScenarioOptionsStartingHero&) {}
    };

    virtual ~TScenarioStartingOptions() {}
    virtual void accept(TVisitor& visitor) const = 0;

    std::auto_ptr<TScenarioStartingOptions> clone() const;
};

bool operator==(const TScenarioStartingOptions& lhs, const TScenarioStartingOptions& rhs);

// The bonuses one player chooses from at the start of the scenario.
class TScenarioOptionsBonus : public TScenarioStartingOptions {
public:
    TScenarioOptionsBonus(i32 player, const std::vector<TStartingBonusPtr>& bonuses);
    TScenarioOptionsBonus(const TScenarioOptionsBonus& other);

    i32 getPlayer() const { return m_player; }
    const std::vector<TStartingBonusPtr>& getBonuses() const { return m_bonuses; }
    u32 getNumBonuses() const { return m_bonuses.size(); }
    void setPlayer(i32 player) { m_player = player; }

    virtual void accept(TVisitor& visitor) const { visitor.visit(*this); }

    void removeBonus(i32 index);

    i32 m_player;
    std::vector<TStartingBonusPtr> m_bonuses;
};

bool operator==(const TScenarioOptionsBonus& lhs, const TScenarioOptionsBonus& rhs);

// The player chooses which earlier scenario's heroes to bring. Each choice
// names that scenario and the player of this scenario's map who gets them.
class TScenarioOptionsCrossoverScenario : public TScenarioStartingOptions {
public:
    struct TChoice {
        TChoice() : m_player(0) {}
        TChoice(i32 scenario, i32 player) : m_scenario(scenario), m_player(player) {}

        i32 getScenario() const { return m_scenario; }
        i32 getPlayer() const { return m_player; }

        bool operator==(const TChoice& other) const
        {
            return m_scenario == other.m_scenario && m_player == other.m_player;
        }

        i32 m_scenario;
        i32 m_player;
    };

    explicit TScenarioOptionsCrossoverScenario(const std::vector<TChoice>& choices);

    const std::vector<TChoice>& getChoices() const { return m_choices; }

    virtual void accept(TVisitor& visitor) const { visitor.visit(*this); }

    void removeChoice(i32 index);

    bool operator==(const TScenarioOptionsCrossoverScenario& other) const
    {
        return m_choices == other.m_choices;
    }

    std::vector<TChoice> m_choices;
};

// The player chooses a starting hero. Each choice names a hero of the map,
// or a random one, and the player who starts with it.
class TScenarioOptionsStartingHero : public TScenarioStartingOptions {
public:
    enum { kRandomHero = -1 };

    struct TChoice {
        TChoice() : m_hero(kRandomHero), m_player(0) {}
        TChoice(i32 hero, i32 player) : m_hero(hero), m_player(player) {}

        i32 getHero() const { return m_hero; }
        i32 getPlayer() const { return m_player; }

        bool operator==(const TChoice& other) const
        {
            return m_hero == other.m_hero && m_player == other.m_player;
        }

        i32 m_hero;
        i32 m_player;
    };

    explicit TScenarioOptionsStartingHero(const std::vector<TChoice>& choices);

    const std::vector<TChoice>& getChoices() const { return m_choices; }

    virtual void accept(TVisitor& visitor) const { visitor.visit(*this); }

    void removeChoice(i32 index);

    bool operator==(const TScenarioOptionsStartingHero& other) const
    {
        return m_choices == other.m_choices;
    }

    std::vector<TChoice> m_choices;
};

// The map a scenario plays, as the campaign keeps it: its file name, its
// name, each player's part and the heroes the map defines.
class TCampaignScenarioMap : private TUncopyable {
public:
    // Why a map file cannot be a scenario: CampaignDoc reports each.
    class TCreateFailure : public std::exception {
    };

    class TMapFileIsInvalid : public TCreateFailure {
    };

    class TMapIsUnplayable : public TCreateFailure {
    };

    class TMapFileIsIncorrectVersion : public TCreateFailure {
    public:
        TMapFileIsIncorrectVersion(i32 maxVersion, i32 version) : m_maxVersion(maxVersion), m_version(version) {}

        i32 m_maxVersion;
        i32 m_version;
    };

    // A player of the map as a scenario offers it.
    struct TPlayerInfo {
        TPlayerInfo()
            : m_bPresent(false), m_bHumanPlayable(false), m_bHasMainTown(false), m_bGenerateHeroAtMainTown(false),
              m_bHasRandomHero(false), m_numPlaceholders(0), m_mainTownType(eTownNeutral)
        {
        }

        void setBPresent(bool bPresent);
        void setMainTown(i32 townType);
        void setHeroes(const std::map<i32, std::string>& newHeroes);
        void setBHumanPlayable(bool bHumanPlayable) { m_bHumanPlayable = bHumanPlayable; }
        void setNumPlaceholders(i32 numPlaceholders) { m_numPlaceholders = numPlaceholders; }
        void setBGenerateHeroAtMainTown(bool bGenerate) { m_bGenerateHeroAtMainTown = bGenerate; }
        void setBHasRandomHero(bool bHasRandomHero) { m_bHasRandomHero = bHasRandomHero; }

        bool isHumanPlayable() const { return m_bPresent && m_bHumanPlayable; }
        i32 getMainTownType() const { return m_bHasMainTown ? m_mainTownType : eTownNeutral; }
        bool getBGenerateHeroAtMainTown() const { return m_bGenerateHeroAtMainTown; }
        bool getBHasRandomHero() const { return m_bHasRandomHero; }
        const std::map<i32, std::string>& getHeroes() const { return m_heroes; }

        bool m_bPresent : 1;
        bool m_bHumanPlayable : 1;
        bool m_bHasMainTown : 1;
        bool m_bGenerateHeroAtMainTown : 1;
        bool m_bHasRandomHero : 1;
        i32 m_numPlaceholders;
        i32 m_mainTownType;
        std::map<i32, std::string> m_heroes;
    };

    enum { kNumPlayers = ::kNumPlayers, kNumHeroes = ::kNumHeroes };

    TCampaignScenarioMap(const std::string& fileName, std::streambuf* pStreamBuf, i32 campaignVersion,
                         bool bAnyVersion, const textimport::Map& text = {});
    virtual ~TCampaignScenarioMap();

    std::string getHeroName(i32 hero) const;

    const TPlayerInfo& getPlayer(i32 player) const { return m_aPlayer[player]; }
    const std::bitset<kNumHeroes>& getHeroes() const { return m_heroes; }

    std::string m_fileName;
    std::string m_name;
    TPlayerInfo m_aPlayer[kNumPlayers];
    std::bitset<kNumHeroes> m_heroes;
    std::map<i32, std::string> m_heroNames;
};

#endif
