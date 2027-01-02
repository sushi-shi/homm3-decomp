// The general page of the timed and town event sheets: the name, message,
// players, human and computer flags, first day and repeat interval. The
// sheet implements its parent interface, which the page tells when the
// name turns blank or not.
#ifndef HOMM3_EDITOR_EDITTIMEDEVENTGENERALPAGE_H
#define HOMM3_EDITOR_EDITTIMEDEVENTGENERALPAGE_H

#include "Platform/Utf8.h"

#include "fixed_ints.h"
#include "gameversion.h"
#include "Dialogs/Dialog.h"
#include "Editor/Player.h"
#include "Editor/resource.h"

class TTimedEvent;

// The sheet over the page, whose OK needs a name that is not blank.
class TEditTimedEventGeneralPageParentSheet {
public:
    virtual void onEnableOK() = 0;
    virtual void onDisableOK() = 0;

protected:
    ~TEditTimedEventGeneralPageParentSheet() = default;
};

class TEditTimedEventGeneralPage : public dialogs::Page {
public:
    TEditTimedEventGeneralPage(TEditTimedEventGeneralPageParentSheet* pParentSheet, const TTimedEvent& event,
                               const TPlayerMask& playersPresent, EGameVersion mapVersion);

    bool wasModified() const { return _m_bModified; }
    utf8::Text getName() const { return _m_name; }
    utf8::Text getMessage() const { return _m_message; }
    bool getBApplyToPlayer(TPlayer player) const;
    bool getBApplyToHuman() const { return _m_bApplyToHuman != 0; }
    bool getBApplyToComputer() const { return _m_bApplyToComputer != 0; }
    u32 getFirstOccurence() const { return _m_firstOccurence; }
    u32 getSubsequentInterval() const { return _m_subsequentInterval; }

    enum { IDD = IDD_EDIT_TIMED_EVENT_GENERAL };
    dialogs::Button& _m_humanCheck = get<dialogs::Button>(IDC_EVENT_HUMAN_CHECK);
    dialogs::Combo& _m_subsequentCombo = get<dialogs::Combo>(IDC_EVENT_SUBSEQUENT_COMBO);
    dialogs::Spin& _m_firstOccurenceSpin = get<dialogs::Spin>(IDC_EVENT_FIRST_OCCURENCE_SPIN);
    dialogs::Edit& _m_firstOccurenceEdit = get<dialogs::Edit>(IDC_EVENT_FIRST_OCCURENCE_EDIT);
    dialogs::Edit& _m_messageEdit = get<dialogs::Edit>(IDC_MESSAGE_EDIT);
    utf8::Text _m_name;
    utf8::Text _m_message;
    i32 _m_bApplyToComputer;
    i32 _m_bApplyToHuman;

    void onInit() override;
    void onOK() override;

protected:
    void OnChangeEventNameEdit();
    void OnKillFocusFirstOccurenceEdit();
    void OnComputerCheck();
    void OnHumanCheck();

private:
    dialogs::Button& _playerCheck(u32 player);

    TEditTimedEventGeneralPageParentSheet* _m_pParentSheet;
    const TTimedEvent& _m_event;
    TPlayerMask _m_playersPresent;
    EGameVersion _m_mapVersion;
    bool _m_bModified;
    bool _m_bBlankName;
    TPlayerMask _m_bApplyToPlayer;
    u32 _m_firstOccurence;
    u32 _m_subsequentInterval;
};

#endif
