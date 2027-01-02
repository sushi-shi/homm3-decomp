// The map validation function. TMapValidationFunc collects one line per
// problem it finds in a map. It visits the map's conditions as both
// visitors. The notes are one string, each line ending in "\r\n", with
// their count beside it. The accumulate-resource, defeat-monster and
// time-expires conditions have nothing to check.
#ifndef HOMM3_EDITOR_MAPVALIDATION_H
#define HOMM3_EDITOR_MAPVALIDATION_H

#include "Platform/Utf8.h"

#include "fixed_ints.h"
#include "artifact_type.h"
#include "Editor/Army.h"
#include "Editor/Player.h"
#include "Editor/VictoryCondition.h"

class TGameMap;
class TSeersHut;

class TMapValidationFunc : private TVictoryCondition::TVisitor, private TLossCondition::TVisitor {
public:
    TMapValidationFunc(const TGameMap& gameMap);

    utf8::Text operator()();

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
    static utf8::Text _createTeamStr(u32 teamNum);

    void _addNote(const utf8::Text& note);
    bool _isArtifactOnMap(TArtifact whichArtifact, const TSeersHut* pExcludedHut = NULL) const;
    bool _playerMayBeHuman(TPlayer whichPlayer) const;
    void _checkForUnreachableObjects();

    const TGameMap& _m_map;
    utf8::Text _m_notes;
    u32 _m_numNotes;
};

#endif
