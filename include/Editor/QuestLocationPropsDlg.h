// The properties dialog a Seer's Hut and a Quest Guard share: the quest's
// description and its edit button, the optional deadline as month, week and
// day, and the proposal, progress and completion messages on a tab each. A
// message keeps the default text of the quest until customized; OK stays
// disabled while a customized message is blank. The derived dialogs own the
// map the dialog edits and pass it to _setNewMap; seerhut.txt's column of
// the default messages is theirs too (the Seer's Hut's 1, the Quest Guard's
// 4).
#ifndef HOMM3_EDITOR_QUESTLOCATIONPROPSDLG_H
#define HOMM3_EDITOR_QUESTLOCATIONPROPSDLG_H

#include <memory>
#include "Platform/Utf8.h"

#include "fixed_ints.h"
#include "Dialogs/Dialog.h"
#include "Editor/QuestLocation.h"
#include "Editor/resource.h"

class TGameMap;
class TQuest;

class TQuestLocationPropsDlg : public dialogs::Dialog {
public:
    ~TQuestLocationPropsDlg() override = 0;

    bool wasModified() const { return _m_bModified; }

protected:
    // The object's place in the map, the dialog's number and the column of
    // the default messages.
    TQuestLocationPropsDlg(i32 id, TGameMap* pMap, bool bSecondLayer, u32 objID, i32 textColumn);

    void onInit() override;
    void onOK() override;
    // The quest is about to change to pNewQuest (none when NULL): the
    // deadline and the messages follow it.
    virtual void _onQuestChanged(const TQuest* pNewQuest);
    void OnEditQuestButton();
    void OnDeadlineCheck();
    void OnKillFocusMonthEdit();
    void OnKillFocusWeekEdit();
    void OnKillFocusDayEdit();
    void OnSelChangeMessageTab();
    void OnCustomizeMessageCheck();
    void OnChangeMessageEdit();

    const TQuestLocation* _getOldLocation() const;
    void _setNewMap(TGameMap* pNewMap);

private:
    // The deadline's month edit runs 1..99.
    enum { _s_kMaxDeadlineMonths = 99 };

    struct _TMessage {
        utf8::Text m_text;
        bool m_bCustomized;
        bool m_bBlank;
    };

    void _addBlankMessage();
    void _removeBlankMessage();
    utf8::Text _getDefaultMessage(const TQuest* pQuest, u32 message) const;

    TGameMap* _m_pMap;
    bool _m_bSecondLayer;
    u32 _m_objID;
    i32 _m_textColumn;
    bool _m_bModified;
    const TQuestLocation* _m_pOldLocation;
    TGameMap* _m_pNewMap;
    TQuestLocation* _m_pNewLocation;
    std::auto_ptr<TQuest> _m_pQuest;
    u32 _m_curMessage;
    _TMessage _m_aMessage[TQuestLocation::s_kNumMessages];
    dialogs::Edit& _m_questEdit = get<dialogs::Edit>(IDC_QUEST_EDIT);
    dialogs::Button& _m_deadlineCheck = get<dialogs::Button>(IDC_DEADLINE_CHECK);
    dialogs::Text& _m_monthStatic = get<dialogs::Text>(IDC_MONTH_STATIC);
    dialogs::Edit& _m_monthEdit = get<dialogs::Edit>(IDC_MONTH_EDIT);
    dialogs::Spin& _m_monthSpin = get<dialogs::Spin>(IDC_MONTH_SPIN);
    dialogs::Text& _m_weekStatic = get<dialogs::Text>(IDC_WEEK_STATIC);
    dialogs::Edit& _m_weekEdit = get<dialogs::Edit>(IDC_WEEK_EDIT);
    dialogs::Spin& _m_weekSpin = get<dialogs::Spin>(IDC_WEEK_SPIN);
    dialogs::Text& _m_dayStatic = get<dialogs::Text>(IDC_DAY_STATIC);
    dialogs::Edit& _m_dayEdit = get<dialogs::Edit>(IDC_DAY_EDIT);
    dialogs::Spin& _m_daySpin = get<dialogs::Spin>(IDC_DAY_SPIN);
    dialogs::TabStrip& _m_messageTab = get<dialogs::TabStrip>(IDC_MESSAGE_TAB);
    dialogs::Button& _m_customizeMessageCheck = get<dialogs::Button>(IDC_CUSTOMIZE_MESSAGE_CHECK);
    dialogs::Edit& _m_messageEdit = get<dialogs::Edit>(IDC_MESSAGE_EDIT);
    dialogs::Button& _m_okButton = get<dialogs::Button>(IDOK);
    u32 _m_numBlankMessages;
};

#endif
