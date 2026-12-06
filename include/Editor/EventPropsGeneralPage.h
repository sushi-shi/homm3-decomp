// EventPropsGeneralPage.h - the general page of the event property sheet:
// the event's message, the players it fires for and whether the computer
// triggers it and it cancels after a visit.
#ifndef HOMM3_EDITOR_EVENTPROPSGENERALPAGE_H
#define HOMM3_EDITOR_EVENTPROPSGENERALPAGE_H

#include <string>

#include "gameversion.h"
#include "Editor/Player.h"
#include "Editor/resource.h"

class TEvent;

class TEventPropsGeneralPage : public CPropertyPage {
public:
    TEventPropsGeneralPage(TEvent* pEvent, const TPlayerMask& playersPresent, EGameVersion mapVersion);
    virtual ~TEventPropsGeneralPage();

    bool wasModified() const { return _m_bModified; }
    std::string getMessage() const { return std::string(_m_message); }
    bool getBAllowPlayer(TPlayer player) const;
    bool getBAllowComputer() const { return _m_bAllowComputer != FALSE; }
    bool getBCancelAfterVisit() const { return _m_bCancelAfterVisit != FALSE; }

    enum { IDD = IDD_EVENT_PROPS_GENERAL };
    CEdit _m_messageEdit;
    BOOL _m_bAllowComputer;
    BOOL _m_bCancelAfterVisit;
    CString _m_message;

    virtual BOOL OnInitDialog();
    virtual void OnOK();

protected:
    virtual void DoDataExchange(CDataExchange* pDX);
    DECLARE_MESSAGE_MAP()

private:
    TEvent* _m_pEvent;
    TPlayerMask _m_playersPresent;
    EGameVersion _m_mapVersion;
    bool _m_bModified;
    TPlayerMask _m_bAllowPlayer;
    CButton _m_aPlayerChecks[kNumPlayers];
};

#endif
