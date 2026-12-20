// The map validation function. TMapValidationFunc collects one line per
// problem it finds in a map. It visits the map's conditions as both
// visitors. The notes are one CString, each line ending in "\r\n", with
// their count beside it. The accumulate-resource, defeat-monster and
// time-expires conditions have nothing to check. The hero text takes any
// basic hero, a placeholder too, and reads the map's hero prototypes, so
// it is a member.
#ifndef HOMM3_EDITOR_MAPVALIDATION_H
#define HOMM3_EDITOR_MAPVALIDATION_H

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

    CString operator()();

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
    static unsigned int _countCreatures(TCreatureType creatureType, const TArmy& army)
    {
        unsigned int count = 0;
        for (unsigned int i = 0; i < army.size(); ++i)
            if (army[i].getCreatureType() == creatureType)
                count += army[i].getQuantity();
        return count;
    }
    static CString _createTownStr(const TTown& town, const TTilePoint& loc, bool bSecondLayer);
    CString _createHeroStr(const TBasicHero& hero, const TTilePoint& loc, bool bSecondLayer) const;
    static CString _createTeamStr(unsigned int teamNum);

    void _addNote(const CString& note);
    bool _isArtifactOnMap(TArtifact whichArtifact, const TSeersHut* pExcludedHut = NULL) const;
    bool _playerMayBeHuman(TPlayer whichPlayer) const;
    void _checkForUnreachableObjects();

    const TGameMap& _m_map;
    CString _m_notes;
    unsigned int _m_numNotes;
};

#endif
