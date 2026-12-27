// The general page of the event property sheet. Players not on the map keep
// their checks disabled; a Restoration of Erathia map keeps 300 characters
// of the message, whose label is the black box page's.
#include "Editor/common.h"

#include "Editor/Event.h"
#include "Editor/EventPropsGeneralPage.h"
#include "Editor/FormattedStdString.h"
#include "Editor/MapEditorText.h"
#include "Editor/StringUtil.h"

// Each player's check.
static const i32 g_playerCheckIds[kNumPlayers] = {
    IDC_EVENT_PLAYER1_CHECK, IDC_EVENT_PLAYER2_CHECK, IDC_EVENT_PLAYER3_CHECK, IDC_EVENT_PLAYER4_CHECK,
    IDC_EVENT_PLAYER5_CHECK, IDC_EVENT_PLAYER6_CHECK, IDC_EVENT_PLAYER7_CHECK, IDC_EVENT_PLAYER8_CHECK
};

TEventPropsGeneralPage::TEventPropsGeneralPage(TEvent* pEvent, const TPlayerMask& playersPresent,
                                               EGameVersion mapVersion)
    : Page(TEventPropsGeneralPage::IDD),
      _m_pEvent(pEvent),
      _m_playersPresent(playersPresent),
      _m_mapVersion(mapVersion),
      _m_bModified(false),
      _m_bAllowPlayer(0)
{
    _m_bAllowComputer = 0;
    _m_bCancelAfterVisit = 0;
    setText(kGeneralPageCaptionStr);
    bindCheck(IDC_EVENT_COMPUTER_CHECK, _m_bAllowComputer);
    bindCheck(IDC_EVENT_CANCEL_CHECK, _m_bCancelAfterVisit);
    bindText(IDC_MESSAGE_EDIT, _m_message);
}

bool TEventPropsGeneralPage::getBAllowPlayer(TPlayer player) const
{
    return _m_bAllowPlayer.test(player);
}

dialogs::Button& TEventPropsGeneralPage::_playerCheck(u32 player)
{
    return get<dialogs::Button>(g_playerCheckIds[player]);
}

void TEventPropsGeneralPage::onInit()
{
    control(IDC_MESSAGE_STATIC).setText(SBlackBoxPropsGeneralPageText::kMessageStaticStr);
    control(IDC_EVENT_ALLOWED_PLAYERS_STATIC).setText(SEventPropsGeneralPageText::kAllowedPlayersStaticStr);
    control(IDC_EVENT_PLAYER1_CHECK).setText(TFormattedStdString(SEventPropsGeneralPageText::kPlayerCheckFmtStr, 1));
    control(IDC_EVENT_PLAYER2_CHECK).setText(TFormattedStdString(SEventPropsGeneralPageText::kPlayerCheckFmtStr, 2));
    control(IDC_EVENT_PLAYER3_CHECK).setText(TFormattedStdString(SEventPropsGeneralPageText::kPlayerCheckFmtStr, 3));
    control(IDC_EVENT_PLAYER4_CHECK).setText(TFormattedStdString(SEventPropsGeneralPageText::kPlayerCheckFmtStr, 4));
    control(IDC_EVENT_PLAYER5_CHECK).setText(TFormattedStdString(SEventPropsGeneralPageText::kPlayerCheckFmtStr, 5));
    control(IDC_EVENT_PLAYER6_CHECK).setText(TFormattedStdString(SEventPropsGeneralPageText::kPlayerCheckFmtStr, 6));
    control(IDC_EVENT_PLAYER7_CHECK).setText(TFormattedStdString(SEventPropsGeneralPageText::kPlayerCheckFmtStr, 7));
    control(IDC_EVENT_PLAYER8_CHECK).setText(TFormattedStdString(SEventPropsGeneralPageText::kPlayerCheckFmtStr, 8));
    control(IDC_EVENT_COMPUTER_CHECK).setText(SEventPropsGeneralPageText::kAllowComputerCheckStr);
    control(IDC_EVENT_CANCEL_CHECK).setText(SEventPropsGeneralPageText::kCancelCheckStr);
    _m_bModified = false;
    _m_message = _m_pEvent->getMessage();
    replaceAll(_m_message, "\n", "\r\n");
    _m_bAllowComputer = _m_pEvent->getBAllowComputer();
    _m_bCancelAfterVisit = _m_pEvent->getBCancelAfterVisit();
    u32 player;
    for (player = 0; player < kNumPlayers; player++)
        _m_bAllowPlayer[player] = _m_pEvent->getBAllowPlayer(TPlayer(player));
    Page::onInit();
    if (_m_mapVersion == GAME_VERSION_ROE)
        _m_messageEdit.setLimit(TTreasure::s_kMaxMessageLen);
    for (player = 0; player < kNumPlayers; player++) {
        if (_m_playersPresent[player])
            _playerCheck(player).setCheck(_m_bAllowPlayer[player]);
        else
            _playerCheck(player).enable(false);
    }
}

void TEventPropsGeneralPage::onOK()
{
    Page::onOK();
    replaceAll(_m_message, "\r\n", "\n");
    u32 player;
    for (player = 0; player < kNumPlayers; player++) {
        if (_m_playersPresent[player])
            _m_bAllowPlayer.set(player, _playerCheck(player).check() != 0);
    }
    _m_bModified = _m_bModified || _m_message != _m_pEvent->getMessage()
                   || getBAllowComputer() != _m_pEvent->getBAllowComputer()
                   || getBCancelAfterVisit() != _m_pEvent->getBCancelAfterVisit();
    for (player = 0; !_m_bModified && player < kNumPlayers; player++)
        _m_bModified = _m_bAllowPlayer[player] != _m_pEvent->getBAllowPlayer(TPlayer(player));
}
