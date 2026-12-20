// Hero.h - the map's heroes (Hero.cpp; Loki h3maped object 15).
//
// The hero definition the map specifications customize and the per-class
// traits table the hero dialogs read. Each class row (0x1c
// bytes; h3maped's constructor 0x44a882) holds the class's object type,
// its town type, its name (copied from the game's class traits by the
// table's initializer 0x44a8b5) and the set of the class's heroes, whose
// first member the hero constructors read (0x44c0ec). Loki's RoE row kept
// a first hero id and a prototype array instead.
#ifndef HOMM3_EDITOR_HERO_H
#define HOMM3_EDITOR_HERO_H

#include <bitset>
#include <map>
#include <set>
#include <string>
#include <vector>

#include "armygrp.h"
#include "artifact.h"
#include "gameversion.h"
#include "heroclass.h"
#include "heroid.h"
#include "herospec.h"
#include "objecttype.h"
#include "primaryskill.h"
#include "town_type.h"
#include "Editor/Army.h"
#include "Editor/Array.h"
#include "Editor/ObjectSpecializations.h"
#include "Editor/Player.h"
#include "Editor/RawStream.h"
#include "Editor/RefCountingPtr.h"

// A hero's definition: what the map specifications let a map customize
// per hero. A copy-on-write handle (4 bytes; the map keeps 156 of them and
// the hero traits rows one each) to its 0x54-byte implementation. Equality
// (0x44a77a) compares every member; the map saves a hero only where it
// differs from the game's. The setters (0x44a544..0x44a747) do nothing on
// an equal value, so an unchanged prototype keeps sharing its copy.
class THeroPrototype {
public:
    // The longest name the map text's import keeps (h3maped 0x425267).
    enum {
        s_kMaxNameLen = kMaxHeroNameLength,
        s_kMaxSecSkills = kNumSecSkillsPerHero,
        s_kMaxBackpackSize = HERO_BACKPACK_CAPACITY
    };

    // The hero's secondary skills: a count, then a skill and a mastery byte
    // each.
    class TSecondarySkills : public std::map<TSecondarySkill, TSkillMastery> {
    public:
        // The stream temporary in THero::read has separate construction and
        // completed-object cleanup states in retail.
        TSecondarySkills() {}
        TSecondarySkills(TRawIStream* pIStream, int version) { read(pIStream, version); }

        void read(TRawIStream* pIStream, int version);
        void write(TRawOStream* pOStream, int version) const;
    };

    // The worn artifact per slot (none: -1) and the backpack, a multiset
    // (0x5c; equality 0x428ac9). From map version 21 an artifact is a
    // short, before it a byte; from version 27 (the edition's Shadow of
    // Death) the misc slot 5 is stored too. As in Loki, the backpack is
    // read through the const getBackpack and changed through getPBackpack.
    class TArtifactContainer {
    public:
        TArtifactContainer() : _m_aSlot(eArtifactNone) {}
        TArtifactContainer(TRawIStream* pIStream, int version) : _m_aSlot(eArtifactNone)
        {
            read(pIStream, version);
        }

        void read(TRawIStream* pIStream, int version);
        void write(TRawOStream* pOStream, int version) const;

        TArtifact getSlot(TArtifactSlot slot) const { return _m_aSlot[slot]; }
        void setSlot(TArtifactSlot slot, TArtifact artifact);
        std::multiset<TArtifact>* getPBackpack() { return &_m_backpack; }
        const std::multiset<TArtifact>& getBackpack() const { return _m_backpack; }

        friend bool operator==(const TArtifactContainer& lhs, const TArtifactContainer& rhs)
        {
            return lhs._m_aSlot == rhs._m_aSlot && lhs._m_backpack == rhs._m_backpack;
        }
        friend bool operator!=(const TArtifactContainer& lhs, const TArtifactContainer& rhs) { return !(lhs == rhs); }

    private:
        TArray<TArtifact, kNumArtifactSlots> _m_aSlot;
        std::multiset<TArtifact> _m_backpack;
    };

    // The spells the hero knows (constructed from a map by 0x426cde).
    class TSpells : public std::bitset<kNumSpells> {
    public:
        TSpells() {}
        TSpells(const std::bitset<kNumSpells>& spells) : std::bitset<kNumSpells>(spells) {}
        // Retail retains the default bitset constructor and this class's read.
        VA(0x00426cde, 0x1d)
        TSpells(TRawIStream* pIStream, int version) { read(pIStream, version); }

        void read(TRawIStream* pIStream, int version);
        void write(TRawOStream* pOStream, int version) const;
    };

    // The four primary skills, a byte each in a map.
    //
    // Evidence: unsigned. The reader takes unsigned char and the writer
    // stores unsigned char; Loki's editor has TArray<unsigned int, 4> and no
    // TArray<int, 4>; and the game keeps the comparison GameMap's hero
    // settings writer calls from Quest (h3maped 0x4959fb), so GameMap did
    // not define the signed instance, which only the quest's levels use.
    class TPrimarySkills : public TArray<unsigned int, kNumPrimarySkills> {
    public:
        TPrimarySkills() : TArray<unsigned int, kNumPrimarySkills>(0) {}
        TPrimarySkills(TRawIStream* pIStream, int version) { read(pIStream, version); }

        TPrimarySkills& operator=(const TArray<unsigned int, kNumPrimarySkills>& other)
        {
            TArray<unsigned int, kNumPrimarySkills>::operator=(other);
            return *this;
        }

        void read(TRawIStream* pIStream, int version);
        void write(TRawOStream* pOStream, int version) const;
    };

    // Complete retains this default constructor at 0x44c9a3: construct a
    // zero player mask, complement it, then construct the stored mask.
    // The original wrapper name is unknown; the public interface uses TPlayerMask.
    class TAvailability : public TPlayerMask {
    public:
        VA(0x0044c9a3, 0x26)
        TAvailability() : TPlayerMask(~TPlayerMask()) {}

        TAvailability& operator=(const TPlayerMask& availability)
        {
            TPlayerMask::operator=(availability);
            return *this;
        }
    };

    void setName(const std::string& newName);
    void setBiography(const std::string& newBiography);
    void setSecondarySkills(const TSecondarySkills& newSecondarySkills);
    void setArtifacts(const TArtifactContainer& newArtifacts);
    void setSpells(const TSpells& newSpells);
    void setPrimarySkills(const TArray<unsigned int, kNumPrimarySkills>& newPrimarySkills);
    void setSex(int newSex);
    void setPortrait(int newPortrait);
    void setExperience(int newExperience);
    void setAvailability(const TPlayerMask& newAvailability);

    const std::string& getBiography() const { return _m_pImpl->m_biography; }
    const TSecondarySkills& getSecondarySkills() const { return *_m_pImpl->m_pSecondarySkills; }
    const TArtifactContainer& getArtifacts() const { return *_m_pImpl->m_pArtifacts; }
    const TSpells& getSpells() const { return _m_pImpl->m_spells; }
    const TPrimarySkills& getPrimarySkills() const { return _m_pImpl->m_aPrimarySkill; }
    int getSex() const { return _m_pImpl->m_sex; }
    int getExperience() const { return _m_pImpl->m_experience; }
    const std::string& getName() const { return _m_pImpl->m_name; }
    int getPortrait() const { return _m_pImpl->m_portrait; }
    const TPlayerMask& getAvailability() const { return _m_pImpl->m_availability; }

    friend bool operator==(const THeroPrototype& lhs, const THeroPrototype& rhs);

private:
    struct _TImpl {
        // Retail initializes these scalar prototype defaults to zero.
        VA(0x0044c90f, 0x94)
        _TImpl() : m_sex(0), m_portrait(0), m_experience(0) {}

        std::string m_name;
        std::string m_biography;
        TRefCountingPtr<TSecondarySkills> m_pSecondarySkills;
        TRefCountingPtr<TArtifactContainer> m_pArtifacts;
        TSpells m_spells;
        TPrimarySkills m_aPrimarySkill;
        int m_sex;
        int m_portrait;
        int m_experience;
        TAvailability m_availability;
    };

    TRefCountingPtr<_TImpl> _m_pImpl;
};

// What heroes and hero placeholders share: an owner and the hero they
// stand for (RTTI TBasicHero: its vtable, then the playable base; slot 0
// answers no hero, 0x44ad60).
class TBasicHero : public TPlayableObject {
public:
    TBasicHero(const TObjectType& objType, TPlayer owner);
    TBasicHero(const TObjectType& objType, TRawIStream* pIStream, int version);

    virtual THeroID getHeroID() const;
    // Whether it stands for one of the game's heroes.
    bool hasHeroID() const { return getHeroID() != eHeroNone; }
};

// A placeholder for a hero the campaign carries over: a hero id, or none
// and the power rank of the hero to place (the copy constructor 0x440342).
class THeroPlaceholder : public TBasicHero {
public:
    THeroPlaceholder(const TObjectType& objType, TPlayer owner);
    THeroPlaceholder(const TObjectType& objType, TRawIStream* pIStream, int version);

    enum { s_kMinPowerRank = 1, s_kMaxPowerRank = 8 };

    virtual THeroID getHeroID() const;
    void setHeroID(THeroID newHeroID);
    unsigned int getPowerRank() const { return _m_powerRank; }
    void setPowerRank(unsigned int newPowerRank);

    virtual void write(TRawOStream* pOStream, int version) const;
    virtual bool isCustomized() const;

private:
    unsigned int _m_powerRank;
    THeroID _m_heroID;
};

// A hero on the map: linkable (+0) and a basic hero (+0xc), then what a
// map may customize (0x110 bytes before the vtordisp). The copy
// constructor 0x440a2b copies the members in this order. The reader
// (0x44b09a) reads each customization flag before its member: the first
// eight flags fill byte +0x18 in declaration order and the experience
// flag, added last, opens byte +0x19.
class THero : public TLinkableObject, public TBasicHero {
public:
    enum { s_kMaxExperience = 99999999 };

    // One row per hero (16 bytes): the game's definition, the class, the
    // game versions that have the hero (indexed by the map's version,
    // 0x42373b) and whether the hero is a special one.
    struct TTraits {
        TTraits() : m_class(kNumHeroClasses), m_bSpecial(false) {}

        THeroPrototype m_prototype;
        THeroClass m_class;
        std::bitset<kNumGameVersions> m_gameVersions;
        bool m_bSpecial;
    };

    // One row per class (0x1c bytes; constructor 0x44a882): the class's
    // object type, its town type, its name and the set of the class's
    // heroes, whose first member gives a hero of the class its default
    // portrait (0x44c0ec). A last row stands for the random hero.
    struct TClassTraits {
        TClassTraits(const TObjectType& objType, TTownType townType)
            : m_objType(objType), m_townType(townType), m_name(NULL) {}

        const TObjectType& m_objType;
        TTownType m_townType;
        const char* m_name;
        std::set<THeroID> m_heroes;
    };

    // One name per row of priskill.txt (PrimarySkillTraits.cpp).
    struct TPrimarySkillTraits {
        const char* m_name;
    };

    // One row per secondary skill: its name (Loki's TSecondarySkillTraits;
    // copied from the game's skill traits, 0x44af1b).
    struct TSecondarySkillTraits {
        const char* m_name;
    };

    // h3maped 0x5857d4: points at the 156 hero rows (one per THeroID).
    static TTraits* s_akTraits;
    // h3maped 0x5857d8: points at the nineteen rows (one per THeroClass and
    // the random hero's).
    static TClassTraits* s_akClassTraits;
    // h3maped 0x5857dc: points at the 28 rows (one per secondary skill).
    static TSecondarySkillTraits* s_akSecondarySkillTraits;
    // One name per row of skilllev.txt, basic mastery first
    // (SkillMasteryTraits.cpp).
    // The same row type as the primary skills': Hero.cpp defines both table
    // pointers in one declaration (one initializer, h3maped 0x44af3c).
    typedef TPrimarySkillTraits TSkillMasteryTraits;

    // Points at the four rows.
    static TPrimarySkillTraits* s_akPrimarySkillTraits;
    // Points at the three rows.
    static TSkillMasteryTraits* s_akSkillMasteryTraits;

    static void initialize();

    THero(const TObjectType& objType, TPlayer owner);

    // The hero's id as the map stores it, a byte (a random hero has none,
    // 0xff, and ignores a new one; 0x44bf12, 0x45726f).
    virtual void setStoredHeroID(unsigned char heroID) = 0;
    virtual unsigned char getStoredHeroID() const = 0;

    virtual void importText(std::istream* pIStream, EGameVersion version);
    virtual void write(TRawOStream* pOStream, int version) const;
    virtual bool isCustomized() const;
    virtual bool hasText() const { return getBCustomName() || getBCustomBiography(); }
    virtual void exportText(std::ostream* pOStream, EGameVersion version) const;

    bool getBCustomName() const { return _m_bCustomName; }
    void setBCustomName(bool bCustomName) { _m_bCustomName = bCustomName; }
    bool getBCustomPortrait() const { return _m_bCustomPortrait; }
    void setBCustomPortrait(bool bCustomPortrait) { _m_bCustomPortrait = bCustomPortrait; }
    bool getBCustomArtifacts() const { return _m_bCustomArtifacts; }
    void setBCustomArtifacts(bool bCustomArtifacts) { _m_bCustomArtifacts = bCustomArtifacts; }
    const THeroPrototype::TArtifactContainer& getArtifacts() const { return _m_artifacts; }
    bool getBCustomExperience() const { return _m_bCustomExperience; }
    void setBCustomExperience(bool bCustomExperience) { _m_bCustomExperience = bCustomExperience; }
    int getExperience() const { return _m_experience; }
    // Loki THero::getPatrol/setPatrol (h3maped 0x8161a38/0x81617a0);
    // Loki THero::write reads the radius through getPatrol.
    int getPatrol() const { return _m_patrolRadius; }
    void setPatrol(int patrolRadius) { _m_patrolRadius = patrolRadius; }
    int getSex() const { return _m_sex; }
    bool getBCustomSecondarySkills() const { return _m_bCustomSecondarySkills; }
    void setBCustomSecondarySkills(bool bCustomSecondarySkills) { _m_bCustomSecondarySkills = bCustomSecondarySkills; }
    bool getBCustomArmy() const { return _m_bCustomArmy; }
    void setBCustomArmy(bool bCustomArmy) { _m_bCustomArmy = bCustomArmy; }
    bool getBCustomBiography() const { return _m_bCustomBiography; }
    void setBCustomBiography(bool bCustomBiography) { _m_bCustomBiography = bCustomBiography; }
    const std::string& getName() const { return _m_name; }
    int getPortrait() const { return _m_portrait; }
    const THeroPrototype::TSecondarySkills& getSecondarySkills() const { return _m_secondarySkills; }
    const TArmy& getArmy() const { return _m_army; }
    bool getBCustomSpells() const { return _m_bCustomSpells; }
    void setBCustomSpells(bool bCustomSpells) { _m_bCustomSpells = bCustomSpells; }
    const std::bitset<kNumSpells>& getSpells() const { return _m_spells; }
    bool getBCustomPrimarySkills() const { return _m_bCustomPrimarySkills; }
    void setBCustomPrimarySkills(bool bCustomPrimarySkills) { _m_bCustomPrimarySkills = bCustomPrimarySkills; }
    const TArray<unsigned int, kNumPrimarySkills>& getPrimarySkills() const { return _m_aPrimarySkill; }
    const std::string& getBiography() const { return _m_biography; }
    // h3maped 0x44b53a.
    void setArmy(const TArmy& newArmy);
    bool getBGroupedFormation() const { return _m_bGroupedFormation; }
    void setBGroupedFormation(bool bGroupedFormation) { _m_bGroupedFormation = bGroupedFormation; }

    void setName(const std::string& newName);
    void setPortrait(int newPortrait);
    void setSecondarySkills(const THeroPrototype::TSecondarySkills& newSecondarySkills);
    void setArtifacts(const THeroPrototype::TArtifactContainer& newArtifacts);
    void setBiography(const std::string& newBiography);
    void setSpells(const std::bitset<kNumSpells>& newSpells);
    void setPrimarySkills(const TArray<unsigned int, kNumPrimarySkills>& newPrimarySkills);
    void setExperience(int newExperience);
    void setSex(int newSex);

    // Whether the hero carries the artifact, worn or in the backpack (only
    // a hero with custom artifacts carries any).
    bool getBHasArtifact(TArtifact whichArtifact) const;

protected:
    void read(TRawIStream* pIStream, int version);

private:
    bool _m_bCustomName : 1;
    bool _m_bCustomPortrait : 1;
    bool _m_bCustomSecondarySkills : 1;
    bool _m_bCustomArmy : 1;
    bool _m_bCustomArtifacts : 1;
    bool _m_bCustomBiography : 1;
    bool _m_bCustomSpells : 1;
    bool _m_bCustomPrimarySkills : 1;
    bool _m_bCustomExperience : 1;
    std::string _m_name;
    int _m_portrait;
    THeroPrototype::TSecondarySkills _m_secondarySkills;
    TArmy _m_army;
    THeroPrototype::TArtifactContainer _m_artifacts;
    std::string _m_biography;
    std::bitset<kNumSpells> _m_spells;
    TArray<unsigned int, kNumPrimarySkills> _m_aPrimarySkill;
    int _m_experience;
    bool _m_bGroupedFormation;
    int _m_patrolRadius;
    int _m_sex;
};

// A hero of the map's choosing (RTTI TRandomHero).
class TRandomHero : public THero {
public:
    TRandomHero(const TObjectType& objType, TPlayer owner);
    TRandomHero(const TObjectType& objType, TRawIStream* pIStream, int version);

    virtual void setStoredHeroID(unsigned char heroID);
    virtual unsigned char getStoredHeroID() const;
};

// A specific hero (RTTI TIdentifiedHero; its basic hero's slot 0 answers
// the id at +0x110, 0x44c03e).
class TIdentifiedHero : public THero {
public:
    TIdentifiedHero(const TObjectType& objType);
    TIdentifiedHero(const TObjectType& objType, TPlayer owner, THeroID heroID);

    virtual THeroID getHeroID() const;
    virtual void setStoredHeroID(unsigned char heroID);
    virtual unsigned char getStoredHeroID() const;
    virtual void setHeroID(THeroID newHeroID);

    THeroClass getHeroClass() const { return s_akTraits[_m_heroID].m_class; }
    // Loki's inline class-traits accessor, adapted to Complete's hero IDs.
    const TClassTraits& getClassTraits() const { return s_akClassTraits[getHeroClass()]; }

private:
    THeroID _m_heroID;
};

// A specific hero walking the map (RTTI TNonRandomHero): its portrait is
// its class's first hero's unless the map customizes it, and its type name
// is its class's.
class TNonRandomHero : public TIdentifiedHero {
public:
    TNonRandomHero(const TObjectType& objType, TPlayer owner, THeroID heroID);
    TNonRandomHero(const TObjectType& objType, TRawIStream* pIStream, int version);

    virtual std::string getTypeName() const;
};

// A specific hero held in a prison (RTTI TPrison).
class TPrison : public TIdentifiedHero {
public:
    TPrison(const TObjectType& objType, THeroID heroID);
    TPrison(const TObjectType& objType, TRawIStream* pIStream, int version);
};

// The primary skill names (PrimarySkillTraits.cpp) and the skill mastery
// names (SkillMasteryTraits.cpp); THero::initialize loads both.
extern THero::TPrimarySkillTraits* akHeroPrimarySkillTraits;
extern THero::TSkillMasteryTraits* akHeroSkillMasteryTraits;

void InitializePrimarySkillTraitsTable();
void InitializeSkillMasteryTraitsTable();

#endif  /* HOMM3_EDITOR_HERO_H */
