// Records that the game reads, writes or sends as one block of bytes.
// Their sizes and offsets are the format of saves, archives and messages.
#include "event_record.h"
#include "font.h"
#include "game.h"
#include "hero.h"
#include "hiscore.h"
#include "lodfile.h"
#include "mapcell.h"
#include "netmsg.h"
#include "palette.h"
#include "resourcemanager_sprite_headers.h"
#include "seerhut.h"
#include "singleselectionwindow.h"
#include "same_type.h"
#include <stddef.h>
#include <type_traits>

namespace {

static_assert(sizeof(i8) == 1 && sizeof(u8) == 1);
static_assert(sizeof(i16) == 2 && sizeof(u16) == 2);
static_assert(sizeof(i32) == 4 && sizeof(u32) == 4);
static_assert(sizeof(i64) == 8 && sizeof(u64) == 8);
static_assert(static_cast<i8>(-1) < 0 && static_cast<u8>(-1) > 0);
static_assert(sizeof(intptr_t) == sizeof(void*) && sizeof(uintptr_t) == sizeof(void*));

// Numeric and borrowed text payloads have separate fields.
static_assert(sameType<decltype(message::extra), intptr_t>);
static_assert(sameType<decltype(message::text), utf8::View>);

// These records are copied as bytes. A view or owning string here would
// leave an address in a score file or a message sent to another process.
static_assert(std::is_trivially_copyable_v<highScoreManager::HighScoreRec>);
static_assert(std::is_trivially_copyable_v<SGameSetupOptions>);
static_assert(std::is_trivially_copyable_v<CNetPlayerHandlerPlayer>);
static_assert(std::is_trivially_copyable_v<CChatMsg>);
static_assert(std::is_trivially_copyable_v<THeroRecord>);
static_assert(std::is_trivially_copyable_v<CTradeRequestMsg>);
static_assert(sameType<decltype(highScoreManager::HighScoreRec::m_playerName), utf8::FixedText<40>>);
static_assert(sameType<decltype(highScoreManager::HighScoreRec::m_land), utf8::FixedText<60>>);
static_assert(sameType<decltype(SGameSetupOptions::cFilename), utf8::Field<GAME_FILENAME_SIZE>>);
static_assert(sameType<decltype(SGameSetupOptions::m_path), utf8::Field<GAME_DIRECTORY_SIZE>>);
static_assert(sameType<decltype(CNetPlayerInfo::sName), utf8::FixedText<kMaxPlayerNameLength>>);
static_assert(sameType<decltype(CChatMsg::m_sMsg), utf8::FixedText<CHAT_LINE_LIMIT>>);
static_assert(sameType<decltype(THeroRecord::m_name), THeroName>);

static_assert(sizeof(highScoreManager::HighScoreRec) == 420);
static_assert(offsetof(highScoreManager::HighScoreRec, m_score) == 404);

// Saves hold these records as they are in memory.
static_assert(sizeof(type_point) == 4 && sizeof(NewmapCell::TObjectCell) == 4);
static_assert(sizeof(type_artifact) == 8 && offsetof(type_artifact, spell) == 4);
static_assert(sizeof(TSeerData) == 12);
static_assert(sizeof(TBlackMarket) == 28 && sizeof(type_university) == 16);
static_assert(sizeof(SGameSetupOptions) == 460);
static_assert(offsetof(SGameSetupOptions, alignment) == 16);
static_assert(offsetof(SGameSetupOptions, cFilename) == 57);
static_assert(offsetof(SGameSetupOptions, startingHero) == 420);

// Every message starts with the same 20 bytes. The lobby and the trade
// window declare more messages in their own source files. Those hold these
// records or plain numbers.
static_assert(sizeof(CNetMsg) == 20 && offsetof(CNetMsg, m_subType) == 8);
static_assert(offsetof(CNetMsg, m_size) == 12);
static_assert(offsetof(CNetMsg, m_UncompressedSize) == 16);
static_assert(sizeof(CNetPlayerHandlerPlayer) == 184);

static_assert(sizeof(CAllReadyToPlayMsg) == 20 && sizeof(CReadyToPlayMsg) == 20);
static_assert(sizeof(CPlayerActiveMsg) == 20 && sizeof(CSessionLostMsg) == 20);
static_assert(sizeof(CSetAsHostMsg) == 20 && sizeof(CMapChange) == 20);
static_assert(sizeof(CChatMsg) == 532);
static_assert(sizeof(CDestroyPlayerMsg) == 24 && sizeof(CTurnUpdateMsg) == 24);
static_assert(sizeof(CPlayerDeadMsg) == 24 && sizeof(CPlayerDropMsg) == 24);
static_assert(sizeof(CPlayerDropUpdateMsg) == 24 && sizeof(CNormalWinMsg) == 24);
static_assert(sizeof(CPingMsg) == 24 && sizeof(CPingResponseMsg) == 24);
static_assert(sizeof(CGiftMsg) == 32 && sizeof(CGiftRequestMsg) == 28);
static_assert(sizeof(CHeroLevelUpdateMsg) == 60);
static_assert(sizeof(CSetVisibilityMsg) == 32 && sizeof(CResetVisibilityMsg) == 32);
static_assert(sizeof(CCombatMainMsg) == 40 && sizeof(CCombatTypeMsg) == 24);
static_assert(sizeof(CEndPlacementPhaseMsg) == 20);

static_assert(sizeof(CGameTransmitInitMsg) == 36 && sizeof(CGameTransmitMainMsg) == 28);
static_assert(sizeof(CGameTransmitEndMsg) == 40 && sizeof(CGameTransmitReqMsg) == 24);
static_assert(sizeof(CGameTransmitConfirmEndMsg) == 20 && sizeof(CGameXferAckMsg) == 20);

static_assert(sizeof(CMCBuildBoat) == 28 && sizeof(CMCClaimGarrison) == 28);
static_assert(sizeof(CMCClaimGenerator) == 28 && sizeof(CMCClaimMine) == 28);
static_assert(sizeof(CMCClaimShipYard) == 28 && sizeof(CMCClaimTown) == 28);
static_assert(sizeof(CMCDeadHero) == 28 && sizeof(CMCDeadPlayer) == 24);
static_assert(sizeof(CMCEraseObject) == 24 && sizeof(CMCHideHero) == 24);
static_assert(sizeof(CMCRecruitHero) == 32);

// The archive directory and the two sprite headers.
static_assert(sizeof(LODHeader) == 92 && offsetof(LODHeader, numEntries) == 8);
static_assert(sizeof(LODEntry) == 32 && offsetof(LODEntry, offset) == 16);
static_assert(offsetof(LODEntry, csize) == 28);
static_assert(sizeof(SpriteDefHeader) == 784 && offsetof(SpriteDefHeader, pal) == 16);
static_assert(sizeof(TRGBA) == 4);

static_assert(sizeof(font::TFontSpec) == 4128);
static_assert(offsetof(font::TFontSpec, pal) == 12);
static_assert(offsetof(font::TFontSpec, abc) == 32);
static_assert(offsetof(font::TFontSpec, Offset) == 3104);
static_assert(sizeof(SpriteDataHeader) == 16);
static_assert(sizeof(THeroRecord) == 1190 && sizeof(CTradeRequestMsg) == 2400);

}
