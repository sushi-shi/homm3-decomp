// The editor's map model. TGameMap and its TLayer are copy-on-write
// handles, each a TRefCountingPtr to a private _TImpl defined in
// GameMap.cpp. A layer is a grid of TCells; a cell packs its terrain,
// river and road types and tiles and their flip flags into one word,
// followed by its object and shadow lists.
//
// Evidence: Loki h3maped object 12; the declarations keep Loki's spelling.
// A cell is 12 bytes (the cell lookup at 0x42a4d0 scales by 12).
#ifndef HOMM3_EDITOR_GAMEMAP_H
#define HOMM3_EDITOR_GAMEMAP_H

#include <bitset>
#include <exception>
#include <iosfwd>
#include <memory>
#include <set>
#include <string>
#include <vector>

#include "artifact_type.h"
#include "difficulty.h"
#include "gameversion.h"
#include "mapformat.h"
#include "secondaryskill.h"
#include "terrain_type.h"
#include "town_type.h"
#include "va.h"
#include "Editor/Array.h"
#include "Editor/Hero.h"
#include "Editor/MapObjectRef.h"
#include "Editor/Player.h"
#include "Point.h"
#include "Editor/RefCountingPtr.h"
#include "Uncopyable.h"

class TGameObject;
class TRawIStream;
class TRawOStream;
class TObjectType;
class TTimedEvent;
class TVictoryCondition;
class TLossCondition;
class TLinkableObject;
class THero;
class TQuest;
class TGenericObject;
class THeroPlaceholder;
class TNonRandomHero;
class TRandomHero;
class TPrison;
class TTown;
class TEvent;
class TMonster;
class TSign;
class TFlaggableObject;
class TMine;
class TAbandonedMine;
class TGarrison;
class TGameArtifact;
class TSpellScroll;
class TGameResource;
class TBlackBox;
class TScholar;
class TSeersHut;
class THolyGrail;
class TShrine;
class TGenerator;
class TRandomlyAlignedGenerator;
class TRandomlyLeveledGenerator;
class TRandomGenerator;
class TQuestGuard;
class TWitchHut;

typedef unsigned int TMapLayerObjectID;

// The artifacts a map may disable are TArtifact's kNumArtifacts.
//
// Evidence: The properties' mask is five dwords (h3maped 0x429d07 copies
// it whole).


// A rumor: a name and a text of at most s_kMaxTextLen characters, either
// both empty or both with something besides white space. The rumor
// editor's OnInitDialog limits its text edit to 300 characters.
class TRumor {
public:
    // importText's failure (the map's importText catches it).
    class TImportTextFailure : public std::exception {
    };

    enum { s_kMaxTextLen = 300 };

    TRumor() {}

    const std::string& getName() const { return _m_name; }
    const std::string& getText() const { return _m_text; }
    void setNameAndText(const std::string& newName, const std::string& newText);
    // The map text's rumor entry.
    //
    // Evidence: h3maped 0x4b465d reads, 0x4b49bd writes.
    void importText(std::istream* pIStream, EGameVersion version);
    void exportText(std::ostream* pOStream, EGameVersion version) const;

    friend bool operator==(const TRumor& lhs, const TRumor& rhs)
    {
        return lhs._m_name == rhs._m_name && lhs._m_text == rhs._m_text;
    }

private:
    std::string _m_name;
    std::string _m_text;
};

// A rumor in the map file: its name and text.
//
// Evidence: h3maped 0x4b4ad0.
TRawIStream& operator>>(TRawIStream& stream, TRumor& rumor);
TRawOStream& operator<<(TRawOStream& stream, const TRumor& rumor);

// Who may play a player, how the computer plays it, and its main town.
// Complete adds the town types the player may start with: the map's own
// default unless they are customized.
//
// Evidence: 0x18 bytes; the default is 0x423a2e. The flags share one byte
// (the save at 0x423b20 masks bits 0, 1, 2, 3 and 4).
class TPlayerInfo {
public:
    enum TBehaviorType {
        eBehaviorRandom = 0,
        s_kNumBehaviorTypes = 4
    };

    // Nobody plays it.
    //
    // Evidence: h3maped 0x427ee8.
    TPlayerInfo()
        : _m_bHumanPlayable(false), _m_bComputerPlayable(false), _m_bGenerateHero(false), _m_bHasMainTown(false),
          _m_bCustomTownTypes(false), _m_behaviorType(eBehaviorRandom) {}

    // The town types a player may start with, and whether one is drawn
    // at random among them.
    struct TTownTypes {
        TTownTypes() : m_bRandom(false) {}

        // The player page's comparison of its players.
        //
        // Evidence: h3maped 0x4747b2, after the page's code.
        VA(0x004747b2, 0x35)
        friend bool operator==(const TTownTypes& lhs, const TTownTypes& rhs)
        {
            return lhs.m_mask == rhs.m_mask && lhs.m_bRandom == rhs.m_bRandom;
        }

        std::bitset<kNumTownTypes> m_mask;
        bool m_bRandom;
    };

    void setBHumanPlayable(bool bPlayable) { _m_bHumanPlayable = bPlayable; }
    void setBComputerPlayable(bool bPlayable) { _m_bComputerPlayable = bPlayable; }
    void setBehaviorType(TBehaviorType newBehaviorType);
    void setBCustomTownTypes(bool bCustomTownTypes) { _m_bCustomTownTypes = bCustomTownTypes; }
    void setTownTypes(const TTownTypes& newTownTypes) { _m_townTypes = newTownTypes; }
    // The main town, where a hero may be generated.
    //
    // Evidence: 0x4942c6, 0x4942f3.
    void setMainTown(const TMapObjectRef& mainTownRef);
    void setBGenerateHero(bool bGenerateHero);
    // No main town, and so no hero generated at it.
    //
    // Evidence: 0x4942db.
    void clearMainTown();

    bool getBPresent() const { return _m_bHumanPlayable || _m_bComputerPlayable; }
    bool getBHumanPlayable() const { return _m_bHumanPlayable; }
    bool getBComputerPlayable() const { return _m_bComputerPlayable; }
    bool getBGenerateHero() const { return _m_bGenerateHero; }
    bool getBHasMainTown() const { return _m_bHasMainTown; }
    bool getBCustomTownTypes() const { return _m_bCustomTownTypes; }
    TBehaviorType getBehaviorType() const { return _m_behaviorType; }
    const TMapObjectRef& getMainTownRef() const { return _m_mainTownRef; }
    const TTownTypes& getTownTypes() const { return _m_townTypes; }

    // Whether the main town is set is not compared.
    //
    // Evidence: h3maped 0x47476f, after the player page's code.
    VA(0x0047476f, 0x43)
    friend bool operator==(const TPlayerInfo& lhs, const TPlayerInfo& rhs)
    {
        return lhs._m_bHumanPlayable == rhs._m_bHumanPlayable && lhs._m_bComputerPlayable == rhs._m_bComputerPlayable
               && lhs._m_bGenerateHero == rhs._m_bGenerateHero
               && lhs._m_bCustomTownTypes == rhs._m_bCustomTownTypes && lhs._m_behaviorType == rhs._m_behaviorType
               && lhs._m_mainTownRef == rhs._m_mainTownRef && lhs._m_townTypes == rhs._m_townTypes;
    }

private:
    bool _m_bHumanPlayable : 1;
    bool _m_bComputerPlayable : 1;
    bool _m_bGenerateHero : 1;
    bool _m_bHasMainTown : 1;
    bool _m_bCustomTownTypes : 1;
    TBehaviorType _m_behaviorType;
    TMapObjectRef _m_mainTownRef;
    TTownTypes _m_townTypes;
};

// The alliances: whether the map has teams, how many, and each player's.
//
// Evidence: 0x28 bytes; the map's assignment 0x42002a copies them in this
// order.
class TTeamInfo {
public:
    enum { s_kMinTeams = 2, s_kMaxTeams = 7 };

    // No teams, and the minimum of them when enabled.
    //
    // Evidence: h3maped 0x433635.
    TTeamInfo() : _m_bHasTeams(false), _m_numTeams(s_kMinTeams), _m_aPlayerTeam(0) {}

    friend bool operator==(const TTeamInfo& lhs, const TTeamInfo& rhs)
    {
        return lhs._m_bHasTeams == rhs._m_bHasTeams && lhs._m_numTeams == rhs._m_numTeams
               && lhs._m_aPlayerTeam == rhs._m_aPlayerTeam;
    }
    friend bool operator!=(const TTeamInfo& lhs, const TTeamInfo& rhs) { return !(lhs == rhs); }

    bool getBHasTeams() const { return _m_bHasTeams; }
    unsigned int getNumTeams() const { return _m_numTeams; }
    void setBHasTeams(bool bHasTeams) { _m_bHasTeams = bHasTeams; }
    void setNumTeams(unsigned int newNumTeams);
    unsigned int getPlayerTeam(TPlayer player) const;
    void setPlayerTeam(TPlayer player, unsigned int newTeam);

private:
    bool _m_bHasTeams;
    unsigned int _m_numTeams;
    TArray<unsigned int, kNumPlayers> _m_aPlayerTeam;
};

// Why an object could not be created.
//
// Evidence: The hierarchies are h3maped's RTTI (vtables
// 0x535234..0x5353b4, each with exception's two slots). Complete adds the
// NotSupportedByReleaseVersion pair; Loki also capped mines, generators and
// signs.
class TCreateObjectFailure : public exception {
};

class TCreateObjFailureTooManyInstancesOfTypeOnMap : public TCreateObjectFailure {
public:
    TCreateObjFailureTooManyInstancesOfTypeOnMap(int type, unsigned int cap) : _m_type(type), _m_cap(cap) {}

    int getType() const { return _m_type; }
    unsigned int getCap() const { return _m_cap; }

private:
    int _m_type;
    unsigned int _m_cap;
};

class TCreateObjFailureNotSupportedByReleaseVersion : public TCreateObjectFailure {
public:
    explicit TCreateObjFailureNotSupportedByReleaseVersion(EGameVersion requiredVersion)
        : _m_requiredVersion(requiredVersion) {}

    EGameVersion getRequiredVersion() const { return _m_requiredVersion; }

private:
    EGameVersion _m_requiredVersion;
};

class TCreateObjFailureNoAvailableHeroesInClass : public TCreateObjectFailure {
};

class TCreateObjFailureNoOwnerForHero : public TCreateObjectFailure {
};

class TCreateObjFailureTooManyHeroesOnMap : public TCreateObjFailureTooManyInstancesOfTypeOnMap {
public:
    TCreateObjFailureTooManyHeroesOnMap();
};

class TCreateObjFailureTooManyHeroesForPlayer : public TCreateObjectFailure {
};

class TCreateObjFailureTooManyTownsOnMap : public TCreateObjFailureTooManyInstancesOfTypeOnMap {
public:
    TCreateObjFailureTooManyTownsOnMap();
};

class TCreateObjFailureHolyGrailAlreadyPlaced : public TCreateObjectFailure {
};

// Why an object could not be placed.
class TPlaceObjectFailure : public exception {
};

class TPlaceObjFailureTooManyInstancesOfTypeOnMap : public TPlaceObjectFailure {
public:
    TPlaceObjFailureTooManyInstancesOfTypeOnMap(int type, unsigned int cap) : _m_type(type), _m_cap(cap) {}

    int getType() const { return _m_type; }
    unsigned int getCap() const { return _m_cap; }

private:
    int _m_type;
    unsigned int _m_cap;
};

class TPlaceObjFailureNotSupportedByReleaseVersion : public TPlaceObjectFailure {
public:
    explicit TPlaceObjFailureNotSupportedByReleaseVersion(EGameVersion requiredVersion)
        : _m_requiredVersion(requiredVersion) {}

    EGameVersion getRequiredVersion() const { return _m_requiredVersion; }

private:
    EGameVersion _m_requiredVersion;
};

class TPlaceObjFailureInvalidPlacement : public TPlaceObjectFailure {
};

class TPlaceObjFailurePlacementNotOnMap : public TPlaceObjFailureInvalidPlacement {
};

class TPlaceObjFailureNoAvailableHeroesInClass : public TPlaceObjectFailure {
};

class TPlaceObjFailureTooManyHeroesOnMap : public TPlaceObjFailureTooManyInstancesOfTypeOnMap {
public:
    TPlaceObjFailureTooManyHeroesOnMap();
};

class TPlaceObjFailureTooManyHeroesForPlayer : public TPlaceObjectFailure {
};

class TPlaceObjFailureTooManyTownsOnMap : public TPlaceObjFailureTooManyInstancesOfTypeOnMap {
public:
    TPlaceObjFailureTooManyTownsOnMap();
};

class TPlaceObjFailureHolyGrailTooCloseToEdge : public TPlaceObjFailureInvalidPlacement {
};

class TPlaceObjFailureHolyGrailAlreadyPlaced : public TPlaceObjectFailure {
};

// The map file's format version per edition (14, 21 and 28). The document
// stores the map's and checks a loaded file's against them; a Restoration
// of Erathia map's treasure messages keep its length limit.
DATA(0x00541460) extern const int akMapFileVersion[kNumGameVersions];

// The map: its specifications, its one or two layers and the bookkeeping
// of what is placed on them. A handle to a copy-on-write implementation;
// every member forwards to it.
//
// Evidence: h3maped 0x429a12..0x42a43a, in this order.
class TGameMap {
public:
    // The map's client, the document.
    //
    // Evidence: One pure virtual, first in its vtable (h3maped 0x5398a8).
    class TClient {
    public:
        virtual void onMapObjectRemoved(bool bSecondLayer, TMapLayerObjectID objID) = 0;
    };

    // importText's failure.
    //
    // Evidence: h3maped vtable 0x535378.
    class TImportTextFailure : public exception {
    };

    // The four map sizes: 36, 72, 108 and 144 tiles a side.
    //
    // Evidence: The dimension table at 0x535214.
    enum TSize {
        s_kNumSizes = MAP_SIZE_COUNT
    };

    enum TDifficulty {
        s_kNumDifficulties = GAME_DIFFICULTY_COUNT
    };

    // The most timed events a map holds; setTimedEvents checks it.
    //
    // Evidence: The map-event dialog compares with 500 at 0x4786a0.
    enum { s_kMaxTimedEvents = 500 };

    enum { s_kGrailMargin = 9 };

    // The map needs one enabled hero per town plus this many per playable slot.
    enum { s_kHeroesPerPlayableSlot = 10 };

    class TLayer;
    class TObjectFactory;

    static const TMapLayerObjectID s_kInvalidObjID;

    // Evidence: Public here: the layer's implementation reads the map's
    // dimension table (TGameMap::_TImpl::_s_akDimension), which g++ 2.95 let
    // Loki's private declaration grant and VC6 does not.
    class _TImpl;

    TGameMap(TClient* pClient, EGameVersion version, TSize size, bool bTwoLayer);
    TGameMap(TClient* pClient, EGameVersion version, std::streambuf* pStreamBuf, int fileVersion);
    // A copy sharing the map's state until either changes; the map
    // specifications sheet edits one.
    //
    // Evidence: h3maped 0x429a03.
    TGameMap(const TGameMap& other);
    ~TGameMap();
    TGameMap& operator=(const TGameMap& other);

    // The side in tiles of a map of the given size.
    static unsigned int getDimension(TSize size);
    // The factory every map creates its objects with; the editor's factory
    // installs itself on construction.
    //
    // Evidence: 0x45daef.
    static void setObjectFactory(const TObjectFactory* pObjectFactory);
    static void streamObject(std::streambuf* pStreamBuf, const TGameObject& obj);

    void importText(std::istream* pIStream);
    // Layers are numbered: 0 is the surface and 1 the underground. Callers
    // that know which pass bool bSecondLayer.
    //
    // Evidence: Loki's asserts spell them `num < 1 || ( _m_bTwoLayer && num <
    // 2 )` and `_m_aLayer.size() == ( _m_bTwoLayer ? 2 : 1 )`, and Loki's
    // getPLayer(bool) bodies (getPLayer__8TGameMapb, -O0) branch on the flag
    // to push 1 or 0.
    TLayer* getPLayer(unsigned int num);
    TLayer* getPLayer(bool bSecondLayer) { return getPLayer(bSecondLayer ? 1U : 0U); }
    void setName(const std::string& newName);
    void setDesc(const std::string& newDesc);
    void setDifficulty(TDifficulty newDifficulty);
    void setMaxHeroLevel(unsigned int newMaxHeroLevel);
    void setPlayers(const TArray<TPlayerInfo, kNumPlayers>& newPlayers);
    void setTeamInfo(const TTeamInfo& newTeamInfo);
    void setRumors(const std::vector<TRumor>& newRumors);
    void setTimedEvents(const std::vector<TTimedEvent>& newTimedEvents);
    void setVictoryCondition(std::auto_ptr<TVictoryCondition> pNewVictoryCondition);
    void setLossCondition(std::auto_ptr<TLossCondition> pNewLossCondition);
    void setDisabledHeroes(const std::bitset<kNumHeroes>& newMask);
    void setDisabledArtifacts(const std::bitset<kNumArtifacts>& newMask);
    void setDisabledSpells(const std::bitset<kNumSpells>& newMask);
    void setDisabledSkills(const std::bitset<kNumSecSkills>& newMask);
    void setHeroPrototype(THeroID heroID, const THeroPrototype& newPrototype);

    TMapLayerObjectID placeObject(bool bSecondLayer, std::auto_ptr<TGameObject> pObj, const TTilePoint& loc,
                                  TTileExtent* pUpdatedExtent);
    void removeObject(bool bSecondLayer, unsigned int objID, TTileExtent* pUpdatedExtent);
    TMapLayerObjectID insertObject(bool bSecondLayer, std::auto_ptr<TGameObject> pObj, const TTilePoint& loc);
    void eraseObject(bool bSecondLayer, unsigned int objID);
    void floatObject(bool bSecondLayer, unsigned int objID, TTileExtent* pUpdatedExtent);
    void unfloatObject(bool bSecondLayer, unsigned int x, unsigned int y, TTileExtent* pUpdatedExtent);
    void removeFloatingObject(bool bSecondLayer);
    bool onTerrainTypeChanged(bool bSecondLayer, unsigned int x, unsigned int y, TTerrainType oldTerrainType,
                              TTileExtent* pUpdatedExtent);
    // The props dialogs' edits that move an object between the books: a hero
    // placeholder's hero and owner, a hero's id and owner, a town's visiting
    // hero and owner, a random dwelling's town and a quest location's quest.
    //
    // Evidence: The quest location's props dialog clears it (0x4994c6).
    void setPlaceholderHeroID(bool bSecondLayer, unsigned int objID, THeroID newHeroID);
    void clearPlaceholderHeroID(bool bSecondLayer, unsigned int objID);
    void setPlaceholderOwner(bool bSecondLayer, unsigned int objID, TPlayer newOwner);
    void setHeroID(bool bSecondLayer, unsigned int objID, THeroID newHeroID);
    void setHeroOwner(bool bSecondLayer, unsigned int objID, TPlayer newOwner);
    void setVisitingHero(const THero* pHero, bool bSecondLayer, unsigned int objID);
    void removeVisitingHero(bool bSecondLayer, unsigned int objID);
    void setTownOwner(TPlayer newOwner, bool bSecondLayer, unsigned int objID);
    void linkGeneratorToTown(const TMapObjectRef& generatorRef, const TMapObjectRef& townRef);
    void unlinkGenerator(const TMapObjectRef& generatorRef);
    void setQuest(const TMapObjectRef& questLocationRef, std::auto_ptr<TQuest> pQuest);
    void clearQuest(const TMapObjectRef& questLocationRef);
    void removeSecondLayer();
    void addSecondLayer();
    void setVersion(EGameVersion newVersion);

    void save(std::streambuf* pStreamBuf) const;
    void exportText(std::ostream* pOStream) const;
    EGameVersion getVersion() const;
    unsigned int getWidth() const;
    unsigned int getHeight() const;
    bool isTwoLayer() const;
    const TGameObject* getPObject(bool bSecondLayer, unsigned int objID) const;
    TTilePoint getObjectLoc(bool bSecondLayer, unsigned int objID) const;
    const TGameObject* getPObject(const TMapObjectRef& ref) const
    {
        return getPObject(ref.getBSecondLayer(), ref.getObjectID());
    }
    TTilePoint getObjectLoc(const TMapObjectRef& ref) const
    {
        return getObjectLoc(ref.getBSecondLayer(), ref.getObjectID());
    }
    TMapObjectRef getLinkableObjectRef(int linkID) const;
    const TLinkableObject* getPLinkableObject(int linkID) const;
    std::auto_ptr<TGameObject> createObject(const TObjectType& objType, TPlayer owner) const;
    std::auto_ptr<TGameObject> reconstructObject(std::streambuf* pStreamBuf, int version) const;
    bool canCreate(const TObjectType& objType, TPlayer player) const;
    std::set<THeroID> getAvailableHeroesInClass(THeroClass heroClass) const;
    const TLayer* getPLayer(unsigned int num) const;
    const TLayer* getPLayer(bool bSecondLayer) const { return getPLayer(bSecondLayer ? 1U : 0U); }
    const std::string& getName() const;
    const std::string& getDesc() const;
    TDifficulty getDifficulty() const;
    unsigned int getMaxHeroLevel() const;
    const TArray<TPlayerInfo, kNumPlayers>& getPlayers() const;
    const TTeamInfo& getTeamInfo() const;
    const std::vector<TRumor>& getRumors() const;
    const std::vector<TTimedEvent>& getTimedEvents() const;
    const TVictoryCondition* getPVictoryCondition() const;
    const TLossCondition* getPLossCondition() const;
    const std::bitset<kNumHeroes>& getDisabledHeroes() const;
    const std::bitset<kNumArtifacts>& getDisabledArtifacts() const;
    const std::bitset<kNumSpells>& getDisabledSpells() const;
    const std::bitset<kNumSecSkills>& getDisabledSkills() const;
    const THeroPrototype& getHeroPrototype(THeroID heroID) const;
    bool isPlayerPresent(TPlayer player) const;
    unsigned int getNumPlayableSlots() const;
    std::bitset<kNumHeroes> getHeroesOnMap() const;
    std::bitset<kNumPlayers> getAvailableHeroOwnersMask() const;
    const std::set<TMapObjectRef>& getPlayerTownRefs(TPlayer player) const;
    unsigned int getNumTownsOnMap() const;
    bool isGrailOnMap() const;
    unsigned int getNumObelisksOnMap() const;
    bool isValidPlacement(const TGameObject& obj, bool bSecondLayer, unsigned int x, unsigned int y) const;
    TPlayerInfo::TTownTypes getDefaultTownTypes(TPlayer player) const;
    const TLayer& getLayer(unsigned int num) const;
    const TLayer& getLayer(bool bSecondLayer) const;

private:
    friend class TLayer;

    TRefCountingPtr<_TImpl> _m_pImpl;
};

// Creates the map's objects: for each kind a fresh object and one read
// from a stream.
//
// Evidence: RTTI TGameMap::TObjectFactory; vtable 0x53934c, all pure but
// the destructor. VC6 lists each overload pair in reverse, so the stream
// reader takes the first slot of the pair.
class TGameMap::TObjectFactory : private TUncopyable {
public:
    virtual ~TObjectFactory() {}
    virtual std::auto_ptr<TGenericObject> createGenericObject(const TObjectType& objType) const = 0;
    virtual std::auto_ptr<TGenericObject> createGenericObject(const TObjectType& objType, TRawIStream* pIStream,
                                                              int version) const = 0;
    virtual std::auto_ptr<THeroPlaceholder> createHeroPlaceholder(const TObjectType& objType,
                                                                  TPlayer owner) const = 0;
    virtual std::auto_ptr<THeroPlaceholder> createHeroPlaceholder(const TObjectType& objType,
                                                                  TRawIStream* pIStream, int version) const = 0;
    virtual std::auto_ptr<TNonRandomHero> createNonRandomHero(const TObjectType& objType, TPlayer owner,
                                                              THeroID heroID) const = 0;
    virtual std::auto_ptr<TNonRandomHero> createNonRandomHero(const TObjectType& objType, TRawIStream* pIStream,
                                                              int version) const = 0;
    virtual std::auto_ptr<TRandomHero> createRandomHero(const TObjectType& objType, TPlayer owner) const = 0;
    virtual std::auto_ptr<TRandomHero> createRandomHero(const TObjectType& objType, TRawIStream* pIStream,
                                                        int version) const = 0;
    virtual std::auto_ptr<TPrison> createPrison(const TObjectType& objType, THeroID heroID) const = 0;
    virtual std::auto_ptr<TPrison> createPrison(const TObjectType& objType, TRawIStream* pIStream,
                                                int version) const = 0;
    virtual std::auto_ptr<TTown> createTown(const TObjectType& objType, TPlayer owner) const = 0;
    virtual std::auto_ptr<TTown> createTown(const TObjectType& objType, TRawIStream* pIStream,
                                            int version) const = 0;
    virtual std::auto_ptr<TEvent> createEvent(const TObjectType& objType) const = 0;
    virtual std::auto_ptr<TEvent> createEvent(const TObjectType& objType, TRawIStream* pIStream,
                                              int version) const = 0;
    virtual std::auto_ptr<TMonster> createMonster(const TObjectType& objType) const = 0;
    virtual std::auto_ptr<TMonster> createMonster(const TObjectType& objType, TRawIStream* pIStream,
                                                  int version) const = 0;
    virtual std::auto_ptr<TSign> createSign(const TObjectType& objType) const = 0;
    virtual std::auto_ptr<TSign> createSign(const TObjectType& objType, TRawIStream* pIStream,
                                            int version) const = 0;
    virtual std::auto_ptr<TFlaggableObject> createFlaggable(const TObjectType& objType, TPlayer owner) const = 0;
    virtual std::auto_ptr<TFlaggableObject> createFlaggable(const TObjectType& objType, TRawIStream* pIStream,
                                                            int version) const = 0;
    virtual std::auto_ptr<TMine> createMine(const TObjectType& objType, TPlayer owner) const = 0;
    virtual std::auto_ptr<TMine> createMine(const TObjectType& objType, TRawIStream* pIStream,
                                            int version) const = 0;
    virtual std::auto_ptr<TAbandonedMine> createAbandonedMine(const TObjectType& objType) const = 0;
    virtual std::auto_ptr<TAbandonedMine> createAbandonedMine(const TObjectType& objType, TRawIStream* pIStream,
                                                              int version) const = 0;
    virtual std::auto_ptr<TGarrison> createGarrison(const TObjectType& objType, TPlayer owner) const = 0;
    virtual std::auto_ptr<TGarrison> createGarrison(const TObjectType& objType, TRawIStream* pIStream,
                                                    int version) const = 0;
    virtual std::auto_ptr<TGameArtifact> createArtifact(const TObjectType& objType) const = 0;
    virtual std::auto_ptr<TGameArtifact> createArtifact(const TObjectType& objType, TRawIStream* pIStream,
                                                        int version) const = 0;
    virtual std::auto_ptr<TSpellScroll> createSpellScroll(const TObjectType& objType) const = 0;
    virtual std::auto_ptr<TSpellScroll> createSpellScroll(const TObjectType& objType, TRawIStream* pIStream,
                                                          int version) const = 0;
    virtual std::auto_ptr<TGameResource> createResource(const TObjectType& objType) const = 0;
    virtual std::auto_ptr<TGameResource> createResource(const TObjectType& objType, TRawIStream* pIStream,
                                                        int version) const = 0;
    virtual std::auto_ptr<TBlackBox> createBlackBox(const TObjectType& objType) const = 0;
    virtual std::auto_ptr<TBlackBox> createBlackBox(const TObjectType& objType, TRawIStream* pIStream,
                                                    int version) const = 0;
    virtual std::auto_ptr<TScholar> createScholar(const TObjectType& objType) const = 0;
    virtual std::auto_ptr<TScholar> createScholar(const TObjectType& objType, TRawIStream* pIStream,
                                                  int version) const = 0;
    virtual std::auto_ptr<TSeersHut> createSeersHut(const TObjectType& objType) const = 0;
    virtual std::auto_ptr<TSeersHut> createSeersHut(const TObjectType& objType, TRawIStream* pIStream,
                                                    int version) const = 0;
    virtual std::auto_ptr<THolyGrail> createHolyGrail(const TObjectType& objType) const = 0;
    virtual std::auto_ptr<THolyGrail> createHolyGrail(const TObjectType& objType, TRawIStream* pIStream,
                                                      int version) const = 0;
    virtual std::auto_ptr<TShrine> createShrine(const TObjectType& objType) const = 0;
    virtual std::auto_ptr<TShrine> createShrine(const TObjectType& objType, TRawIStream* pIStream,
                                                int version) const = 0;
    virtual std::auto_ptr<TGenerator> createGenerator(const TObjectType& objType, TPlayer owner) const = 0;
    virtual std::auto_ptr<TGenerator> createGenerator(const TObjectType& objType, TRawIStream* pIStream,
                                                      int version) const = 0;
    virtual std::auto_ptr<TRandomlyAlignedGenerator> createRandomlyAlignedGenerator(const TObjectType& objType,
                                                                                    TPlayer owner) const = 0;
    virtual std::auto_ptr<TRandomlyAlignedGenerator> createRandomlyAlignedGenerator(const TObjectType& objType,
        TRawIStream* pIStream, int version) const = 0;
    virtual std::auto_ptr<TRandomlyLeveledGenerator> createRandomlyLeveledGenerator(const TObjectType& objType,
                                                                                    TPlayer owner) const = 0;
    virtual std::auto_ptr<TRandomlyLeveledGenerator> createRandomlyLeveledGenerator(const TObjectType& objType,
        TRawIStream* pIStream, int version) const = 0;
    virtual std::auto_ptr<TRandomGenerator> createRandomGenerator(const TObjectType& objType,
                                                                  TPlayer owner) const = 0;
    virtual std::auto_ptr<TRandomGenerator> createRandomGenerator(const TObjectType& objType,
                                                                  TRawIStream* pIStream, int version) const = 0;
    virtual std::auto_ptr<TQuestGuard> createQuestGuard(const TObjectType& objType) const = 0;
    virtual std::auto_ptr<TQuestGuard> createQuestGuard(const TObjectType& objType, TRawIStream* pIStream,
                                                        int version) const = 0;
    virtual std::auto_ptr<TWitchHut> createWitchHut(const TObjectType& objType) const = 0;
    virtual std::auto_ptr<TWitchHut> createWitchHut(const TObjectType& objType, TRawIStream* pIStream,
                                                    int version) const = 0;
};

// Evidence: Loki's layer accessors: getPLayer for each layer number or
// bool, const and not, and only a const getLayer. Its writers take
// getPLayer(bool) (TMapDoc::onObjectPropertiesChanged,
// TMapView::onEditGrabObject).
inline const TGameMap::TLayer& TGameMap::getLayer(unsigned int num) const
{
    return *getPLayer(num);
}

inline const TGameMap::TLayer& TGameMap::getLayer(bool bSecondLayer) const
{
    return *getPLayer(bSecondLayer);
}

// One level of the map: its cells and the objects placed on them. The
// objects are numbered from 1 and kept in a list in placement order; a
// layer floats at most one object, taken off its cells while it moves.
class TGameMap::TLayer {
public:
    // One object's footprint record in a cell: the object and the height of
    // its placed cell there.
    //
    // Evidence: Loki mangles the constructor
    // _TObjectCellInfo(unsigned int, unsigned int).
    struct _TObjectCellInfo {
        _TObjectCellInfo(unsigned int objID, unsigned int height) : m_objID(objID), m_height(height) {}

        unsigned int m_objID;
        unsigned int m_height;
    };

    class TCell;

    // Walks a layer's placed objects in placement order.
    //
    // Evidence: Loki's iterator; the map's second-layer removal steps one out
    // of line (h3maped 0x4212bd).
    class TObjectIDIter {
    public:
        TObjectIDIter& operator++()
        {
            _m_objID = _m_pLayer->getNextObjectID(_m_objID);
            return *this;
        }
        TObjectIDIter operator++(int)
        {
            TObjectIDIter result = *this;
            ++*this;
            return result;
        }
        TMapLayerObjectID operator*() const { return _m_objID; }
        bool operator==(const TObjectIDIter& other) const
        {
            return _m_pLayer == other._m_pLayer && _m_objID == other._m_objID;
        }
        bool operator!=(const TObjectIDIter& other) const { return !(*this == other); }

    private:
        friend class TLayer;

        TObjectIDIter(const TLayer* pLayer, unsigned int objID) : _m_pLayer(pLayer), _m_objID(objID) {}

        const TLayer* _m_pLayer;
        TMapLayerObjectID _m_objID;
    };

    // The no-object id.
    //
    // Evidence: h3maped 0x535228, defined after the map's users of it, which
    // read it from memory.
    static const TMapLayerObjectID s_kInvalidObjID;

    TLayer(TSize size);
    ~TLayer();

    TCell* getPCell(unsigned int x, unsigned int y);
    TGameObject* getPObject(unsigned int objID);
    unsigned int getWidth() const;
    unsigned int getHeight() const;
    const TCell* getPCell(unsigned int x, unsigned int y) const;
    const TCell& getCell(unsigned int x, unsigned int y) const { return *getPCell(x, y); }
    VA(0x0041e82b, 0x20)  // an out-of-line copy after its first user
    const TCell& getCell(const TTilePoint& loc) const { return getCell(loc.x(), loc.y()); }
    const TGameObject* getPObject(unsigned int objID) const;
    const TGameObject& getObject(unsigned int objID) const { return *getPObject(objID); }
    TTilePoint getObjectLoc(unsigned int objID) const;
    TTileExtent getObjectExtent(unsigned int objID) const;
    TMapLayerObjectID getFloatingObjID() const;
    bool isObjectIDValid(unsigned int objID) const;
    TMapLayerObjectID getFirstObjectID() const;
    TMapLayerObjectID getLastObjectID() const;
    TMapLayerObjectID getNextObjectID(unsigned int objID) const;
    TMapLayerObjectID getPrevObjectID(unsigned int objID) const;
    TObjectIDIter objectIDBegin() const { return TObjectIDIter(this, getFirstObjectID()); }
    TObjectIDIter objectIDEnd() const { return TObjectIDIter(this, s_kInvalidObjID); }
    unsigned int getNumObjectIDsAtCell(unsigned int x, unsigned int y) const;
    unsigned int getNumObjectIDsAtCell(const TTilePoint& loc) const
    {
        return getNumObjectIDsAtCell(loc.x(), loc.y());
    }
    TMapLayerObjectID getObjectIDAtCell(unsigned int x, unsigned int y, unsigned int which) const;
    TMapLayerObjectID getObjectIDAtCell(const TTilePoint& loc, unsigned int which) const
    {
        return getObjectIDAtCell(loc.x(), loc.y(), which);
    }
    unsigned int getNumShadowIDsAtCell(unsigned int x, unsigned int y) const;
    TMapLayerObjectID getShadowIDAtCell(unsigned int x, unsigned int y, unsigned int which) const;

private:
    class _TImpl;
    friend class TGameMap;
    friend class TGameMap::_TImpl;
    friend class TCell;

    // The layer takes the object over.
    //
    // Evidence: h3maped 0x42b793 passes an auto_ptr by value; Loki's port
    // clones a const reference inside.
    TMapLayerObjectID _placeObject(std::auto_ptr<TGameObject> pObj, const TTilePoint& loc);
    // The map reader's own placement.
    //
    // Evidence: h3maped 0x41fdbe, an out-of-line copy.
    TMapLayerObjectID _placeObject(std::auto_ptr<TGameObject> pObj, unsigned int x, unsigned int y)
    {
        return _placeObject(pObj, TTilePoint(x, y));
    }
    TMapLayerObjectID _findObject(const TTilePoint& loc, bool (*pfnPredicate)(const TGameObject&)) const;
    void _removeObject(unsigned int objID);
    void _floatObject(unsigned int objID);
    void _unfloatObject(const TTilePoint& loc);

    TRefCountingPtr<_TImpl> _m_pImpl;
};

// One cell of a layer. Its types, tile numbers and flips share one word,
// low bits first; its object and shadow lists follow.
//
//     bits   0..3   terrain type       17..20  river tile
//            4..6   river type         21..25  road tile
//            7..9   road type          26, 27  terrain flipped h, v
//           10..16  terrain tile       28, 29  river flipped h, v
//                                      30, 31  road flipped h, v
//
// Evidence: The implicit destructor (h3maped 0x43971d) keeps an EH state
// around its first member destructor, which may still throw when it is
// compiled: the shadow ids' ~_TWrapper (0x42b2f3) is emitted among the
// layer's own functions, right after clear() (0x42b2cc), before any
// vector<unsigned int> destructor has a body. That is an ordinary nested
// class's placement (Loki's _TPAObjectID and _TPObjectCellInfoList); as
// one template's instances the destructor lost its frame (43.24%).
class TGameMap::TLayer::TCell {
public:
    // A new cell is plain water.
    //
    // Evidence: h3maped 0x4395c8 stores the word 8.
    TCell() : _m_terrainType(eTerrainWater), _m_riverType(eRiverNone), _m_roadType(eRoadNone), _m_tileNum(0),
              _m_riverTileNum(0), _m_roadTileNum(0), _m_bHFlipped(false), _m_bVFlipped(false),
              _m_bRiverHFlipped(false), _m_bRiverVFlipped(false), _m_bRoadHFlipped(false),
              _m_bRoadVFlipped(false) {}

    TTerrainType getTerrainType() const { return TTerrainType(_m_terrainType); }
    unsigned int getTileNum() const { return _m_tileNum; }
    unsigned int getRiverType() const { return _m_riverType; }
    unsigned int getRiverTileNum() const { return _m_riverTileNum; }
    unsigned int getRoadType() const { return _m_roadType; }
    unsigned int getRoadTileNum() const { return _m_roadTileNum; }
    bool getBHFlipped() const { return _m_bHFlipped; }
    bool getBVFlipped() const { return _m_bVFlipped; }
    bool getBRiverHFlipped() const { return _m_bRiverHFlipped; }
    bool getBRiverVFlipped() const { return _m_bRiverVFlipped; }
    bool getBRoadHFlipped() const { return _m_bRoadHFlipped; }
    bool getBRoadVFlipped() const { return _m_bRoadVFlipped; }

    void setTerrainType(TTerrainType newTerrainType) { _m_terrainType = newTerrainType; }
    void setTileNum(unsigned int newTileNum) { _m_tileNum = newTileNum; }
    void setRiverType(TRiverType newRiverType) { _m_riverType = newRiverType; }
    void setRiverTileNum(unsigned int newTileNum) { _m_riverTileNum = newTileNum; }
    void setRoadType(TRoadType newRoadType) { _m_roadType = newRoadType; }
    void setRoadTileNum(unsigned int newTileNum) { _m_roadTileNum = newTileNum; }
    void setBHFlipped(bool bFlipped) { _m_bHFlipped = bFlipped; }
    void setBVFlipped(bool bFlipped) { _m_bVFlipped = bFlipped; }
    void setBRiverHFlipped(bool bFlipped) { _m_bRiverHFlipped = bFlipped; }
    void setBRiverVFlipped(bool bFlipped) { _m_bRiverVFlipped = bFlipped; }
    void setBRoadHFlipped(bool bFlipped) { _m_bRoadHFlipped = bFlipped; }
    void setBRoadVFlipped(bool bFlipped) { _m_bRoadVFlipped = bFlipped; }

private:
    friend class TGameMap::TLayer::_TImpl;
    friend class TGameMap::_TImpl;

    // A cell's lazily created, shared and copy-on-write vectors: its objects'
    // footprint records and its shadow ids.
    //
    // Evidence: Loki names the two classes (_TPObjectCellInfoList
    // 0x0835408c.., _TPAObjectID 0x08354280..), each with its own _TWrapper,
    // construct, _split and _fail; h3maped folds their identical bodies
    // (creation 0x42b042).
    class _TPObjectCellInfoList {
    public:
        _TPObjectCellInfoList() : _m_pWrapper(NULL) {}
        _TPObjectCellInfoList(const _TPObjectCellInfoList& other) : _m_pWrapper(other._m_pWrapper)
        {
            if (_m_pWrapper != NULL)
                ++_m_pWrapper->m_refCnt;
        }
        ~_TPObjectCellInfoList()
        {
            if (_m_pWrapper != NULL && --_m_pWrapper->m_refCnt == 0)
                delete _m_pWrapper;
        }

        void construct()
        {
            _m_pWrapper = new _TWrapper;
            if (_m_pWrapper == NULL)
                _fail();
        }
        void clear()
        {
            if (--_m_pWrapper->m_refCnt == 0)
                delete _m_pWrapper;
            _m_pWrapper = NULL;
        }

        std::vector<_TObjectCellInfo>* get()
        {
            if (_m_pWrapper == NULL)
                construct();
            else if (_m_pWrapper->m_refCnt > 1)
                _split();
            return &_m_pWrapper->m_a;
        }
        std::vector<_TObjectCellInfo>& operator*() { return *get(); }
        const std::vector<_TObjectCellInfo>* get() const
        {
            return _m_pWrapper == NULL ? NULL : &_m_pWrapper->m_a;
        }
        const std::vector<_TObjectCellInfo>& operator*() const { return *get(); }

    private:
        struct _TWrapper {
            _TWrapper() : m_refCnt(1) {}
            _TWrapper(const std::vector<_TObjectCellInfo>& a) : m_refCnt(1), m_a(a) {}

            unsigned int m_refCnt;
            std::vector<_TObjectCellInfo> m_a;
        };

        void _split()
        {
            _TWrapper* pNewWrapper = new _TWrapper(_m_pWrapper->m_a);
            if (pNewWrapper == NULL)
                _fail();
            --_m_pWrapper->m_refCnt;
            _m_pWrapper = pNewWrapper;
        }
        void _fail()
        {
            throw TAllocationFailure();
        }

        _TWrapper* _m_pWrapper;
    };

    class _TPAObjectID {
    public:
        _TPAObjectID() : _m_pWrapper(NULL) {}
        _TPAObjectID(const _TPAObjectID& other) : _m_pWrapper(other._m_pWrapper)
        {
            if (_m_pWrapper != NULL)
                ++_m_pWrapper->m_refCnt;
        }
        ~_TPAObjectID()
        {
            if (_m_pWrapper != NULL && --_m_pWrapper->m_refCnt == 0)
                delete _m_pWrapper;
        }

        void construct()
        {
            _m_pWrapper = new _TWrapper;
            if (_m_pWrapper == NULL)
                _fail();
        }
        void clear()
        {
            if (--_m_pWrapper->m_refCnt == 0)
                delete _m_pWrapper;
            _m_pWrapper = NULL;
        }

        std::vector<unsigned int>* get()
        {
            if (_m_pWrapper == NULL)
                construct();
            else if (_m_pWrapper->m_refCnt > 1)
                _split();
            return &_m_pWrapper->m_a;
        }
        std::vector<unsigned int>& operator*() { return *get(); }
        const std::vector<unsigned int>* get() const
        {
            return _m_pWrapper == NULL ? NULL : &_m_pWrapper->m_a;
        }
        const std::vector<unsigned int>& operator*() const { return *get(); }

    private:
        struct _TWrapper {
            _TWrapper() : m_refCnt(1) {}
            _TWrapper(const std::vector<unsigned int>& a) : m_refCnt(1), m_a(a) {}

            unsigned int m_refCnt;
            std::vector<unsigned int> m_a;
        };

        void _split()
        {
            _TWrapper* pNewWrapper = new _TWrapper(_m_pWrapper->m_a);
            if (pNewWrapper == NULL)
                _fail();
            --_m_pWrapper->m_refCnt;
            _m_pWrapper = pNewWrapper;
        }
        void _fail()
        {
            throw TAllocationFailure();
        }

        _TWrapper* _m_pWrapper;
    };

    unsigned int _m_terrainType : 4;
    unsigned int _m_riverType : 3;
    unsigned int _m_roadType : 3;
    unsigned int _m_tileNum : 7;
    unsigned int _m_riverTileNum : 4;
    unsigned int _m_roadTileNum : 5;
    unsigned int _m_bHFlipped : 1;
    unsigned int _m_bVFlipped : 1;
    unsigned int _m_bRiverHFlipped : 1;
    unsigned int _m_bRiverVFlipped : 1;
    unsigned int _m_bRoadHFlipped : 1;
    unsigned int _m_bRoadVFlipped : 1;
    _TPObjectCellInfoList _m_paObjInfo;
    _TPAObjectID _m_paShadowID;
};

#endif  /* HOMM3_EDITOR_GAMEMAP_H */
