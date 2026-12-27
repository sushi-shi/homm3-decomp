// The general page of the timed and town event sheets. The event must
// apply to the human or the computer players: clearing one check sets the
// other. Before Armageddon's Blade the message is limited to 300
// characters; before Shadow of Death the human check is disabled. Only the
// players present on the map can be checked.
#include "Editor/common.h"

#include <assert.h>
#include <stdio.h>

#include "Editor/Clamp.h"
#include "Editor/Digits.h"
#include "Editor/EditTimedEventGeneralPage.h"
#include "Editor/FormattedStdString.h"
#include "Editor/MapEditorText.h"
#include "Editor/StringUtil.h"
#include "Editor/TimedEvent.h"

namespace {
// One entry of the repeat interval combo: its text and interval.
struct TSubsequentIntervalEntryInfo {
    const char* m_pText;
    u32 m_interval;
};
}

static const i32 g_playerCheckIds[kNumPlayers] = {
    IDC_EVENT_PLAYER1_CHECK, IDC_EVENT_PLAYER2_CHECK, IDC_EVENT_PLAYER3_CHECK, IDC_EVENT_PLAYER4_CHECK,
    IDC_EVENT_PLAYER5_CHECK, IDC_EVENT_PLAYER6_CHECK, IDC_EVENT_PLAYER7_CHECK, IDC_EVENT_PLAYER8_CHECK
};

TEditTimedEventGeneralPage::TEditTimedEventGeneralPage(TEditTimedEventGeneralPageParentSheet* pParentSheet,
                                                       const TTimedEvent& event,
                                                       const TPlayerMask& playersPresent,
                                                       EGameVersion mapVersion)
    : Page(TEditTimedEventGeneralPage::IDD),
      _m_pParentSheet(pParentSheet),
      _m_event(event),
      _m_playersPresent(playersPresent),
      _m_mapVersion(mapVersion),
      _m_bModified(false),
      _m_bBlankName(false),
      _m_firstOccurence(0),
      _m_subsequentInterval(0)
{
    _m_bApplyToComputer = 0;
    _m_bApplyToHuman = 0;
    setText(kGeneralPageCaptionStr);
    bindText(IDC_EVENT_NAME_EDIT, _m_name);
    bindText(IDC_MESSAGE_EDIT, _m_message);
    bindCheck(IDC_EVENT_COMPUTER_CHECK, _m_bApplyToComputer);
    bindCheck(IDC_EVENT_HUMAN_CHECK, _m_bApplyToHuman);
    onChange(IDC_EVENT_NAME_EDIT, &TEditTimedEventGeneralPage::OnChangeEventNameEdit);
    onFocusLost(IDC_EVENT_FIRST_OCCURENCE_EDIT, &TEditTimedEventGeneralPage::OnKillFocusFirstOccurenceEdit);
    onClick(IDC_EVENT_COMPUTER_CHECK, &TEditTimedEventGeneralPage::OnComputerCheck);
    onClick(IDC_EVENT_HUMAN_CHECK, &TEditTimedEventGeneralPage::OnHumanCheck);
}

bool TEditTimedEventGeneralPage::getBApplyToPlayer(TPlayer player) const
{
    assert(isPlayerColor(player));
    return _m_bApplyToPlayer.test(player);
}

dialogs::Button& TEditTimedEventGeneralPage::_playerCheck(u32 player)
{
    return get<dialogs::Button>(g_playerCheckIds[player]);
}

// The first day shows one-based, 1 to two years of days; the event stores
// it zero-based. The repeat combo offers never, every 1 to 7 days, and
// every 14, 21 or 28 days.
void TEditTimedEventGeneralPage::onInit()
{
    control(IDC_EVENT_NAME_STATIC).setText(SEditTimedEventGeneralPageText::kEventNameStaticStr);
    control(IDC_MESSAGE_STATIC).setText(SEditTimedEventGeneralPageText::kMessageStaticStr);
    control(IDC_EVENT_ALLOWED_PLAYERS_STATIC).setText(SEditTimedEventGeneralPageText::kAllowedPlayersStaticStr);
    control(IDC_EVENT_PLAYER1_CHECK).setText(TFormattedStdString(SEditTimedEventGeneralPageText::kPlayerCheckFmtStr, 1));
    control(IDC_EVENT_PLAYER2_CHECK).setText(TFormattedStdString(SEditTimedEventGeneralPageText::kPlayerCheckFmtStr, 2));
    control(IDC_EVENT_PLAYER3_CHECK).setText(TFormattedStdString(SEditTimedEventGeneralPageText::kPlayerCheckFmtStr, 3));
    control(IDC_EVENT_PLAYER4_CHECK).setText(TFormattedStdString(SEditTimedEventGeneralPageText::kPlayerCheckFmtStr, 4));
    control(IDC_EVENT_PLAYER5_CHECK).setText(TFormattedStdString(SEditTimedEventGeneralPageText::kPlayerCheckFmtStr, 5));
    control(IDC_EVENT_PLAYER6_CHECK).setText(TFormattedStdString(SEditTimedEventGeneralPageText::kPlayerCheckFmtStr, 6));
    control(IDC_EVENT_PLAYER7_CHECK).setText(TFormattedStdString(SEditTimedEventGeneralPageText::kPlayerCheckFmtStr, 7));
    control(IDC_EVENT_PLAYER8_CHECK).setText(TFormattedStdString(SEditTimedEventGeneralPageText::kPlayerCheckFmtStr, 8));
    control(IDC_EVENT_COMPUTER_CHECK).setText(SEditTimedEventGeneralPageText::kAllowComputerCheckStr);
    control(IDC_EVENT_FIRST_OCCURENCE_STATIC).setText(SEditTimedEventGeneralPageText::kFirstOccurenceStaticStr);
    control(IDC_EVENT_SUBSEQUENT_STATIC).setText(SEditTimedEventGeneralPageText::kSubsequentOccurenceStaticStr);
    control(IDC_EVENT_HUMAN_CHECK).setText(SEditTimedEventGeneralPageText::kAllowHumanCheckStr);
    _m_bModified = false;
    _m_name = _m_event.getName();
    _m_bBlankName = _isspace(_m_name);
    _m_message = _m_event.getMessage();
    replaceAll(_m_message, "\n", "\r\n");
    u32 player;
    for (player = 0; player < kNumPlayers; player++)
        _m_bApplyToPlayer[player] = _m_event.getBApplyToPlayer(TPlayer(player));
    _m_bApplyToHuman = _m_event.getBApplyToHuman();
    _m_bApplyToComputer = _m_event.getBApplyToComputer();
    _m_firstOccurence = _m_event.getFirstOccurence();
    _m_subsequentInterval = _m_event.getSubsequentInterval();
    Page::onInit();
    if (_m_mapVersion == GAME_VERSION_ROE)
        _m_messageEdit.setLimit(TTimedEvent::s_kMaxMessageLen);
    if (_m_bBlankName)
        _m_pParentSheet->onDisableOK();
    for (player = 0; player < kNumPlayers; player++) {
        if (_m_playersPresent[player])
            _playerCheck(player).setCheck(_m_bApplyToPlayer[player]);
        else
            _playerCheck(player).enable(false);
    }
    _m_firstOccurenceEdit.setLimit(TDigits<kNumDaysPerYear * 2>::getDigits());
    _m_firstOccurenceEdit.setText(to_string(_m_firstOccurence + 1));
    _m_firstOccurenceSpin.setRange(1, kNumDaysPerYear * 2);
    const TSubsequentIntervalEntryInfo akSubsequentIntervals[] = {
        { kNeverStr, 0 },
        { kEveryDayStr, 1 },
        { kEvery2DaysStr, 2 },
        { kEvery3DaysStr, 3 },
        { kEvery4DaysStr, 4 },
        { kEvery5DaysStr, 5 },
        { kEvery6DaysStr, 6 },
        { kEvery7DaysStr, 7 },
        { kEvery14DaysStr, 14 },
        { kEvery21DaysStr, 21 },
        { kEvery28DaysStr, 28 }
    };
    for (const TSubsequentIntervalEntryInfo& entry : akSubsequentIntervals) {
        i32 index = _m_subsequentCombo.add(entry.m_pText);
        _m_subsequentCombo.setItemData(index, entry.m_interval);
    }
    i32 cbIndex = 0;
    while (_m_subsequentCombo.itemData(cbIndex) != _m_subsequentInterval)
        cbIndex++;
    _m_subsequentCombo.select(cbIndex);
    if (_m_mapVersion < GAME_VERSION_SOD)
        _m_humanCheck.enable(false);
}

// Read the controls back, the first day pulled into range, and note
// whether anything differs from the event.
void TEditTimedEventGeneralPage::onOK()
{
    Page::onOK();
    replaceAll(_m_message, "\r\n", "\n");
    u32 player;
    for (player = 0; player < kNumPlayers; player++) {
        if (_m_playersPresent[player])
            _m_bApplyToPlayer[player] = _playerCheck(player).check() != 0;
    }
    i32 day = 0;
    sscanf(_m_firstOccurenceEdit.text().c_str(), "%d", &day);
    day = ::clamp<i32>(1, day, kNumDaysPerYear * 2);
    _m_firstOccurence = day - 1;
    _m_subsequentInterval = _m_subsequentCombo.itemData(_m_subsequentCombo.selected());
    _m_bModified = _m_bModified
                   || _m_name != _m_event.getName()
                   || _m_message != _m_event.getMessage()
                   || getBApplyToHuman() != _m_event.getBApplyToHuman()
                   || getBApplyToComputer() != _m_event.getBApplyToComputer()
                   || _m_firstOccurence != _m_event.getFirstOccurence()
                   || _m_subsequentInterval != _m_event.getSubsequentInterval();
    for (player = 0; !_m_bModified && player < kNumPlayers; player++)
        _m_bModified = _m_bApplyToPlayer[player] != _m_event.getBApplyToPlayer(TPlayer(player));
}

// Tell the sheet when the name turns blank or stops being blank.
void TEditTimedEventGeneralPage::OnChangeEventNameEdit()
{
    takeValues();
    if (!_isspace(_m_name)) {
        if (_m_bBlankName) {
            _m_pParentSheet->onEnableOK();
            _m_bBlankName = false;
        }
    } else {
        if (!_m_bBlankName) {
            _m_pParentSheet->onDisableOK();
            _m_bBlankName = true;
        }
    }
}

// Leaving a day out of range writes the nearest one back, 1 for text that
// is not a number.
void TEditTimedEventGeneralPage::OnKillFocusFirstOccurenceEdit()
{
    i32 day = 0;
    sscanf(_m_firstOccurenceEdit.text().c_str(), "%d", &day);
    if (day < 1 || day > kNumDaysPerYear * 2) {
        day = ::clamp<i32>(1, day, kNumDaysPerYear * 2);
        _m_firstOccurenceEdit.setText(to_string(day));
    }
}

void TEditTimedEventGeneralPage::OnComputerCheck()
{
    takeValues();
    if (!_m_bApplyToComputer && !_m_bApplyToHuman) {
        _m_bApplyToHuman = 1;
        showValues();
    }
}

void TEditTimedEventGeneralPage::OnHumanCheck()
{
    takeValues();
    if (!_m_bApplyToComputer && !_m_bApplyToHuman) {
        _m_bApplyToComputer = 1;
        showValues();
    }
}
