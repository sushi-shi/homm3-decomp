// customcampaign.h - canonical campaign state and Complete campaign types.
// The older DC class owns header bodies; Complete placement follows its retail callers.
#ifndef HOMM3_CUSTOMCAMPAIGN_H
#define HOMM3_CUSTOMCAMPAIGN_H

#include <bitset>
#include <string>
#include <string.h>
#include <vector>

#include "campaignmusic.h"
#include "hero.h"
#include "town.h"

class CMapHeaderData;
class NewSMapHeader;
struct HeroPlaceholderData;
class TAbstractFile;

// The two 0x10-byte sub-objects SCampaign carries at +0x3c and +0x4c.
// TCampaignWindow's constructor is the proof: `gpGame->campaign =
// SCampaign()` is a compiler-generated memberwise assignment there, and it
// calls a distinct out-of-line operator= for each slot (0x45f5e0, 0x45f810)
// with the mirror destructors in the temporary's teardown (0x45f560,
// 0x45f7b0). Both destructors walk an outer array of 0x10-byte vectors and
// free each one, i.e. both members are std::vector<std::vector<T> >:
// 0x45f560's leaves are destroyed one at a time with a 0x492 stride - the
// byte-for-byte size of `hero`, which with the Dreamcast's
// SCampaign::clear_carryover_pool(TCarryOverPoolNumber) identifies the
// +0x3c slot as the campaign's carry-over hero pools - while 0x45f7b0's
// inner elements are the artifacts read by SCampaign::load.

// Complete's per-scenario campaign progress record. The name and return type
// survive in the independently located HD GetCurrentScenario signature;
// retail fixes the 0x14 stride and the completed/days/score head. The two
// four-byte tail fields complete the same cross-build record instead of
// leaving source-visible state as anonymous padding.
struct CampaignScenarioInfo {
public:
    bool m_completed;
    int m_days;
    int m_score;
    int m_index;
    int m_completeOrder;

    CampaignScenarioInfo();
    void read(TAbstractFile* infile);
    void write(TAbstractFile* outfile) const;
};
SIZE(CampaignScenarioInfo, 0x14);

// The DC campaign backend stored map_traits[8][32] at SCampaign+1408,
// each 36-byte TCustomCampaignTraits owning two 8-byte TArtifactRequirement
// records. Its init/set/constructor helpers and InitCampaignMapTraits populated
// that fixed table (dc 0x7cc8c/0x7cccc/0x7cd4c, 0xbcd20..0xbcd90).
// Complete's 0x7c-byte SCampaign instead owns dynamic hero/artifact pools and
// CampaignScenarioInfo progress records; ScenarioStruct::read (0x487e40) loads
// per-scenario retention flags and crossover artifact masks from the campaign
// file. The fixed-table helpers have no storage-compatible desktop owner.
// DC GetExpCap (CustomCampaign.h:225, dc 0xd5944) indexed that table; retail
// hero::GiveExperience (0x4e33b0) reads NewSMapHeader::m_maxHeroLevel and converts
// the level through getExperience. DC game::mark_campaign_map_won (0xbc384)
// wrote three fixed progress arrays. Complete's SCampaign::completeCurrentMap
// (0x489820) owns the dynamic scenario record, completion order and crossover
// pools, and is called directly by oldmain. These retired interfaces are
// recorded individually in config/source/dc_only.tsv.

// The campaign ordinal, SCampaign::iCurrentCampaign. TCampaignWindow
// selects a built-in campaign by its index into campaignwindow.cpp's
// campaignMapNames (retail .data 0x66cadc), and the members are named
// after those files: Restoration of Erathia's seven (0..6), Armageddon's
// Blade's six (7..12) and Shadow of Death's seven (13..19), the split
// TCampaignWindow's pages and the save list's version icons follow.
// t_custom_campaign_window::acceptSelection selects a campaign file of the
// player's as CAMPAIGN_CUSTOM (saves before version 36 stored it as 13,
// which SCampaign::load moves), and the constructor's CAMPAIGN_NONE is no
// campaign. Invented names: no source spelling of this enum survives.
enum ECampaignOrdinal {
    CAMPAIGN_GOOD1 = 0,
    CAMPAIGN_GOOD2 = 1,
    CAMPAIGN_NEUTRAL1 = 2,
    CAMPAIGN_GOOD3 = 3,
    CAMPAIGN_EVIL1 = 4,
    CAMPAIGN_EVIL2 = 5,
    CAMPAIGN_SECRET1 = 6,
    CAMPAIGN_AB = 7,
    CAMPAIGN_BLOOD = 8,
    CAMPAIGN_SLAYER = 9,
    CAMPAIGN_FESTIVAL = 10,
    CAMPAIGN_FOOL = 11,
    CAMPAIGN_FIRE = 12,
    CAMPAIGN_CRAG = 13,
    CAMPAIGN_YOG = 14,
    CAMPAIGN_GEM = 15,
    CAMPAIGN_GELU = 16,
    CAMPAIGN_SANDRO = 17,
    CAMPAIGN_FINAL = 18,
    CAMPAIGN_SECRET = 19,
    CAMPAIGN_CUSTOM = 20,
    CAMPAIGN_NONE = 21
};

// SCampaign uses TCampaignBrief's two nested file records.
#include "campaignbrief.h"

struct SCampaign {
    enum {
        // A custom campaign's ordinal in saves before version 36, which
        // load moves to CAMPAIGN_CUSTOM.
        PRE36_CAMPAIGN_REMAP_SOURCE = 13,
        // ApplyBriefingChoice's two alignment-choice sites: the third map
        // of campaigns 0 and 4 rewrites setup.alignment[2] (names
        // provisional, from the retail compares).
        ALIGNMENT_CHOICE_CAMPAIGN_A = CAMPAIGN_GOOD1,
        ALIGNMENT_CHOICE_CAMPAIGN_B = CAMPAIGN_EVIL1,
        ALIGNMENT_CHOICE_MAP = 2,
        BRIEFING_CHOICE_FIRST = 0,
        BRIEFING_CHOICE_SECOND = 1,
        // Both starting-hero paths in Dragon's Blood add five to Mutare's level.
        MUTARE_START_LEVEL_BONUS = 5
    };
    // Compatibility spelling for the already reconstructed vector helpers;
    // as a typedef it still gives VC6 the authoritative global element type.
    typedef CampaignScenarioInfo MapScore;
    unsigned char bIsCheater;
    unsigned char bSecretActive;
    // Dreamcast types it char; Complete's DoCampaignWindow is exact only with
    // signed char (99.89% as char).
    signed char iCurMap;
    // The alignment gaps after currentMap, crossoverArrayIndex and
    // campaignCompleted are deliberately IMPLICIT. Retail's generated
    // assignment does not copy them; naming them as char members created two
    // extra byte-copy loops in TCampaignWindow's constructor.
    int iCurrentCampaign;
    int NumMapRegions;
    signed char m_crossoverArrayIndex;
    int briefing_choice;
    // +0x14, and a std::string rather than the char[0x10] this was: the
    // memberwise assignment in TCampaignWindow's constructor drives the
    // slot through basic_string::assign(that, 0, npos) (0x404860, with the
    // npos word at 0x63a60c) and the temporary's teardown ends on
    // basic_string::_Tidy(true) against it. Same 0x10 width, so nothing
    // after it moves.
    std::string CampaignFilename;
    // A header inline: the /Od SoD 3.1 build emits it as a COMDAT in the
    // run of header getters after TCampaignBrief's constructor (0x4a5df0),
    // and retail's out-of-line copy sits among campaignbrief.obj's COMDATs.
    VA(0x0045a3e0, 0x134)
    MAC_ADDRESS(0x06774c, 0x24)
    std::string getCampaignFileName() const { return CampaignFilename; }
    bool bCampaignCompleted[21];
    // TCampaignWindow's constructor (0x45ea40), the only reader outside
    // this class, needs its thirteen tests to be inline candidates for
    // retail's ~vector<MapScore> call. Inferred accessor; name unproven.
    unsigned char isCampaignCompleted(int campaign) const
    {
        return bCampaignCompleted[campaign];
    }

private:
    // +0x3c / +0x4c: the carry-over hero pools and the artifact pools
    // (proved by the two out-of-line operator=/destructor pairs above).
    std::vector<std::vector<hero> > carryover_pool;
    std::vector<std::vector<type_artifact> > carryover_artifact;

public:
    // The /Od SoD 3.1 game reads the two through these (0x4a29b0,
    // `movsx eax, byte ptr [ecx + 2]`, from 13 functions; 0x4a3920,
    // `mov eax, [ecx + 4]`, from 25); names inferred.
    int getCurrentMap() const { return iCurMap; }
    // The /Od SoD 3.1 campaign brief sets the map through this (0x4a74f0,
    // `mov [ecx + 2], byte arg` from an int argument); name inferred.
    void setCurrentMap(int map) { iCurMap = map; }
    int getCurrentCampaign() const { return iCurrentCampaign; }
    // The /Od SoD 3.1 game also reads and sets the briefing choice
    // (0x4a2b70 from oldmain, the campaign brief window and
    // t_bonus_options::apply, 0x4a5e70 from the brief's constructor)
    // through accessors. Names inferred.
    int getBriefingChoice() const { return briefing_choice; }
    void setBriefingChoice(int choice) { briefing_choice = choice; }
    // Scenario code can change carried heroes. It takes a copy of
    // the artifacts from a read-only pool. SoD 3.1 calls 0x4f1920
    // from placement and transfer, and 0x4f1bd0 only from transfer.
    // The icon lookup uses the const pool and score at 0x4eeea0 and
    // 0x4eeed0. VC6 emits those two in definition order. Names inferred.
    std::vector<hero>& getCrossoverHeroes(int pool)
    {
        return carryover_pool[pool];
    }
    const std::vector<hero>& getCrossoverHeroes(int pool) const
    {
        return carryover_pool[pool];
    }
    const std::vector<type_artifact>& getCrossoverArtifacts(int pool) const
    {
        return carryover_artifact[pool];
    }
    // Dead in retail (never called; SoD 3.1, confirmed in Complete):
    // appends an empty carry-over hero pool and returns its index.
    // completeCurrentMap appends the hero and artifact pools itself.
    //
    // Evidence: only the template emission order of the units that read
    // this header shows it. Its pool count and its temporary hero vector
    // put vector<vector<hero> >::size and vector<hero>'s destructor into
    // the first round of template instances: SoD 3.1 /Od emits the size
    // right behind the pool assignment (0x4adae0) and the destructor chain
    // behind the deleting destructor (0x4aeb20..0x4aec60), and Complete
    // keeps campaignwindow's ~vector<hero> and ~hero at 0x45fc50/0x45fc90
    // and customcampaign's size, capacity and _Ufill at 0x48b470, 0x48ce20
    // and 0x48d970. A temporary artifact vector as well moves
    // ~vector<type_artifact> ahead in SoD (campaignwindow successors
    // 120 -> 109), so the helper fills the hero pools only. Name and
    // statements inferred (docs/reference/link-layout.md).
    int addCrossoverHeroPool()
    {
        carryover_pool.push_back(std::vector<hero>());
        return carryover_pool.size() - 1;
    }
    // SoD 3.1 0x4a5e40 reads the mutable score.
    MapScore& getMapScore(int map) { return m_mapScores[map]; }
    const MapScore& getMapScore(int map) const { return m_mapScores[map]; }
    int getCrossoverArrayIndex() const;
    // Every cheat sets the campaign's flag through this (/Od 0x41d3f0,
    // `mov [ecx], byte arg`, from CheckAdvCheatCode, CheckCombatCheatCode,
    // cheatKillSide and twelve menu cheats); name inferred.
    void setCheater(bool cheater);
    // The high score table asks the campaign for the flag through this
    // (/Od 0x584820, `mov al, [ecx]`, from
    // highScoreManager::AddScoreToHighScore); name inferred.
    unsigned char isCheater() const { return bIsCheater; }

    std::vector<MapScore> m_mapScores;

public:
    // The hero IDs already assigned to placeholders in the current map.
    // SoD 3.1's resize (0x4f7600) calls the same vector::size as the map
    // header's hero IDs (0x4a7980). Its four-byte _Ufill (0x4fb9b0)
    // calls allocator<THeroID>::construct at 0x4a8960.
    std::vector<THeroID> assigned_carryover;

    // SoD 3.1 passes the ID by value (0x4f0bee). The receiver is SCampaign,
    // and 0x4f0fc0 passes the address of that parameter to the vector at
    // +0x6c. Mac 0x9510c also copies the ID before its call. Name inferred.
    void assignCrossoverHero(THeroID heroId)
    {
        assigned_carryover.push_back(heroId);
    }
    SCampaign();
    void selectCampaign(int campaignIndex, const char* filename);
    // Both native callers and playback operations use the decoded header.
    void playScenarioPrologue(TCampaignBrief::CampaignHeaderStruct* header);
    // Retail 0x48a2a0, the prologue player's twin on the scenario's
    // epilogue record; oldmain's end-of-campaign arm calls the two
    // Complete-only members below on gpGame->campaign, 0x489820 before
    // SaveGame(1) and this one after it. 0x489e20 is 0x489820's own tail
    // call. All three names are role-based and provisional: the Dreamcast
    // customcampaign.obj roster stops before them.
    void completeCurrentMap(const TCampaignBrief::CampaignHeaderStruct* header);
    // Completion and pruning only query the supplied campaign header.
    void pruneCrossoverHeroes(const TCampaignBrief::CampaignHeaderStruct* header);
    int findLatestCrossoverScenario(int slot) const;
    void playScenarioEpilogue(TCampaignBrief::CampaignHeaderStruct* header);
    void applyBriefingChoice(int option);
    void DoPreLoadCustomization() const;
    // E:\gamedcs\CustomCampaign.h:212, dc 0xe6ef8
    // DC's older fixed-array body also marks campaignCompleted. Retail's
    // 67-byte vector scan has no such store; preserve the Complete behavior.
    bool CampaignComplete();
    // Dreamcast declares GetDifficulty between GetExpCap and get_score and
    // never calls it; no native image has a body.
    int GetDifficulty() const;
    int get_score() const;
    int get_total_time() const;
    // Provisional name; PlaceCrossoverHeroes retains this lookup's nested
    // vector::size calls while expanding the ordinary member itself.
    hero* findCrossoverHero(int heroId);
    void save(TAbstractFile* outfile);
    // Retail-only load surface at 0x48a310; SavedGameHeader::Load passes the
    // stream and save version and the callee reads both.
    void load(TAbstractFile* infile, int saveVersion);

    VA(0x0057C780, 0x0E)  // hd-crossbuild masked identity + sole retail caller
    CampaignScenarioInfo* getCurrentScenario()
    {
        return &m_mapScores[iCurMap];
    }
};
SIZE(SCampaign, 0x7c);

// SoD 3.1 emits the three option vectors at 0x4f79f0..0x4f7d40
// before the scenario mask and the header's scenario pointers
// (0x4f7f60, 0x4f7ff0). Keep the option classes together above the
// campaign file records.

// The eight campaign start bonuses. THE HIERARCHY IS BYTE-PROVEN by the
// bonus-list reader at 0x485190, which switches a type byte 0..7 and
// `new`s an object of the matching vftable:
//   0 spell 0x63daa0 (12 B)   1 creature 0x63da80 (16 B)
//   2 building 0x63da60 (12)  3 artifact 0x63da40 (12)
//   4 scroll 0x63da20 (12)    5 primary skill 0x63da00 (12)
//   6 secondary skill 0x63d9e0 (16)  7 resource 0x63d9c0 (12)
// Every vftable is eight slots wide and the abstract root's own is
// 0x63d938 - six `__purecall` entries between the deleting destructor at
// slot 0 and the do-nothing slot 7. The slot ROLES read off the bodies:
// slot 1 is the building predicate (only 0x63da60 answers true), slot 2
// returns the icon .def name, slot 3 the frame in it, slot 4 the
// format_string'd description, slot 5 applies the bonus to a player and
// slot 6 deserializes it. NAMES ARE ROLE INVENTIONS - the compiland has
// no Dreamcast twin (the port's SCampaign::give_custom_items did all of
// this longhand) and no Windows RTTI descriptor names these classes.

// Mac RTTI names this class t_start_bonus (type_info of vtable data+0x41314); formerly TCampaignBonus.
class t_start_bonus {
public:
    // Out of line at 0x485370, seven bytes of vftable restore; its
    // scalar deleting destructor is 0x484020.
    virtual ~t_start_bonus();
    virtual bool usesBitmapIcon() const = 0;
    virtual const char* getIconResourceName() const = 0;
    virtual int getIconIndex() const = 0;
    virtual std::string getText() const = 0;
    virtual void apply(int whichPlayer) const = 0;
    virtual void read(TAbstractFile* file) = 0;
    // 0x485d80, `ret 4`. Only the building bonus overrides it (0x4847e0),
    // where the town remaps the building index.
    virtual void setTown(int town);
};

// Spell: the hero id it is granted to and the spell. Read takes a SIGNED
// word then an unsigned byte (0x484050).
// Mac RTTI names this class t_start_spell_bonus (type_info of vtable data+0x412ec); formerly TCampaignSpellBonus.
class t_start_spell_bonus : public t_start_bonus {
public:
    virtual bool usesBitmapIcon() const;
    virtual const char* getIconResourceName() const;
    virtual int getIconIndex() const;
    virtual std::string getText() const;
    virtual void apply(int whichPlayer) const;
    virtual void read(TAbstractFile* file);

    int m_hero;

    int m_spell;
};

// The scroll shares the spell's whole surface except the description and
// the apply, which is what puts its Read, icon name and icon frame at the
// SAME addresses in both vftables (0x484050 / 0x484090 / the folded
// three-byte getter).
// Mac RTTI names this class t_start_spell_scroll_bonus (type_info of vtable data+0x412c4); formerly TCampaignSpellScrollBonus.
class t_start_spell_scroll_bonus : public t_start_spell_bonus {
public:
    virtual std::string getText() const;
    virtual void apply(int whichPlayer) const;
};

// Creature: hero, creature type and count, all three read as words
// (0x4844f0) - the first two signed, the count unsigned.
// Mac RTTI names this class t_start_creature_bonus (type_info of vtable data+0x4123c); formerly TCampaignCreatureBonus.
class t_start_creature_bonus : public t_start_bonus {
public:
    virtual bool usesBitmapIcon() const;
    virtual const char* getIconResourceName() const;
    virtual int getIconIndex() const;
    virtual std::string getText() const;
    virtual void apply(int whichPlayer) const;
    virtual void read(TAbstractFile* file);

    int m_hero;

    int m_creature;

    int m_count;

};

// Building: the only bonus whose Read fills ONE field (0x4845f0 reads a
// single byte into the building slot); the town arrives later through
// SetTown, which is also where the building index is remapped.
// Mac RTTI names this class t_start_building_bonus (type_info of vtable data+0x411e8); formerly TCampaignBuildingBonus.
class t_start_building_bonus : public t_start_bonus {
public:
    virtual bool usesBitmapIcon() const;
    virtual const char* getIconResourceName() const;
    virtual int getIconIndex() const;
    virtual std::string getText() const;
    virtual void apply(int whichPlayer) const;
    virtual void read(TAbstractFile* file);
    virtual void setTown(int town);

    int m_town;
    int m_building;
};

// Artifact: hero and artifact, both signed words (0x4848a0).
// Mac RTTI names this class t_start_artifact_bonus (type_info of vtable data+0x41194); formerly TCampaignArtifactBonus.
class t_start_artifact_bonus : public t_start_bonus {
public:
    virtual bool usesBitmapIcon() const;
    virtual const char* getIconResourceName() const;
    virtual int getIconIndex() const;
    virtual std::string getText() const;
    virtual void apply(int whichPlayer) const;
    virtual void read(TAbstractFile* file);

    int m_hero;

    int m_artifact;
};

// Primary skills: a signed word hero id and then the four skill deltas
// read as raw bytes straight into the object (0x484bf0's `add edi,8`
// before a four-byte Read is what proves the array is the member, not
// four ints).
// Mac RTTI names this class t_start_primary_skill_bonus (type_info of vtable data+0x41140); formerly TCampaignPrimarySkillBonus.
class t_start_primary_skill_bonus : public t_start_bonus {
public:
    virtual bool usesBitmapIcon() const;
    virtual const char* getIconResourceName() const;
    virtual int getIconIndex() const;
    virtual std::string getText() const;
    virtual void apply(int whichPlayer) const;
    virtual void read(TAbstractFile* file);

    int m_hero;

    char m_skills[kNumPrimarySkills];

};

// Secondary skill: a signed word hero id, then the skill and its mastery
// as unsigned bytes (0x484cf0).
// Mac RTTI names this class t_start_secondary_skill_bonus (type_info of vtable data+0x410e8); formerly TCampaignSecondarySkillBonus.
class t_start_secondary_skill_bonus : public t_start_bonus {
public:
    virtual bool usesBitmapIcon() const;
    virtual const char* getIconResourceName() const;
    virtual int getIconIndex() const;
    virtual std::string getText() const;
    virtual void apply(int whichPlayer) const;
    virtual void read(TAbstractFile* file);

    int m_hero;

    int m_skill;
    int m_level;
};

// Resource: a SIGNED byte selector and a full dword amount (0x484f00).
// The negative selectors are the two mixed rows the icon frame folds onto
// 7 and 8 (0x484d70).
// Mac RTTI names this class t_start_resource_bonus (type_info of vtable data+0x4108c); formerly TCampaignResourceBonus.
class t_start_resource_bonus : public t_start_bonus {
public:
    virtual bool usesBitmapIcon() const;
    virtual const char* getIconResourceName() const;
    virtual int getIconIndex() const;
    virtual std::string getText() const;
    virtual void apply(int whichPlayer) const;
    virtual void read(TAbstractFile* file);

    int m_resource;

    int m_amount;

};

// The scenario's "starting options" chooser, and it is a HIERARCHY: three
// concrete 13-slot vftables (0x63d98c, 0x63dad8, 0x63db0c) sit under an
// abstract root at 0x63d958 whose six unimplemented slots are __purecall
// and whose slots 5, 7 and 12 carry real shared bodies (0x484f80,
// 0x485090, 0x485000). The SLOT ROLES read straight off 0x63d98c, the
// start-BONUS option, whose every override is a one-line forward to one
// element of a std::vector<t_start_bonus*> at this+8:
//   slot 1 -> the element's building predicate (t_start_bonus+0x04)
//   slot 2 -> the element COUNT, `(_Last - _First) / 4`
//   slot 3 -> the element's icon .def name (t_start_bonus+0x08)
//   slot 4 -> the element's icon frame  (t_start_bonus+0x0c)
//   slot 6 -> the element's description (t_start_bonus+0x10)
//   slot 9 -> the list reader (the type byte 0..7 switch)
//   slot 10 -> Apply on the element campaign.briefingChoice selects
//   slot 11 -> SetTown from the map header's own main-town type
// and the player the whole list belongs to is the dword at +4, byte-proven
// three ways: the reader stores the FIRST byte it reads there, slot 10
// hands it to t_start_bonus::Apply as `whichPlayer`, and slot 11 indexes
// `header->playerSlotAttributes[+4]` with the 0x44 stride.
// The class names are native (the Mac RTTI records them; see
// customcampaign.h); the slot and method names are role inventions, since
// customcampaign.obj has no Dreamcast twin. Slots 5, 7 and 12 keep
// ordinal-derived names because only their bodies, not their callers, are
// decoded; their first parameter is the same opaque per-scenario record in
// all three (it carries a byte vector at +0x18, an int row at +0x4c, a
// vector at +0x70 and a five-dword bit block at +0x90).
// Mac RTTI names this class t_scenario_start_options (type_info of vtable data+0x4100c); formerly TCampaignStartOption.
class t_scenario_start_options {
public:
    // UpdateBonusIcons centres the frames when there are two choices.
    enum EChoiceCount {
        CHOICE_COUNT_PAIR = 2
    };
    // 0x484f40, and it is the DESTRUCTOR, not a constructor: the body is
    // one vptr store with no `mov eax,ecx`, which no VC6 constructor emits.
    // Defined out of line in the .cpp so the plain body is emitted at all;
    // 0x484f50, the root's `??_G`, then inlines it, as does every derived
    // destructor.
    virtual ~t_scenario_start_options();
    virtual bool usesBitmapIcon(int which) const = 0;
    virtual int getCount() const = 0;
    // The briefing passes the campaign being played (gpGame->sCampaign, an
    // SCampaign) here; only the crossover option reads it.
    virtual const char* getIconResourceName(void* activeCampaign, int which) const = 0;
    virtual int getIconIndex(int which) const = 0;
    // 0x484f80, inherited by the bonus and the third option: sums the
    // 5-dword bit block through the nibble table at 0x67729c and answers
    // the campaign's crossover index.
    // These queries only read the scenario in every concrete override.
    // Scenario ownership and constness are inferred from those bodies.
    virtual int getCrossoverPoolIndex(const TCampaignBrief::ScenarioStruct* scenario, int which) const;
    // The briefing passes the campaign file's header (a
    // CampaignHeaderStruct) here; the crossover option reopens its map.
    virtual std::string getText(void* campaignHeader, int which) const = 0;
    virtual int getStartingHeroId(int which) const;
    virtual int getPlayer(int which) const = 0;
    virtual void read(TAbstractFile* file) = 0;
    // `ret 4`: the slot takes one argument this option never reads, and
    // both sibling options answer it with the shared do-nothing at
    // 0x485d80.
    virtual void apply(void* scenario) = 0;
    virtual void setTown(CMapHeaderData* header) = 0;
    // 0x485000: every prerequisite scenario the record marks must already
    // be completed in gpGame->campaign.mapScores.
    virtual bool canUseCrossoverPool(const TCampaignBrief::ScenarioStruct* scenario, int value) const;
};

// Vftable 0x63d98c, 0x18 bytes: the player at +4 and the bonus list at +8.
// Mac RTTI names this class t_bonus_options (type_info of vtable data+0x40fd0); formerly TCampaignStartBonusOption.
class t_bonus_options : public t_scenario_start_options {
public:
    virtual ~t_bonus_options();
    virtual bool usesBitmapIcon(int which) const;
    virtual int getCount() const;
    virtual const char* getIconResourceName(void* activeCampaign, int which) const;
    virtual int getIconIndex(int which) const;
    virtual std::string getText(void* campaignHeader, int which) const;
    virtual int getPlayer(int which) const;
    virtual void read(TAbstractFile* file);
    virtual void apply(void* scenario);
    virtual void setTown(CMapHeaderData* header);

    int m_player;
    std::vector<t_start_bonus*> m_bonuses;
};
SIZE(t_bonus_options, 0x18);

// The scenario's OTHER two starting-options records, both 0x14 bytes and
// both one std::vector at +4 behind the shared 13-slot base. The type byte
// ScenarioStruct::Read switches on picks between the three: 1 is the bonus
// list above, 2 the crossover-hero choices and 3 the starting-hero choices.
// Names are role inventions. Dreamcast's older customcampaign.obj has no
// counterpart of either starting-option class; their roles are proven by
// the icon getters: the crossover option's icon is the large portrait of
// the first hero in gpGame->campaign.carryOverHeroes[mapScores[s].index]
// (0x4854c0) and the starting-hero option's is akHeroTraits[hero]'s own
// (0x485a60). Both answer slot 1 with the shared `mov al,1; ret 4` at
// 0x485a30, slot 4 with the program-wide `xor eax,eax; ret 4` at 0x4ec560
// and slots 10/11 with the `ret 4` at 0x485d80 - three /OPT:ICF folds, so
// only one copy of each is claimed anywhere in the tree.

// One crossover choice: the player position the carry-over pool is handed
// to, and the scenario whose mapScores row names that pool. Both are one
// byte in the file and every consumer sign-extends them (`movsx`).
struct TCampaignCrossoverChoice {
    signed char m_player;
    signed char m_scenario;
};

// Vftable 0x63dad8. Its implicit constructor is inlined at ScenarioStruct::
// Read's `new` site, so no declarator is needed here.
// Mac RTTI names this class t_crossover_options (type_info of vtable data+0x40f70); formerly TCampaignStartCrossoverOption.
class t_crossover_options : public t_scenario_start_options {
public:
    const hero* getFirstCrossoverHero(const SCampaign* campaign, int which) const;
    virtual bool usesBitmapIcon(int which) const;
    virtual int getCount() const;
    virtual const char* getIconResourceName(void* activeCampaign, int which) const;
    virtual int getIconIndex(int which) const;
    virtual int getCrossoverPoolIndex(const TCampaignBrief::ScenarioStruct* scenario, int which) const;
    virtual std::string getText(void* campaignHeader, int which) const;
    virtual int getPlayer(int which) const;
    virtual void read(TAbstractFile* file);
    virtual void apply(void* scenario);
    virtual void setTown(CMapHeaderData* header);
    virtual bool canUseCrossoverPool(const TCampaignBrief::ScenarioStruct* scenario, int value) const;

    std::vector<TCampaignCrossoverChoice> m_choices;
};
SIZE(t_crossover_options, 0x14);

// One starting-hero choice: the player position and the hero id, both read
// as a signed byte and a signed word but held as ints - GetPlayer reads the
// element at stride 8 and slot 7 the dword behind it.
struct TCampaignHeroChoice {
    int m_player;
    int m_hero;
};

// Vftable 0x63db0c. ScenarioStruct::Read calls the retained default
// implicit constructor at 0x4883d0. Mac 0x96734..0x96760 expands its
// base and derived vptr stores and calls the vector constructor, in the
// same pattern as the bonus and crossover arms.
// This class overrides slot 7 and inherits slots 5 and 12 unchanged.
// Mac RTTI names this class t_start_hero_options (type_info of vtable data+0x40f0c); formerly TCampaignStartHeroOption.
class t_start_hero_options : public t_scenario_start_options {
public:
    virtual bool usesBitmapIcon(int which) const;
    virtual int getCount() const;
    virtual const char* getIconResourceName(void* activeCampaign, int which) const;
    virtual int getIconIndex(int which) const;
    virtual std::string getText(void* campaignHeader, int which) const;
    virtual int getStartingHeroId(int which) const;
    virtual int getPlayer(int which) const;
    virtual void read(TAbstractFile* file);
    virtual void apply(void* scenario);
    virtual void setTown(CMapHeaderData* header);

    std::vector<TCampaignHeroChoice> m_choices;
};
SIZE(t_start_hero_options, 0x14);

// The starting-options type byte ScenarioStruct::Read switches on, in its
// own `dec/je` chain order, is campaignmap.h's TScenarioOptionsType. Zero
// (and anything past three) leaves the scenario without a record at all.

// TCampaignBrief's two campaign-file records are defined here, behind
// SCampaign: the /Od SoD 3.1 game emits SCampaign's getters, then the
// scenario's (0x4a5ea0..0x4a5ee0) and the header's (0x4a5f10..0x4a5fa0)
// behind the briefing constructor, and retail's run there is
// getCampaignFileName, getCampaignName, getCampaignDescription (0x45a3e0..);
// Dreamcast still defined the header record in campaignbrief.cpp.
//
// StartScenario passes this exact nested record to game::NewMap.
struct TCampaignBrief::ScenarioStruct {
    std::string m_name;
    int m_offset;

private:
    // Stored map-data span, not inflated output size: Mac 0x97310 adds
    // this field to the underlying stream offset before loadMapHeader
    // opens the next inflater. Retail tests it with signed jle.
    // ScenarioStruct::read owns its only write; callers query the span
    // or hasMap. The original name is unknown.
    int m_mapDataSize;

public:
    // Mac reads this plane through MSL's packed vector<bool> (0x9d354
    // insert, 0x99fb8 test). VC6's std::vector<bool> is the primary
    // template over one-byte bools (only vector<bool,
    // allocator<unsigned int>> is the packed _Bvector), which is what
    // GetAvailableScenarios (0x488f00) walks: byte elements at +0x1c
    // and the prologue pointer at +0x3c.
    std::vector<bool> m_prerequisites;

    std::string m_regionDesc;

public:
    signed char m_regionColor;
    signed char m_difficulty;
    // The loader reads regionColor/difficulty as bytes at +0x38/39;
    // prologue starts at +0x3c.
    MapTextStruct* m_prologue;
    MapTextStruct* m_epilogue;
    bool m_retainXp;
    bool m_retainPskills;
    bool m_retainSskills;
    bool m_retainSpellbook;
    bool m_retainArtifacts;
    // The loader expands five retention bits into booleans at +0x44..48;
    // m_crossoverHeroCounts starts at +0x4c.

private:
    // Per-player crossover hero counts: applyMapHeader copies
    // each player slot's m_numPlaceholders here. External
    // initialization uses the setter; scenario queries own the reads.
    int m_crossoverHeroCounts[kNumPlayers];

public:
    // Copied from CMapHeaderData; native 0x941e4 uses the same enum-vector
    // cleanup. The installed MSL THeroID clear matches all 56 native bytes.
    std::vector<THeroID> m_heroPlaceholders;
    std::bitset<kNumCreatureTypes> m_crossoverCreatures;
    std::bitset<kNumArtifacts> m_crossoverArtifacts;

    // Owned by this scenario: read constructs it and the destructor
    // deletes it. The /Od SoD 3.1 callers (getBonusText 0x4a3dd0) read
    // the field directly; no accessor exists. Name inferred.
    t_scenario_start_options* m_options;

    int getStartOptionCount() const;
    // The /Od SoD 3.1 bonus-icon refresh asks the scenario, which asks
    // its option record (0x4a3d00, 0x4a3d40, 0x4a3d80); names follow
    // the option's own virtuals.
    bool usesBitmapIcon(int which) const;
    int getIconIndex(int which) const;
    const char* getIconResourceName(void* activeCampaign, int which) const;
    // Forwards to the owned option record like getStartOptionCount and
    // getBonusText. UpdateAllyEnemyFlags' evaluation order needs the
    // choice as this query's argument; the name is inferred.
    int getStartOptionPlayer(int choice) const;

    ScenarioStruct();
    // Retail 0x487e40 (`ret 0xc`): reads one scenario record out of
    // the campaign stream. The second argument is the region's own
    // scenario count (the prerequisite bitmap's width) and the third
    // the campaign file version. Name provisional - no Dreamcast row
    // covers this Complete-only type.
    void read(TAbstractFile* infile, int numScenarios,
              int campaignVersion);
    // Complete's campaign-map loader calls this on the selected
    // scenario record for each matching map hero placeholder.  The
    // receiver offsets prove this is ScenarioStruct itself; both
    // arguments are fixed by the 0x10-byte placeholder stride and the
    // 0x492-byte carry-over hero vector stride.
    void initializeCrossoverHero(HeroPlaceholderData* placeholder,
                                 hero* sourceHero);
    // Retail 0x487020, the placeholder half of the same pass: a map
    // hero placeholder with no carried hero behind it becomes a live
    // hero of the player's own alignment (or the carried record is
    // re-homed first), is dropped on the object's trigger cell and
    // registered with its player, the availability table and the
    // fog. `this` is dead in the body - the receiver is fixed by the
    // call site, not by the code. Name provisional.
    void placeStartingHero(HeroPlaceholderData* placeholder);
    // Retail 0x487290, game::NewMap's second campaign callee: the map's
    // hero placeholders are sorted by power rating and handed the
    // scenario's carried heroes, strongest first. Name provisional.
    void placeCrossoverHeroes();
    // Retail 0x487900, game::NewMap's third campaign callee: every
    // artifact the scenario's carry-over pool still holds is offered to
    // the option's player, and the option's own Apply runs last. Name
    // provisional.
    void giveCrossoverArtifacts();
    // Complete-only retained wrapper at 0x4884c0.  The campaign-header
    // wrapper below is its sole direct caller.
    void startScenario(std::streambuf* stream, int option);
    void playText(bool epilogue);
    bool prerequisitesMet() const;
    std::string getBonusText(CampaignHeaderStruct* campaign, int option);
    ~ScenarioStruct();
    void loadMapHeader(std::streambuf* stream, NewSMapHeader* mapHeader,
                       int which);
    // This output plane is only cleared, set and tested for membership.
    // Bool is inferred from those uses; native bytes prove width only.
    // Const: SoD 3.1 /Od 0x4f1fc0 indexes the placeholders through the
    // const vector subscript (0x4f76a0).
    void markCrossoverHeroes(bool* wanted) const;
    bool hasCrossover(int player) const;
    // The loader needs the scalar span to advance its stream offset.
    int getMapDataSize() const { return m_mapDataSize; }
    signed char getDifficulty() const { return m_difficulty; }
    // Inferred helper; no native record. The briefing constructor's
    // region loop reads the colour through it (retail's call set).
    signed char getRegionColor() const { return m_regionColor; }
    // Mac places this string copy just after CampaignBriefHandler and
    // the quest completion text copy after type_quest_guard::do_event. Each
    // follows its first use in SoD 3.1 too. On Windows they share the
    // body at 0x45bad0. Both read a string at +0x28.
    VA(0x0045bad0, 0x134)
    MAC_ADDRESS(0x068228, 0x24)
    std::string getRegionDescription() const { return m_regionDesc; }
    void setOffset(int offset) { m_offset = offset; }
    // Mac repeats this positive-size scenario predicate in the map
    // count, pool query and pruning path. Name/boundary are inferred.
    // SoD 3.1 /Od 0x4a5ee0 reads the field, not getMapDataSize().
    bool hasMap() const { return m_mapDataSize > 0; }
    int getMaxCrossoverHeroes() const;
    void applyMapHeader(NewSMapHeader* mapHeader);
    bool usesCrossoverPool(int pool) const;
};
SIZE(TCampaignBrief::ScenarioStruct, 0xa8);

struct TCampaignBrief::CampaignHeaderStruct {
    // Complete's Load body sets OPEN_FAILED when its reader factory
    // returns null and VERSION_UNSUPPORTED when campaign_version < 4.
    enum EFileError {
        CAMPAIGN_FILE_OK = 0,
        CAMPAIGN_FILE_OPEN_FAILED = 1,
        CAMPAIGN_FILE_VERSION_UNSUPPORTED = 2
    };

    EFileError m_fileError;
    // The /Od SoD 3.1 TCampaignBrief constructor reads the load error
    // through this (0x4a5f10); name inferred.
    EFileError getFileError() const { return m_fileError; }

    std::string m_fileName;

public:
    int m_campaignVersion;
    int m_regionMap;

    std::string m_campaignName;
    std::string m_campaignDesc;
    std::vector<ScenarioStruct*> m_scenarios;

public:
    unsigned char* m_data;
    // FreeData (0x4887e0) destroys it through vtable slot 0 with the
    // deleting flag, and the two loaders hand it to ScenarioStruct.
    // A std::streambuf (a filebuf or a strstreambuf by Load's vftable
    // stores): the loaders seek it through slot 8 with seekoff's
    // hidden-return-plus-three ABI and wrap it in a TGzInflateBuf.
    std::streambuf* m_stream;
    bool m_variableDifficulty;
    // The loader stores variableDifficulty as a bool at +0x54 and
    // campaignMusic as an int at +0x58.
    int m_campaignMusic;

    CampaignHeaderStruct(const char* filename);
    ~CampaignHeaderStruct();
    // SoD 3.1 /Od 0x4a3fb0: the briefing's difficulty arrows read the
    // flag through this getter; name ours.
    bool hasVariableDifficulty() const { return m_variableDifficulty; }
    bool load();
    bool loadScenario(int which, NewSMapHeader* mapHeader);
    // Header inlines: the /Od SoD 3.1 build emits both as COMDATs in the
    // getter run after TCampaignBrief's constructor (0x4a5f50, 0x4a5fa0).
    VA(0x0045a520, 0x134)
    MAC_ADDRESS(0x067098, 0x24)
    std::string getCampaignName() const { return m_campaignName; }
    VA(0x0045a660, 0x134)
    MAC_ADDRESS(0x067074, 0x24)
    std::string getCampaignDescription() const { return m_campaignDesc; }
    std::string getFileName() const;
    void startMusic();
    void getAvailableScenarios(unsigned char* available) const;
    void startScenario(int which, int option);
    void playScenarioText(int which, bool epilogue);
    void freeData();
    int getNumMaps() const;
    void markRequiredCampaignHeroes(bool* wanted) const;
    // Signed count boundary shared by briefing selection and pool pruning.
    // Windows retains the nested vector query in both expansions; the
    // original helper name and class ownership remain inferred.
    int getScenarioCount() const { return m_scenarios.size(); }
    int getRegionMap() const { return m_regionMap; }
    // Mac 0x645b8 (UpdateAllyEnemyFlags) retains the vector storage call
    // one accessor level around operator[] leaves. Name inferred.
    ScenarioStruct* getScenario(int which) { return m_scenarios[which]; }
    // SoD 3.1 /Od 0x4f57f0 calls the vector's const subscript in the
    // scenario scan in pruneCrossoverHeroes.
    const ScenarioStruct* getScenario(int which) const { return m_scenarios[which]; }
    // The player slot a scenario's start option hands the briefing choice
    // to. CampaignBriefHandler's OK arm asks the header in one call:
    // retail keeps the campaign, storage and scenario pointers in EAX
    // (0x45b9d4..) and prices the lookup as one top-level inline site
    // between the map header's constructor and destructor. The /Od
    // SoD 3.1 body (0x4a2b90) calls the vector's const subscript
    // at 0x4a7a20 directly. The mutable subscript is at 0x4a7a50.
    int getStartOptionPlayer(int which, int choice) const
    {
        return m_scenarios[which]->getStartOptionPlayer(choice);
    }

    void clearScenarios();
};
SIZE(TCampaignBrief::CampaignHeaderStruct, 0x5c);

// SoD 3.1 /Od 0x4edf30 sign-extends the campaign's byte at +0xc.
inline int SCampaign::getCrossoverArrayIndex() const
{
    return m_crossoverArrayIndex;
}

// Defined after the class: inside it, the extra in-class body moves
// t_crossover_options::getText (customcampaign) off its exact form.
inline void SCampaign::setCheater(bool cheater)
{
    bIsCheater = cheater;
}

// SoD 3.1 /Od 0x4edf50 tests the two collections before reading the
// player's placeholder quota. Mac expands these tests at 0x93168.
inline bool TCampaignBrief::ScenarioStruct::hasCrossover(int player) const
{
    return m_crossoverArtifacts.count() > 0
        || m_heroPlaceholders.size() > 0
        || m_crossoverHeroCounts[player] > 0;
}

// Scenario count and player queries, expanded at Mac 0x650dc/0x65318 and
// 0x95ee4. Their header bodies serve briefing and campaign callers; names
// and inline placement are inferred. Both read m_options themselves: through
// getStartOptions() the extra inline level moves the scenario pointer one
// register along (regalloc.md 3a-1) in Select (retail EAX),
// UpdateAllyEnemyFlags (retail ECX) and pruneCrossoverHeroes, all three
// exact with the direct member.
inline int TCampaignBrief::ScenarioStruct::getStartOptionCount() const
{
    return m_options->getCount();
}

inline bool TCampaignBrief::ScenarioStruct::usesBitmapIcon(int which) const
{
    return m_options->usesBitmapIcon(which);
}

inline int TCampaignBrief::ScenarioStruct::getIconIndex(int which) const
{
    return m_options->getIconIndex(which);
}

inline const char* TCampaignBrief::ScenarioStruct::getIconResourceName(
    void* activeCampaign, int which) const
{
    return m_options->getIconResourceName(activeCampaign, which);
}

inline int TCampaignBrief::ScenarioStruct::getStartOptionPlayer(int choice) const
{
    return m_options->getPlayer(choice);
}

// The building bonus's two per-town tables, both indexed with the town
// as the outer row: 0x6755b8 gives the icon .def name for each of a
// town's 44 building slots and 0x6888c0 (g_eventBuildingIds, town.h)
// remaps a bonus's building index when the town is set. This one's
// definition (customcampaign.cpp) carries the town-type outer bound.
extern const char* g_campaignBuildingIconNames[][MAX_BUILDING_TYPE];

// Dreamcast keeps the pre-v28 campaign record in this header.
#include "customcampaign_legacy.h"

#endif  /* HOMM3_CUSTOMCAMPAIGN_H */
