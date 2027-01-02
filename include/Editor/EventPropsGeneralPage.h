// The general page of the event property sheet: the event's message, the
// players it fires for and whether the computer triggers it and it cancels
// after a visit.
#ifndef HOMM3_EDITOR_EVENTPROPSGENERALPAGE_H
#define HOMM3_EDITOR_EVENTPROPSGENERALPAGE_H

#include "Platform/Utf8.h"

#include "fixed_ints.h"
#include "gameversion.h"
#include "Dialogs/Dialog.h"
#include "Editor/Player.h"
#include "Editor/resource.h"

class TEvent;

class TEventPropsGeneralPage : public dialogs::Page {
public:
    TEventPropsGeneralPage(TEvent* pEvent, const TPlayerMask& playersPresent, EGameVersion mapVersion);

    bool wasModified() const { return _m_bModified; }
    utf8::Text getMessage() const { return _m_message; }
    bool getBAllowPlayer(TPlayer player) const;
    bool getBAllowComputer() const { return _m_bAllowComputer != 0; }
    bool getBCancelAfterVisit() const { return _m_bCancelAfterVisit != 0; }

    enum { IDD = IDD_EVENT_PROPS_GENERAL };
    dialogs::Edit& _m_messageEdit = get<dialogs::Edit>(IDC_MESSAGE_EDIT);
    i32 _m_bAllowComputer;
    i32 _m_bCancelAfterVisit;
    utf8::Text _m_message;

    void onInit() override;
    void onOK() override;

private:
    dialogs::Button& _playerCheck(u32 player);

    TEvent* _m_pEvent;
    TPlayerMask _m_playersPresent;
    EGameVersion _m_mapVersion;
    bool _m_bModified;
    TPlayerMask _m_bAllowPlayer;
};

#endif
