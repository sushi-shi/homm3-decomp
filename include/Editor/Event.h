// A map event: a Pandora's Box that fires for the players it names, may or
// may not fire for the computer, and may be cancelled after one visit.
#ifndef HOMM3_EDITOR_EVENT_H
#define HOMM3_EDITOR_EVENT_H

#include <bitset>

#include "fixed_ints.h"
#include "Editor/BlackBox.h"
#include "Editor/Player.h"

class TEvent : public TBlackBox {
public:
    TEvent(const TObjectType& objType);
    TEvent(const TObjectType& objType, TRawIStream* pIStream, i32 version);

    virtual void write(TRawOStream* pOStream, i32 version) const;
    virtual bool isCustomized() const;

    void setBAllowPlayer(TPlayer player, bool bAllow);
    void setBAllowComputer(bool bAllow) { _m_bAllowComputer = bAllow; }
    void setBCancelAfterVisit(bool bCancel) { _m_bCancelAfterVisit = bCancel; }
    bool getBAllowPlayer(TPlayer player) const;
    bool getBAllowComputer() const { return _m_bAllowComputer; }
    bool getBCancelAfterVisit() const { return _m_bCancelAfterVisit; }

private:
    std::bitset<kNumPlayers> _m_bAllowPlayer;
    bool _m_bAllowComputer;
    bool _m_bCancelAfterVisit;
};

#endif
