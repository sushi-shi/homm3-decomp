// The map validation function. TMapValidationFunc collects one line per
// problem it finds in a map. It visits the map's conditions as both
// visitors. The notes are one string, each line ending in "\r\n", with
// their count beside it. The accumulate-resource, defeat-monster and
// time-expires conditions have nothing to check. The hero text takes any
// basic hero, a placeholder too, and reads the map's hero prototypes, so
// it is a member.
#ifndef HOMM3_EDITOR_MAPVALIDATION_H
#define HOMM3_EDITOR_MAPVALIDATION_H

#include <string>

#include "fixed_ints.h"
#include "artifact_type.h"
#include "Point.h"
#include "Editor/Army.h"
#include "Editor/Player.h"
#include "Editor/VictoryCondition.h"

class TBasicHero;
class TGameMap;
class TSeersHut;
class TTown;

class TMapValidationFunc : private TVictoryCondition::TVisitor, private TLossCondition::TVisitor {
public:
    TMapValidationFunc(const TGameMap& gameMap);

    std::string operator()();

    virtual void visit(const TVCAquireArtifact& vc);
    virtual void visit(const TVCAccumulateCreature& vc);
    virtual void visit(const TVCAccumulateResource& vc);
    virtual void visit(const TVCUpgradeTown& vc);
    virtual void visit(const TVCBuildHolyGrailStruct& vc);
    virtual void visit(const TVCDefeatHero& vc);
    virtual void visit(const TVCCaptureTown& vc);
    virtual void visit(const TVCDefeatMonster& vc);
    virtual void visit(const TVCFlagAllCreatureGenerators& vc);
    virtual void visit(const TVCFlagAllMines& vc);
    virtual void visit(const TVCTransportArtifact& vc);
    virtual void visit(const TLCLoseTown& lc);
    virtual void visit(const TLCLoseHero& lc);
    virtual void visit(const TLCTimeExpires& lc);

private:
    static u32 _countCreatures(TCreatureType creatureType, const TArmy& army)
    {
        u32 count = 0;
        for (u32 i = 0; i < army.size(); ++i)
            if (army[i].getCreatureType() == creatureType)
                count += army[i].getQuantity();
        return count;
    }
    static std::string _createTownStr(const TTown& town, const TTilePoint& loc, bool bSecondLayer);
    std::string _createHeroStr(const TBasicHero& hero, const TTilePoint& loc, bool bSecondLayer) const;
    static std::string _createTeamStr(u32 teamNum);

    void _addNote(const std::string& note);
    bool _isArtifactOnMap(TArtifact whichArtifact, const TSeersHut* pExcludedHut = NULL) const;
    bool _playerMayBeHuman(TPlayer whichPlayer) const;
    void _checkForUnreachableObjects();

    const TGameMap& _m_map;
    std::string _m_notes;
    u32 _m_numNotes;
};

#endif
