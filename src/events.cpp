#include "text.h"
#include "va.h"
#include "includes.h"

#include <algorithm>
#include <stdio.h>
#include <string.h>

#include "events.h"

#include "advmgr.h"
#include "advmgr_objects.h"
#include "cmbtmgr.h"
#include "command.h"
#include "creature_bank.h"
#include "creaturetype.h"
#include "cursor.h"
#include "exec.h"
#include "game.h"
#include "global.h"
#include "hillfortwindow.h"
#include "kb.h"
#include "kbwin.h"
#include "misc.h"
#include "mousemgr.h"
#include "philai.h"
#include "recruit.h"
#include "remote.h"
#include "remotedlg.h"
#include "resourcemanager.h"
#include "sacrifice_window.h"
#include "soundmgr.h"
#include "swapmgr.h"
#include "terrain.h"
#include "textresource.h"
#include "townmgr.h"
#include "tradpost.h"
#include "university_window.h"
#include "winmgr.h"

#if 0  // @carcass

// E:\gamedcs\events.cpp:300
// RETAIL_LOCATED(0x0049e170, 0x16E)  // anchor-global, dc 0x90348
void advManager::EraseAndFizzle(NewmapCell* eventCell, type_point point, int fizzleSound)
{
    // @stub
}

// E:\gamedcs\events.cpp:317
// RETAIL_LOCATED(0x0049e2e0, 0x38B)  // located @stub (promoted to active VA), dc 0x903b4
void advManager::DoEventShipyard(NewmapCell* cell, type_point point, unsigned char human_player)
{
    // @stub
}

// E:\gamedcs\events.cpp:516
// RETAIL_LOCATED(0x0049ea40, 0x304)  // located @stub (promoted to active VA), dc 0x908dc
void advManager::FightForArtifact(hero* current_hero, NewmapCell* cell, type_point point, unsigned char human_player)
{
    // @stub
}

// E:\gamedcs\events.cpp:570
// RETAIL_LOCATED(0x0049ed50, 0x2E8)  // located @stub (promoted to active VA), dc 0x90ad8
void advManager::PayForArtifact(hero* current_hero, NewmapCell* cell, type_point point, const char* dialog_text, short gold_cost, short resource_cost, unsigned char human_player)
{
    // @stub
}

// E:\gamedcs\events.cpp:647
// RETAIL_LOCATED(0x0049f040, 0x23)  // anchor-global, dc 0x90d10
TreasureData* advManager::get_treasure_data(NewmapCell* cell)
{
    // @stub
}

// E:\gamedcs\events.cpp:656
// RETAIL_LOCATED(0x0049f070, 0x765)  // located @stub (promoted to active VA), dc 0x90d34
void advManager::DoCustomArtifact(hero* current_hero, NewmapCell* cell, type_point point, unsigned char human_player)
{
    // @stub
}

// E:\gamedcs\events.cpp:760
// RETAIL_LOCATED(0x0049f7e0, 0x2A4)  // located @stub (promoted to active VA), dc 0x91104
void advManager::DoEventArtifact(hero* current_hero, NewmapCell* cell, type_point point, unsigned char human_player)
{
    // @stub
}

// E:\gamedcs\events.cpp:852
// RETAIL_LOCATED(0x0049fa90, 0x106B)  // located @stub (promoted to active VA), dc 0x9138c
unsigned char advManager::GiveBlackBoxReward(const char* text, hero* current_hero, NewmapCell* cell, type_point point, unsigned char human_player, BlackBoxData* BlackBox)
{
    // @stub
}

// E:\gamedcs\events.cpp:1114
// RETAIL_LOCATED(0x004a0c20, 0x23)  // anchor-global, dc 0x91bfc
BlackBoxData* advManager::get_black_box(const ExtraInfoUnion* cell)
{
    // @stub
}

// E:\gamedcs\events.cpp:1456
// RETAIL_LOCATED(0x004a15a0, 0x301)  // located @stub (promoted to active VA), dc 0x925fc
void advManager::DoEventCreatureBank(hero* current_hero, NewmapCell* cell, type_point point, unsigned char human_player)
{
    // @stub
}

// E:\gamedcs\events.cpp:1505
// RETAIL_LOCATED(0x004a18b0, 0x79A)  // located @stub (promoted to active VA), dc 0x92814
void advManager::DoEventCreatureGenerator(hero* current_hero, NewmapCell* cell, type_point point, unsigned char human_player)
{
    // @stub
}

// E:\gamedcs\events.cpp:2029
// LOCATED 2026-08-14 from the monolith pair, which calls it as their only
// unaccounted events.obj callee: 0x4a2800 sits in the event_record..exec
// bracket that owns this compiland, ends `ret 0x10` against these four
// parameters, is 319 B against the DC's 346 (0.92 in the SH4->x86 band),
// and takes (hero*, NewmapCell*, packed point, human_player) in exactly
// this order. See the declarator note in advmgr.h.
// RETAIL_LOCATED(0x004a2800, 0x13F)  // anchor-caller, dc 0x939bc
void advManager::do_event_hero(hero* current_hero, NewmapCell* cell, type_point point, unsigned char human_player)
{
    // @stub
}

// E:\gamedcs\events.cpp:2101
// E:\gamedcs\events.cpp:2515
// RETAIL_LOCATED(0x004a3eb0, 0x376)  // located @stub (promoted to active VA), dc 0x94760
void advManager::DoEventPrison(hero* current_hero, NewmapCell* cell, type_point point, unsigned char human_player)
{
    // @stub
}

// E:\gamedcs\events.cpp:2746
// RETAIL_LOCATED(0x004a4780, 0x45D)  // located @stub (promoted to active VA), dc 0x94ea4
void advManager::DoCustomResource(NewmapCell* cell, hero* current_hero, type_point point, unsigned char human_player)
{
    // @stub
}

// E:\gamedcs\events.cpp:3039
// RETAIL_LOCATED(0x004a5610, 0x346)  // located @stub (promoted to active VA), dc 0x957fc
void advManager::DoEventShrine(hero* current_hero, NewmapCell* cell, const char* prompt, GlobalInfoFlags type, unsigned char human_player)
{
    // @stub
}

// E:\gamedcs\events.cpp:3133
// RETAIL_LOCATED(0x004a5a80, 0x41E)  // located @stub (promoted to active VA), dc 0x95b54
void advManager::DoCustomSpellScroll(hero* current_hero, NewmapCell* cell, type_point point, unsigned char human_player)
{
    // @stub
}

// E:\gamedcs\events.cpp:3377
// RETAIL_LOCATED(0x004a6440, 0xD8)  // located @stub (promoted to active VA), dc 0x962dc
void advManager::DoTreasureDialog(hero* current_hero, int amount, unsigned char human_player)
{
    // @stub
}

// E:\gamedcs\events.cpp:3579
// RETAIL_LOCATED(0x004a6b30, 0x12A)  // located @stub (promoted to active VA), dc 0x96994
void advManager::monsters_give_reward(hero* current_hero, NewmapCell* cell, unsigned char human_player)
{
    // @stub
}

// LOCATED 2026-08-14 by their caller. advManager::DoWanderingMonsterResult
// (0x4a7740, reconstructed and exact below) calls exactly four handlers,
// and every discriminator lines up at once:
//   * ORDER - the DC roster runs fight < flee < join < sell_out and the
//     four retail rows run 0x4a6c60 < 0x4a6df0 < 0x4a7000 < 0x4a7250,
//     inside the same bracket that already carries get_like_modifier,
//     get_force_modifier and DoWanderingMonsterResult in DC order.
//   * ARITY - the DC decorations give fight and flee four arguments and
//     void, join and sell_out five and bool; retail's two `ret 0x10` void
//     rows and two `ret 0x14` rows returning AL agree exactly, and the
//     fifth argument at both of the latter is the `sete`-materialised
//     want_to_fight byte.
//   * ROLE - the caller reaches 0x4a6c60 when the disposition BEATS the
//     mood total (fight), 0x4a7000 on the most favourable band (join),
//     0x4a7250 on the band above it (sell out), and 0x4a6df0 only when
//     the stack neither wants to fight nor carries the never-flee bit
//     (flee).
// ALL FOUR are now reconstructed and claimed below, which confirms the
// four-way pairing from the other side: each body's own text rows, its
// own dialog reply and its own philai callee are what the location
// predicted, and the four carcass stubs here are superseded.

// E:\gamedcs\events.cpp:3627
// RETAIL_LOCATED(0x004a6c60, 0x188)  // caller-arity + role, dc 0x96b14
void advManager::monsters_fight(hero* current_hero, NewmapCell* cell, type_point point, unsigned char human_player)
{
    // @stub
}

// E:\gamedcs\events.cpp:3655
// RETAIL_LOCATED(0x004a6df0, 0x20B)  // caller-arity + role, dc 0x96c18
void advManager::monsters_flee(hero* current_hero, NewmapCell* cell, type_point point, unsigned char human_player)
{
    // @stub
}

// E:\gamedcs\events.cpp:3698
// RETAIL_LOCATED(0x004a7000, 0x248)  // caller-arity + role, dc 0x96d54
unsigned char advManager::monsters_join(hero* current_hero, NewmapCell* cell, type_point point, unsigned char want_to_fight, unsigned char human_player)
{
    // @stub
}

// E:\gamedcs\events.cpp:3738
// RETAIL_LOCATED(0x004a7250, 0x36F)  // caller-arity + role, dc 0x96eec
unsigned char advManager::monsters_sell_out(hero* current_hero, NewmapCell* cell, type_point point, unsigned char want_to_fight, unsigned char human_player)
{
    // @stub
}

// E:\gamedcs\events.cpp:3805
int advManager::get_like_modifier(hero* current_hero, TCreatureType creature)
{
    // @stub
}

// E:\gamedcs\events.cpp:3868
// RETAIL_LOCATED(0x004a7740, 0x27E)  // linkorder, dc 0x97364
void advManager::DoWanderingMonsterResult(NewmapCell* cell, hero* current_hero, type_point point, unsigned char human_player)
{
    // @stub
}

// E:\gamedcs\events.cpp:3948
// RETAIL_LOCATED(0x004a79c0, 0x79)  // linkorder, dc 0x975a0
void advManager::DoEventWanderingMonster(NewmapCell* cell, hero* current_hero, type_point point, unsigned char human_player)
{
    // @stub
}

// E:\gamedcs\events.cpp:3970
// RETAIL_LOCATED(0x004a7a40, 0x1EA)  // linkorder, dc 0x97628
void advManager::DoEventWarSchool(hero* current_hero, NewmapCell* cell, unsigned char human_player)
{
    // @stub
}

// E:\gamedcs\events.cpp:4039
// RETAIL_LOCATED(0x004a7c30, 0x1A1)  // linkorder, dc 0x9784c
void advManager::do_event_warrior_tomb(hero* current_hero, NewmapCell* cell, unsigned char human_player)
{
    // @stub
}

// E:\gamedcs\events.cpp:4090
// RETAIL_LOCATED(0x004a7de0, 0xB1)  // linkorder, dc 0x97a9c
void advManager::do_event_water_wheel(hero* current_hero, NewmapCell* cell, unsigned char human_player)
{
    // @stub
}

// E:\gamedcs\events.cpp:4116
// RETAIL_LOCATED(0x004a7ea0, 0x111)  // linkorder, dc 0x97b7c
void advManager::do_event_watering_hole(hero* current_hero, NewmapCell* cell, unsigned char human_player)
{
    // @stub
}

// E:\gamedcs\events.cpp:4144
// RETAIL_LOCATED(0x004a7fc0, 0xBD)  // linkorder, dc 0x97cac
void advManager::do_event_windmill(hero* current_hero, NewmapCell* cell, unsigned char human_player)
{
    // @stub
}

// E:\gamedcs\events.cpp:4170
// RETAIL_LOCATED(0x004a8080, 0x1A5)  // linkorder, dc 0x97dc8
void advManager::do_event_witch_hut(hero* current_hero, NewmapCell* cell, unsigned char human_player)
{
    // @stub
}

// E:\gamedcs\events.cpp:4207
// RETAIL_LOCATED(0x004a8230, 0x154)  // linkorder, dc 0x97fa4
void advManager::do_event_lith_one_way(hero* current_hero, NewmapCell* cell, unsigned char human_player)
{
    // @stub
}

// E:\gamedcs\events.cpp:4244
// RETAIL_LOCATED(0x004a8390, 0x155)  // linkorder, dc 0x980e8
void advManager::do_event_lith_two_way(hero* current_hero, NewmapCell* cell, unsigned char human_player)
{
    // @stub
}

// E:\gamedcs\events.cpp:4282
// RESOLVED 2026-08-14 - THIS ROW IS NOT do_event_whirlpool.
// 0x4a84f0 is advManager::DispatchEvent; the body settles it outright:
//   * it opens `MobilizeCurrHero(1, 0, 0)` and then switches on
//     `cell->type` (the +0x1e dword) through a 214-entry byte index at
//     0x4aa95c into a jump table at 0x4aa7e4, biased by 2 - an object
//     dispatcher, which a whirlpool handler is not;
//   * it takes FOUR stack arguments in the Dreamcast's own order -
//     current_hero at +8, cell at +0xc, point at +0x10, human_player at
//     +0x14 - where do_event_whirlpool has three;
//   * it is EH-framed with a 0x3c8-byte frame, which is what DC's
//     DispatchEvent locals (three windows, three `msg` records, an
//     armyGroup) need and a 96-byte leaf does not;
//   * one of its arms inlines game::SetInfoFlag with the same
//     `[pos + gpGame + 0x1f879]` teamInfo scan the watering hole does;
//   * the size screen agrees: DC 6256 B -> retail 9538 B is 1.53x,
//     inside the SH4->x86 band.
// do_event_whirlpool (dc 0x981ec, 96 B) therefore has NO retail body: it
// is a static-shaped helper whose sole DC caller is DispatchEvent, i.e.
// the /Ob2 single-call-site shape, and it was inlined here.
// Left unclaimed only because the row is DispatchEvent-sized work.

// TABLES DECODED 2026-08-14, straight off the hash-verified image, and
// they PROVE the whirlpool claim above from the other side. The byte
// index at 0x4aa95c is 214 entries covering cell->type 0x02..0xd7; its
// values reach a 94-entry jump table at 0x4aa7e4 whose last arm
// (0x4aa7ce, 612 B) is the default 121 of those types share. Arm 0x6f -
// the whirlpool - is 89 bytes at 0x4a95a5 and calls 0x4acaa0,
// game::get_random_whirlpool (0x4cde20), StopCursor (0x47f7d0) and
// TeleportTo (0x41d930): a whole handler in line, with no call to any
// 96-byte leaf.

// FIFTY-SIX arms are a single call to one handler, which is what makes
// this body tractable in pieces - `type -> handler`, and every one of
// these targets is an events.obj-band row this file already carries or
// still owes:
//   0x3->49e670  0x4->49e7d0  0x5->49f7e0  0x6->4a0c50  0x8->4a1010
//   0xc->4a1120  0xf->4a14b0  0x10->4a15a0  0x11,0x14->4a18b0
//   0x16->4a5480  0x17->4a2050  0x19->4a2140  0x1d->4a2230
//   0x1e->4a2480  0x1f->4a25f0  0x20->4a2710  0x22->4a2800
//   0x26->4a12f0  0x27->4a31a0  0x29->4a3280  0x2b->4a8230
//   0x2d->4a8390  0x2f->4a33e0  0x30->4a3590  0x31->4a3730
//   0x33->4a38b0  0x35->4a39a0  0x37->4a3bc0  0x38->4a3ca0
//   0x3d->4a3dc0  0x3e->4a3eb0  0x3f->4a4230  0x40->4a44c0
//   0x4e->4a4600  0x4f->4a4be0  0x51->4a4dc0  0x52->4a5030
//   0x53->573670  0x56->4a52a0  0x5c->4a5980  0x5d->4a5ea0
//   0x5e->4a60a0  0x60->4a6200  0x63->5ea0c0  0x64->4a6330
//   0x65->4a6520  0x66->4a6710  0x69->4a69b0  0x6b->4a7a40
//   0x6c->4a7c30  0x6d->4a7de0  0x6e->4a7ea0  0x70->4a7fc0
//   0x71->4a8080  0xd5->5e9e60  0xd7->572b60
// Four of those are already exact in this file and they FIX the object
// ids outright: 0x22 is do_event_hero, 0x2b/0x2d the one-way and two-way
// liths, 0x6b DoEventWarSchool, 0x6c the warrior's tomb, 0x6d the water
// wheel, 0x6e the watering hole, 0x70 the windmill and 0x71 the witch
// hut - i.e. the tail of the alphabetical run advevent.txt indexes 158
// upward, in the same order.

// The remaining 37 arms carry inlined work. The ones worth naming ahead
// of a reconstruction attempt: 0x21 is the garrison (HasCreatures ->
// DoCombat -> game::ClaimGarrison), 0x23 the hill fort (THillFortWindow
// built, DoModal'd and destroyed in line), 0x36 the wandering stack
// (CompleteDraw/UpdateScreen then DoWanderingMonsterResult), 0x39 the
// obelisk (ViewPuzzle + ComputeUALoc), 0x2a a mine (game::ClaimMine),
// 0x5f the tavern (DoMapTavern), 0x62 a town (TownEvent), 0x67 the
// subterranean gate (game::get_underground_gate_exit, SetVisibility,
// do_event_hero, TeleportTo), 0x68 the university - which builds the
// window whose destructor is 0x4aaa40, the row the note below covers,
// and reaches ~CAdvPopup at 0x41b120 through it - and 0x6a the creature
// dwelling (recruitUnit constructed and run through executive::DoDialog).
// E:\gamedcs\events.cpp:4302
// MISATTRIBUTION 2026-08-14, RESOLVED - DO NOT RECONSTRUCT DispatchEvent
// AGAINST THIS ROW; see 0x4a84f0 above for where DispatchEvent really is.
// 0x4aaa40 is type_university_window::~type_university_window (dc
// 0x9ce08). The body is a
// destructor and nothing else: it takes no arguments, frees the two
// Dinkumware vectors at this+0xec and this+0xdc IN REVERSE DECLARATION
// ORDER through operator delete, zeroes all six pointers, and tail-calls
// 0x41b120 with the same `this` - and 0x41b120 stores ??_7CAdvPopup@@6B@
// and chains to ~heroWindow, so it is ~CAdvPopup. The Dreamcast has
// exactly one events.obj class that derives from CAdvPopup AND carries
// exactly two std::vector members: type_university_window, whose
// selection_widgets/purchase_widgets sit 12 apart under STLport and 16
// apart here - which is precisely 0xec - 0xdc. (type_sacrifice_window,
// the other CAdvPopup child in this obj, has eight.)
// Assigning the destructor to this address is ordinary locate work;
// it is left for a lane that models the window layout.
// RETAIL_LOCATED(0x004aaa40, 0x5C)  // body: 2-vector dtor + ~CAdvPopup, dc 0x9ce08
void advManager::DispatchEvent(hero* current_hero, NewmapCell* cell, type_point point, bool human_player)
{
    // @stub
}

// E:\gamedcs\events.cpp:5146
// RETAIL_LOCATED(0x004aaaa0, 0x110)  // linkorder, dc 0x99abc
void advManager::DoEvent(NewmapCell* eventCell, type_point point)
{
    // @stub
}

// E:\gamedcs\events.cpp:5179
// RETAIL_LOCATED(0x004aabb0, 0x239)  // anchor-global, dc 0x99bac
void advManager::EraseObj(NewmapCell* thisCell, type_point point, bool record)
{
    // @stub
}

// E:\gamedcs\events.cpp:5240
// RETAIL_LOCATED(0x004aadf0, 0x1DC)  // linkorder, dc 0x99d98
void advManager::HeroSwap(hero* leftHero, hero* rightHero)
{
    // @stub
}

// E:\gamedcs\events.cpp:5264
// RETAIL_LOCATED(0x004aafd0, 0x431)  // linkorder, dc 0x99eb0
void advManager::TownEvent(NewmapCell* cell, type_point point, unsigned char human_player)
{
    // @stub
}

// E:\gamedcs\events.cpp:5390
// RETAIL_LOCATED(0x004ab410, 0x632)  // anchor-bracket, dc 0x9a288
void advManager::EventSound(int eventID, int extraInfo)
{
    // @stub
}

// E:\gamedcs\events.cpp:5590
// RETAIL_LOCATED(0x004aba50, 0x361)  // located @stub (promoted to active VA), dc 0x9a5b0
void advManager::GeneratorEvent(hero* who, NewmapCell* eventCell, type_point point)
{
    // @stub
}

// E:\gamedcs\events.cpp:5661
// RETAIL_LOCATED(0x004abdc0, 0x6D0)  // located @stub (promoted to active VA), dc 0x9a898
int advManager::CreatureBankEvent(hero* who, NewmapCell* cell, char* cText, type_point point, unsigned char human_player)
{
    // @stub
}

// E:\gamedcs\events.cpp:5805
// RETAIL_LOCATED(0x004ac490, 0xEE)  // located @stub (promoted to active VA), dc 0x9adcc
void advManager::do_event_undead_lair(hero* current_hero, NewmapCell* cell, const char* question_text, const char* empty_text, const char* reward_text, unsigned long visited_flag, type_point point)
{
    // @stub
}

// E:\gamedcs\events.cpp:5851
// RETAIL_LOCATED(0x004ac580, 0x3A7)  // located @stub (promoted to active VA), dc 0x9af34
int advManager::CombatMonsterEvent(hero* who, TCreatureType monType, int* numMons, NewmapCell* eventCell, type_point point, TCreatureType monType2, int numMons2, int numGroups2, TCreatureType monType3, int numMons3, int numGroups3)
{
    // @stub
}

// E:\gamedcs\events.cpp:6007
// LOCATED 2026-08-07 from ai_combat: adjust_army's dc callgraph lists
// exactly one non-STL callee besides armyGroup::Dismiss - HeroLoses -
// and retail's adjust_army (0x4248c5) calls 0x4ac930 with ecx =
// gpAdvManager (0x699268) and (hero, 0). The body deallocates the hero
// and switches on the second argument's 0/1 to pick the
// "pickup%02d.82M" vanish sample, which is what `int vanish_sound`
// names. Sits inside events.obj's link bracket [0x4ab410..0x4acbb0].
// RETAIL_LOCATED(0x004ac930, 0x163)  // anchor-callee, dc 0x9b3b4
void advManager::HeroLoses(hero* who, int vanish_sound)
{
    // @stub
}

// E:\gamedcs\events.cpp:6030
// RETAIL_LOCATED(0x004acaa0, 0x106)  // located @stub (promoted to active VA), dc 0x9b448
void advManager::DoWhirlpool(hero* who)
{
    // @stub
}

// E:\gamedcs\events.cpp:6076
// RETAIL_LOCATED(0x004acbb0, 0xE4)  // anchor-global, dc 0x9b564
void advManager::FizzleCenter(int whichSound)
{
    // @stub
}

// E:\gamedcs\events.cpp:6118
// RETAIL_LOCATED(0x004acca0, 0xC3)  // located @stub (promoted to active VA), dc 0x9b670
void advManager::DoAIEvent(NewmapCell* cell, hero* current_hero, type_point point)
{
    // @stub
}

// E:\gamedcs\events.cpp:6149
// RETAIL_LOCATED(0x004acd70, 0x365)  // located @stub (promoted to active VA), dc 0x9b788
int advManager::DoNetCombat(CCombatInitMsg* pCombatInitMsg)
{
    // @stub
}

// E:\gamedcs\events.cpp:6283
// RETAIL_LOCATED(0x004ad470, 0x1531)  // located @stub (promoted to active VA), dc 0x9b970
int advManager::DoCombat(type_point point, hero* leftHero, armyGroup* leftArmyGroup, long iRightPlayer, town* rightTown, hero* rightHero, armyGroup* rightArmyGroup, int iSeed, bool bFinishHeroes, bool alternate_layout)
{
    // @stub
}

// E:\gamedcs\events.cpp:6725
// RETAIL_LOCATED(0x004aeb50, 0x390)  // located @stub (promoted to active VA), dc 0x9c35c
void advManager::SendHeroTownData(type_point point, hero* leftHero, armyGroup* leftArmyGroup, long right_player, town* rightTown, hero* rightHero, armyGroup* rightArmyGroup, int iSeed, int toWhoNetPos, int iWinner, unsigned char bRetreatWin, unsigned char bCombatSurrender)
{
    // @stub
}

// E:\gamedcs\events.cpp:6781
// RETAIL_LOCATED(0x004aeee0, 0x3DF)  // located @stub (promoted to active VA), dc 0x9c554
void advManager::ReceiveHeroTownData(CCombatInitMsg* pCombatInitMsg, int* iFromWho, type_point* point, hero** leftHero, armyGroup** leftArmyGroup, int* right_player, town** rightTown, hero** rightHero, armyGroup** rightArmyGroup, int* iSeed, signed char* iWinner, unsigned char* bRetreatWin, unsigned char* bCombatSurrender)
{
    // @stub
}

// E:\gamedcs\events.cpp:5140
// RETAIL_LOCATED(0x004aaa40, 0x5C)  // located @stub (promoted to active VA), dc 0x9ce08
void type_university_window::~type_university_window()
{
    // @stub
}

#endif  // @carcass

// The three adventure text resources events.obj loads at startup, in
// retail .bss order. Names are the Dreamcast's own loader names carried
// onto the cells each loader stores into; PROVISIONAL as spellings, but
// the identity is byte-proven - 0x49e0e0 stores the ResourceManager
// return for "advevent.txt" (0x677710) into 0x696a18 and every one of
// the 194 references to that cell is inside events.obj's link bracket.
// Dreamcast publishes all five as external globals of events.obj:
// AdventureEventText, RandomSignText, gArtifactEvent, ArtifactEventText and
// cRandomSignText (`?cRandomSignText@@3PAPBDA`).
DATA(0x00696a18) TTextResource* g_adventureEventText;
DATA(0x00696a1c) TTextResource* g_randomSignTextResource;
DATA(0x00696a2c) const char* g_artifactEventText[kNumArtifacts];
DATA(0x00696c70) TTextResource* g_artifactEventTextResource;
DATA(0x00696c74) const char* g_randomSignText[25];

VA(0x0049e0e0, 0x15)
DC_ADDRESS(0x09028c, 0x24)
MAC_ADDRESS(0x0a9368, 0x48)
bool InitializeAdventureEventText()
{
    g_adventureEventText = ResourceManager::GetText(
        DATA_COMPGEN(0x00677710, advEventTextName, "advevent.txt"));
    if (!g_adventureEventText)
        return false;
    return true;
}

VA(0x0049e100, 0x33)
DC_ADDRESS(0x0902b0, 0x4a)
MAC_ADDRESS(0x0a93b0, 0xa0)
bool InitializeArtifactEventText()
{
    g_artifactEventTextResource = ResourceManager::GetText(
        DATA_COMPGEN(0x00677720, artEventTextName, "artevent.txt"));
    if (!g_artifactEventTextResource)
        return false;
    for (int i = 0; i < kNumArtifacts; i++)
        g_artifactEventText[i] = g_artifactEventTextResource->GetText(i);
    return true;
}

VA(0x0049e140, 0x30)
DC_ADDRESS(0x0902fc, 0x4a)
MAC_ADDRESS(0x0a9450, 0xa0)
bool InitializeRandomSignText()
{
    g_randomSignTextResource = ResourceManager::GetText(
        DATA_COMPGEN(0x00677730, randomSignTextName, "randsign.txt"));
    if (!g_randomSignTextResource)
        return false;
    for (int i = 0; i < 25; i++)
        g_randomSignText[i] = g_randomSignTextResource->GetText(i);
    return true;
}

// FizzleCenter is inlined here, as in HeroLoses.
VA(0x0049e170, 0x16E)
DC_ADDRESS(0x090348, 0x6a)
MAC_ADDRESS(0x0a94f0, 0x90)
void advManager::EraseAndFizzle(NewmapCell* eventCell, type_point point,
                                int fizzleSound)
{
    unsigned char savedFlag = ColorCyclingEnabled;
    ColorCyclingEnabled = 0;
    unsigned char savedPause = animCtrPaused;
    animCtrPaused = 1;

    CompleteDraw(false);
    UpdateScreen(0, 0);
    EraseObj(eventCell, point, true);
    FizzleCenter(fizzleSound);

    animCtrPaused = savedPause;
    ColorCyclingEnabled = savedFlag;
}

// E:\gamedcs\events.cpp:317.
// DC 320 reads the signed shipyard owner byte directly, and 330 reads
// the unsigned boat-coordinate bytes for type_point's constructor.
// Mac 0xa95b8..0xa95c0 and 0xa961c..0xa9648 retain those field accesses.
// The only DC local is boat_point; the ShipyardInfo fields are read directly.
// CreateBoat takes its level from the point parameter.
VA(0x0049e2e0, 0x38B)
DC_ADDRESS(0x0903b4, 0x2a4)
MAC_ADDRESS(0x0a9580, 0x400)  // dc-bracket forced, ret 0xc=p4
void advManager::DoEventShipyard(NewmapCell* cell, type_point point, unsigned char human_player)
{
    MobilizeCurrHero(0, false, true);

    if (!gpGame->OnSameTeam(cell->m_shipyardInfo.owner, g_netLocalGamePos))
        gpGame->ClaimShipyard(point, g_netLocalGamePos);

    if (!human_player)
        return;

    type_point boatPoint(
        cell->m_shipyardInfo.boatX,
        cell->m_shipyardInfo.boatY,
        static_cast<short>(point.z));

    const int noBoatPosition = 0xff;
    if (boatPoint.x == noBoatPosition) {
        if (!gpGame->GetCurrHero()) {
            NormalDialog(
                (*g_adventureEventText)[ADV_EVENT_TEXT_ABANDONED_SHIPYARD],
                NORMAL_DIALOG_DEFAULT, -1, -1, -1, 0, -1, 0, -1, 0, -1, 0);
        } else {
            NormalDialog(
                format_string(
                    (*g_generalText)[GENERAL_TEXT_SHIPYARD_BLOCKED_FORMAT],
                    gpGame->GetCurrHero()->name).c_str(),
                NORMAL_DIALOG_DEFAULT, -1, -1, -1, 0, -1, 0, -1, 0, -1, 0);
        }
        return;
    }

    NewmapCell* boatCell = gpGame->get_cell(boatPoint);

    if (boatCell->is_trigger
        && (boatCell->type == BOAT || boatCell->type == HERO
            || gpGame->GetBoatsBuilt() >= 64)) {
        NormalDialog((*g_generalText)[GENERAL_TEXT_BOAT_BUILD_BLOCKED],
                     NORMAL_DIALOG_DEFAULT, 208, 40, -1, 0, -1, 0, -1, 0,
                     -1, 0);
        return;
    }

    if (gpGame->player[g_netLocalGamePos].resources[GOLD] < 1000
        || gpGame->player[g_netLocalGamePos].resources[WOOD] < 10) {
        NormalDialog((*g_generalText)[GENERAL_TEXT_BOAT_PURCHASE_CANNOT_AFFORD],
                     NORMAL_DIALOG_DEFAULT, -1, -1, -1, 0, -1, 0, -1, 0, -1, 0);
        return;
    }

    DoShipyard(0);
    if (gpWindowManager->dialogReturn == DIALOG_RETURN_OK
        && gpGame->CreateBoat(
               cell->m_shipyardInfo.boatX,
               cell->m_shipyardInfo.boatY,
               point.z, g_netLocalGamePos, false, 1) != -1) {
        gpGame->player[g_netLocalGamePos].resources[GOLD] -= 1000;
        gpGame->player[g_netLocalGamePos].resources[WOOD] -= 10;
    }
}

VA(0x0049e670, 0x15C)
DC_ADDRESS(0x090658, 0x66)
MAC_ADDRESS(0x0a9980, 0x104)
void advManager::DoEventAnchor(hero* current_hero, bool human_player)
{
    if (current_hero->flags & hero::HERO_FLAG_IN_BOAT) {
        current_hero->flags &= ~hero::HERO_FLAG_IN_BOAT;
        if (!(current_hero->flags & hero::HERO_FLAG_CHEAT_MOVEMENT)) {
            if (current_hero->IsWieldingArtifact(eArtifactAdmiralsHat)) {
                int oldMaxMovePoints = current_hero->maxMobility;
                int oldMovePoints = current_hero->currMobility;
                int newMaxMovePoints = current_hero->GetMobility(false);
                current_hero->maxMobility = newMaxMovePoints;
                current_hero->currMobility =
                    newMaxMovePoints * oldMovePoints / oldMaxMovePoints;
            } else {
                current_hero->currMobility = 0;
            }
            advWindow->UpdateHeroLocator(-1, true, true);
        }

        current_hero->facing = cursorDirection;
        cursorType = HERO;
        cursorBaseFrame = 0;
        cursorSequence = current_hero->GetStandSequence();
        cursorVisible = 1;
        FizzleCenter(FIZZLE_SOUND_KILL_FADE);

        int foughtBattle;
        CheckAdjacentMon(&foughtBattle);
    }
}

// Original: advManager::EventSound; events.cpp:412
DC_ADDRESS(0x0906c0, 0x16)
MAC_ADDRESS(0x0a9a84, 0x2c)
void advManager::EventSound(NewmapCell* cell)
{
    EventSound(cell->type, cell->m_extraInfo);
}

// The visit lane is the cell's, not a hero flag word: hero::VisitedArena
// (0x4e53c0) and SetVisitedArena (0x4e53e0) index a per-hero dword by the
// cell's own extra-info dword, which is the idiom the six "once per hero,
// keep the reward" handlers borrow.
// advevent.txt row 0 is the prompt and row 1 the already-fought line -
// the first two rows in the file, because "arena" is the first adventure
// object alphabetically. That is the strongest single check on the
// ordering the ADV_EVENT_TEXT enum rests on.
VA(0x0049e7d0, 0x118)
DC_ADDRESS(0x0906d8, 0x13c)
MAC_ADDRESS(0x0a9ab0, 0x1cc)
void advManager::DoEventArena(hero* current_hero, NewmapCell* cell,
                              bool human_player)
{
    if (current_hero->VisitedArena(cell)) {
        if (human_player)
            NormalDialog((*g_adventureEventText)[ADV_EVENT_TEXT_ARENA_VISITED],
                         NORMAL_DIALOG_DEFAULT, -1, -1, -1, 0, -1, 0, -1, 0,
                         -1, 0);
        return;
    }

    int whichStat = 0;
    if (human_player) {
        OverrideBottomView(BVTYPE_NONE, -1);
        UpdBottomView(0, 1, 1);
        NormalDialog((*g_adventureEventText)[ADV_EVENT_TEXT_ARENA],
                     NORMAL_DIALOG_CHOOSE_OPTIONAL, -1, -1,
                     RES_PRIMARY_SKILL_ATTACK, 2, RES_PRIMARY_SKILL_DEFENSE, 2,
                     -1, 0, -1, 0);
        switch (gpWindowManager->dialogReturn) {
        case DIALOG_RETURN_CHOICE_1:
            whichStat = 0;
            break;
        case DIALOG_RETURN_CHOICE_2:
            whichStat = 1;
            break;
        }
    } else if (current_hero->GetPrimarySkill(ePriSkillAttack)
               > current_hero->GetPrimarySkill(ePriSkillDefense)) {
        whichStat = 1;
    }

    current_hero->AdjustPrimarySkill(whichStat, 2);
    current_hero->SetVisitedArena(cell);
}

void AI_equip_artifacts(hero* currentHero);

long AI_value_of_event(const hero* current_hero, type_point point);

// It takes the POINT, not the cell, and re-fetches through GetCell -
// which is what its `push point / call GetCell` opening says and what
// makes it usable from an arm that has already lost the cell pointer.
VA(0x0049e8f0, 0x146)
DC_ADDRESS(0x090814, 0x64)
MAC_ADDRESS(0x0a9c7c, 0xac)
void advManager::GiveArtifact(hero* current_hero, type_point point,
                              bool human_player)
{
    NewmapCell* cell = GetCell(point);

    type_artifact artifact;
    artifact.type = cell->GetArtifactIndex();
    current_hero->GiveArtifact(artifact, 1, 1);
    if (!human_player)
        AI_equip_artifacts(current_hero);

    EraseAndFizzle(cell, point, FIZZLE_SOUND_PICKUP);
    current_hero->CheckLevel();
}

// E:\gamedcs\events.cpp:498. Dreamcast proves this private helper, its
// short `artifact` local and statement order: line 501 loads the artifact
// inside the human-player block. Mac DoEventArtifact calls it; inlined into
// the free arm.
DC_ADDRESS(0x090878, 0x62)
MAC_ADDRESS(0x0a9d28, 0xa4)
void advManager::DoEventFreeArtifact(hero* current_hero,
                                     NewmapCell* cell,
                                     type_point point,
                                     bool human_player)
{
    if (human_player) {
        short artifact = cell->GetArtifactIndex();
        NormalDialog(g_artifactEventText[artifact],
                     NORMAL_DIALOG_DEFAULT, -1, -1,
                     RES_ARTIFACT, artifact, -1, 0, -1, 0, -1, 0);
    }
    GiveArtifact(current_hero, point, human_player);
}

// DC events.cpp:518 reads the artifact guard-count bitfield into int amount;
// Complete uses the canonical MapArtifactInfo 14-bit lane at 17..30 (DC's
// older record has a 15-bit lane).
VA(0x0049ea40, 0x304)
DC_ADDRESS(0x0908dc, 0x1fc)
MAC_ADDRESS(0x0a9dcc, 0x290)
void advManager::FightForArtifact(hero* current_hero, NewmapCell* cell,
                                  type_point point, bool human_player)
{
    TCreatureType monster_type = cell->GetArtifactDefender();
    int amount = cell->m_artifactInfo.guard_qty;
    short artifact = cell->GetArtifactIndex();

    if (human_player) {
        OverrideBottomView(BVTYPE_NONE, -1);
        UpdBottomView(0, 1, 1);
        sprintf(gText, (*g_generalText)[GENERAL_TEXT_GUARDED_ARTIFACT_PROMPT_FORMAT],
                armyGroup::GetArmySizeName(amount, 2),
                GetArmyName(monster_type, 2),
                GetArmyName(monster_type, 2));
        NormalDialog(gText, NORMAL_DIALOG_YESNO, -1, -1,
                     -1, 0, -1, 0, -1, 0, -1, 0);
        if (gpWindowManager->dialogReturn != DIALOG_RETURN_ACCEPT) {
            NormalDialog(
                (*g_adventureEventText)[ADV_EVENT_TEXT_ARTIFACT_FIGHT_DECLINED],
                NORMAL_DIALOG_DEFAULT, -1, -1, -1, 0, -1, 0, -1, 0, -1, 0);
            return;
        }
    } else if (AI_value_of_event(current_hero, point) <= 0) {
        return;
    }

    if (CombatMonsterEvent(current_hero, monster_type, &amount, cell, point,
                           eCreatureNone, 0, 0,
                           eCreatureNone, 0, 0))
        return;

    current_hero->CheckLevel();
    if (human_player) {
        sprintf(gText, (*g_adventureEventText)[ADV_EVENT_TEXT_CUSTOM_GUARDED_REWARD_FORMAT],
                akArtifactTraits[artifact].m_name);
        NormalDialog(gText, NORMAL_DIALOG_DEFAULT, -1, -1,
                     RES_ARTIFACT, artifact, -1, 0, -1, 0, -1, 0);
    }
    GiveArtifact(current_hero, point, human_player);
}

VA(0x0049ed50, 0x2E8)
DC_ADDRESS(0x090ad8, 0x180)
MAC_ADDRESS(0x0aa05c, 0x260)
void advManager::PayForArtifact(hero* current_hero, NewmapCell* cell,
                                type_point point, const char* dialog_text,
                                short gold_cost, short resource_cost,
                                bool human_player)
{
    int resourceType = cell->GetArtifactResourceCost();

    if (human_player) {
        short artifact = cell->GetArtifactIndex();
        if (resource_cost > 0) {
            char resourceName[50];
            strcpy(resourceName, gResourceNames[resourceType]);
            resourceName[0] = tolower(resourceName[0]);
            sprintf(gText, dialog_text,
                    akArtifactTraits[artifact].m_name,
                    resourceName);
        } else {
            sprintf(gText, dialog_text,
                    akArtifactTraits[artifact].m_name);
        }
        NormalDialog(gText, NORMAL_DIALOG_YESNO, -1, -1,
                     RES_ARTIFACT, artifact, -1, 0, -1, 0, -1, 0);
        if (gpWindowManager->dialogReturn != DIALOG_RETURN_ACCEPT) {
            NormalDialog(
                (*g_adventureEventText)[ADV_EVENT_TEXT_ARTIFACT_DECLINED],
                NORMAL_DIALOG_DEFAULT, -1, -1, -1, 0, -1, 0, -1, 0, -1, 0);
            return;
        }
    } else if (AI_value_of_event(current_hero, point) <= 0) {
        return;
    }

    long* resources = gpGame->player[current_hero->playerOwner].resources;
    if (resources[GOLD] < gold_cost ||
        resources[resourceType] < resource_cost) {
        if (human_player)
            NormalDialog(
                (*g_adventureEventText)[ADV_EVENT_TEXT_ARTIFACT_CANNOT_AFFORD],
                NORMAL_DIALOG_DEFAULT, -1, -1, -1, 0, -1, 0, -1, 0, -1, 0);
        return;
    }

    resources[GOLD] -= gold_cost;
    resources[resourceType] -= resource_cost;
    GiveArtifact(current_hero, point, human_player);
}

VA(0x0049f040, 0x23)
DC_ADDRESS(0x090d10, 0x24)
MAC_ADDRESS(0x0aa36c, 0x20)  // decorated identity + event-pool index arithmetic
TreasureData* advManager::get_treasure_data(NewmapCell* cell) const
{
    return &map->CustomTreasureList[(cell->m_extraInfo >> 19) & 0xfff];
}

// E:\gamedcs\events.cpp:656.  The customised artifact: the editor record
// may put a message OR a composed guardian roster in front of the pickup.
// The Dreamcast publishes the locals - treasure, the short artifact id, the
// four message strings (first_guard_amount / guards / first_guard / msg,
// declared up front and assigned after) and the guard_list armyGroup. Both
// exits inline advManager::GiveArtifact and end on one CheckLevel. DC
// places treasure on line 657 and artifactId on line 659. Retail's `_N`
// suffix proves humanPlayer is bool, not DC's unsigned char.
VA(0x0049f070, 0x765)
DC_ADDRESS(0x090d34, 0x3ce)
MAC_ADDRESS(0x0aa38c, 0x590)  // dc-bracket forced, ret 0x10=p5
void advManager::DoCustomArtifact(hero* current_hero, NewmapCell* cell,
                                  type_point point, bool human_player)
{
    TreasureData* treasure = get_treasure_data(cell);
    short artifactId = cell->GetArtifactIndex();

    if (treasure->HasCustomGuardians && treasure->Guardians.GetNumArmies()) {
        if (human_player) {
            if (treasure->Message.length() > 0) {
                OverrideBottomView(BVTYPE_NONE, -1);
                UpdBottomView(0, 1, 1);
                NormalDialog(treasure->Message.c_str(), NORMAL_DIALOG_YESNO,
                             -1, -1, -1, 0, -1, 0, -1, 0, -1, 0);
            } else {
                std::string firstGuardAmount;
                std::string guards;
                std::string firstGuard;
                std::string msg;
                armyGroup guardList;
                guardList.Initialize();
                for (int i = 0; i < armyGroup::ARMY_GROUP_SLOT_COUNT; i++) {
                    if (treasure->Guardians.m_armies[i] != eCreatureNone)
                        guardList.Add(treasure->Guardians.m_armies[i],
                                       treasure->Guardians.numTroops[i], -1);
                }
                long numArmies = guardList.GetNumArmies();
                firstGuardAmount =
                    armyGroup::GetArmySizeName(guardList.numTroops[0], 2);
                guards = GetArmyName(guardList.m_armies[0], 2);
                firstGuard = guards;
                if (numArmies > 1) {
                    firstGuard = (*g_generalText)[GENERAL_TEXT_GENERIC_CREATURE_PLURAL];
                    for (int i = 1; i < numArmies; i++) {
                        if (i == numArmies - 1)
                            guards += (*g_generalText)[GENERAL_TEXT_LIST_AND];
                        else
                            guards += ", ";
                        guards += armyGroup::GetArmySizeName(
                            guardList.numTroops[i], 2);
                        guards += " ";
                        guards += GetArmyName(guardList.m_armies[i], 2);
                    }
                }
                msg = format_string((*g_generalText)[GENERAL_TEXT_GUARDED_ARTIFACT_PROMPT_FORMAT],
                                    firstGuardAmount.c_str(),
                                    guards.c_str(), firstGuard.c_str());
                NormalDialog(msg.c_str(), NORMAL_DIALOG_YESNO, -1, -1, -1, 0,
                             -1, 0, -1, 0, -1, 0);
            }
            if (gpWindowManager->dialogReturn != DIALOG_RETURN_ACCEPT)
                return;
        } else if (AI_value_of_event(current_hero, point) <= 0) {
            return;
        }

        if (DoCombat(point, current_hero, &current_hero->heroArmy, -1, NULL, NULL,
                     &treasure->Guardians, -1, true, false))
            return;
        current_hero->CheckLevel();
        if (human_player) {
            sprintf(gText,
                    (*g_adventureEventText)[ADV_EVENT_TEXT_CUSTOM_GUARDED_REWARD_FORMAT],
                    akArtifactTraits[artifactId].m_name);
            NormalDialog(gText, NORMAL_DIALOG_DEFAULT, -1, -1,
                         RES_ARTIFACT, artifactId, -1, 0, -1, 0, -1, 0);
        }
        GiveArtifact(current_hero, point, human_player);
        return;
    }

    if (human_player) {
        if (treasure->Message.length() > 0)
            NormalDialog(treasure->Message.c_str(),
                         NORMAL_DIALOG_DEFAULT, -1, -1,
                         RES_ARTIFACT, artifactId, -1, 0, -1, 0, -1, 0);
        else
            NormalDialog(g_artifactEventText[artifactId],
                         NORMAL_DIALOG_DEFAULT, -1, -1,
                         RES_ARTIFACT, artifactId, -1, 0, -1, 0, -1, 0);
    }
    GiveArtifact(current_hero, point, human_player);
}

// Dreamcast events.cpp:629-641 emits DoArtifactSkillRequirement as a
// separate helper; Mac DoEventArtifact calls it twice; inlined at both
// retail call sites.
// Its success arm calls DoEventFreeArtifact and its refusal names a short
// artifact; retail's skill-success dialogs read g_artifactEventText.
DC_ADDRESS(0x090c58, 0xb8)
MAC_ADDRESS(0x0aa2bc, 0xb0)
void advManager::DoArtifactSkillRequirement(
    hero* currentHero, NewmapCell* cell, type_point point,
    int skill, const char* dialogText, bool humanPlayer)
{
    if (currentHero->get_secondary_skill(TSecondarySkill(skill))) {
        DoEventFreeArtifact(currentHero, cell, point, humanPlayer);
    } else if (humanPlayer) {
        short artifact = cell->GetArtifactIndex();
        sprintf(gText, dialogText, akArtifactTraits[artifact].m_name);
        NormalDialog(gText, NORMAL_DIALOG_DEFAULT, -1, -1,
                     -1, 0, -1, 0, -1, 0, -1, 0);
    }
}

// E:\gamedcs\events.cpp:760. The Dreamcast signature and helper roster
// identify the source surface. This is the ordinary artifact event
// dispatcher. DoEventFreeArtifact loads its artifact inside the
// human-player block (DC events.cpp:501). GiveArtifact is inlined in the
// free arm and called in the skill arms.
VA(0x0049f7e0, 0x2A4)
DC_ADDRESS(0x091104, 0x1b8)
MAC_ADDRESS(0x0aa91c, 0x260)  // anchor-callee DoCustomArtifact+FightForArtifact, ret 0x10=p5
void advManager::DoEventArtifact(hero* current_hero, NewmapCell* cell,
                                 type_point point, bool human_player)
{
    if (current_hero->get_number_in_backpack(true) >= HERO_BACKPACK_CAPACITY) {
        if (human_player)
            NormalDialog((*g_adventureEventText)[ADV_EVENT_TEXT_BACKPACK_FULL],
                         NORMAL_DIALOG_DEFAULT, -1, -1, -1, 0, -1, 0, -1, 0,
                         -1, 0);
        return;
    }

    if (cell->IsCustomized()) {
        DoCustomArtifact(current_hero, cell, point, human_player);
        return;
    }
    if (cell->IsDefendedArtifact()) {
        FightForArtifact(current_hero, cell, point, human_player);
        return;
    }

    switch (cell->GetArtifactPrice()) {
    case const_free_artifact:
        DoEventFreeArtifact(current_hero, cell, point, human_player);
        break;
    case const_artifact_requires_wisdom:
        DoArtifactSkillRequirement(
            current_hero, cell, point, eSecSkillWisdom,
            (*g_adventureEventText)[ADV_EVENT_TEXT_ARTIFACT_WISDOM_FORMAT],
            human_player);
        break;
    case const_artifact_requires_leadership:
        DoArtifactSkillRequirement(
            current_hero, cell, point, eSecSkillLeadership,
            (*g_adventureEventText)[ADV_EVENT_TEXT_ARTIFACT_LEADERSHIP_FORMAT],
            human_player);
        break;
    case const_artifact_costs_2000:
        PayForArtifact(current_hero, cell, point,
                       (*g_adventureEventText)[ADV_EVENT_TEXT_ARTIFACT_COST_2000_FORMAT],
                       2000, 0, human_player);
        break;
    case const_artifact_costs_2500:
        PayForArtifact(current_hero, cell, point,
                       (*g_adventureEventText)[ADV_EVENT_TEXT_ARTIFACT_COST_2500_FORMAT],
                       2500, 3, human_player);
        break;
    case const_artifact_costs_3000:
        PayForArtifact(current_hero, cell, point,
                       (*g_adventureEventText)[ADV_EVENT_TEXT_ARTIFACT_COST_3000_FORMAT],
                       3000, 5, human_player);
        break;
    }
}

// The two joiner reports GiveBlackBoxReward's creature tail needs before
// their own consumers further down declare them: philai.obj's
// AI_join_decision (0x52bc60) and townmgr.obj's armyGroup-overload join
// dialog (0x5d11d0 family). Both declarations repeat verbatim at the
// monsters_* family below.
void AI_join_decision(hero* current_hero, TCreatureType creature,
                    short amount);
void do_monster_join_dialog(hero* inHero, armyGroup* monsters, int flag);

// DC and Mac
// place show_rewards before add_reward and GiveBlackBoxReward. Restoring
// that ordinary body order is byte-flat. The threshold compares through the
// implicit unsigned conversion (DC cmp/hs, Mac cmplw); the former explicit
// static_cast was a stub-era spelling that made this body one cb heavier
// and kept GiveBlackBoxReward's sixth add_reward from expanding it.
VA(0x004a0b00, 0x112)
DC_ADDRESS(0x0912bc, 0x4a)
MAC_ADDRESS(0x0aab7c, 0x7c)
static void show_rewards(std::string& text,
                        std::vector<type_dialog_resource>& rewards,
                        long threshold)
{
    if (rewards.size() >= threshold) {
        extended_dialog(text.c_str(), rewards, -1, -1, 0);
        text = DATA_COMPGEN(0x00691210, adventureRolloverEmptyText, "");
        rewards.clear();
    }
}

// DC events.cpp:838-846: ordinary static add_reward owns
// push_back, the empty-text assignment, and show_rewards(..., 8).
// Retail expands this helper and push_back while retaining insert calls.
// Moving the flush into callers loses the nested inlining context.
// `!text.length()` is byte-flat.
DC_ADDRESS(0x091308, 0x84)
MAC_ADDRESS(0x0aabf8, 0x88)
static void add_reward(std::string& text, const std::string& alternate,
                      std::vector<type_dialog_resource>& rewards,
                      EGameResource resource, long qualifier)
{
    type_dialog_resource reward;
    reward.resource = resource;
    reward.qualifier = qualifier;
    rewards.push_back(reward);
    if (text.length() == 0)
        text = alternate;
    show_rewards(text, rewards, 8);
}

// E:\gamedcs\events.cpp:852
// DC locals include experience_gained, reward_given, msg, amount,
// join_dialog_needed and new_creatures. Both flag locals have ambiguous
// primitive 0x20 records and exclusively boolean use. A bool rewardGiven
// removes uchar-to-bool test/setne normalization absent from retail and
// restores its two raw-byte return tails after string cleanup. This supports
// the local type hypothesis independently of the interface's mangling.
// Original DC public GiveBlackBoxReward@advManager@@AAA_N...@@_N...
// proves a bool result and bool human_player; primitive 0x20's displayed
// unsigned-char spelling cannot establish either declaration.
// Removing throwaway enum-conversion aliases is byte-flat. Four expression
// states reproduce four objects; the direct string assignment below restores
// the native lifetime. Remaining vector/string inline decisions are unresolved.
// 2026-10-09 replay: retail expands the show_rewards nested in the sixth
// add_reward (trace site 104, budget 75 against cost 77). A root cb of
// 2381..2440 (now 2350) flips exactly that site; more also expands earlier
// show_rewards and the erase at site 362.
// One function-scope int i counts every loop: retail homes the secondary
// skill and creature counters in the same frame slot (-0x24), and DC keeps
// the primary and secondary counters in one register (r13). Separate loop
// counters put them in two slots (95.63 -> 95.65%). Retail's frame is 12
// bytes larger (0xc0): its loop-body format_string temporaries and later
// reward records take their own slots. A bool skillGiven is flat; declaring
// the artifact with the other locals gives 95.02%.
// The spell arm's rewards.size() > 0 keeps retail's sar/je (!= 0 folds to a
// test mask), and MAKELONG(type, amount) packs the RES_MONSTER qualifier that
// the dialog decodes with HIWORD/LOWORD: 95.65 -> 97.79%. Primary, morale and
// luck apply their bonus before setting rewardGiven, as DC 881/882, 964/965
// and 986/987 do (byte-flat). DC reads skillLevel bytes directly at 889/896
// and 1041 although hero::get_secondary_skill exists out of line (ai_player)
// and this body keeps every other header inline (is_in_spellbook, size,
// c_str, Dismiss) as a call, so the skill tests index SSLevel. With
// show_rewards' implicit threshold conversion, retail's sixth add_reward now
// expands its show_rewards: 97.79 -> 99.37%. The post-spell show_rewards
// then still expanded erase (budget 69 against cost 69); a root cb of
// 2332..2336 (then 2344) keeps the call. Dreamcast's scope depths supply
// it: a guarded statement sits one level below its test when unbraced and
// two when braced. The reward calls at lines 868, 880, 913, 941, 1002,
// 1006 and 1024 are unbraced and the join dialog at 1098 is braced; each
// brace pair is two cb units, so the root lands on 2332 and the body is
// exact. Flat probes: function-wide
// for (int i ...), split or function-scope skill/level, function-scope
// amount, operator[] or GetText at every text, DC's mana reload and per-arm
// amount, bool skillGiven, DC's if (skillGiven) block, true literals; a
// cached skill level gives 95.22%, !rewards.empty() 97.09%.
VA(0x0049fa90, 0x106B)
DC_ADDRESS(0x09138c, 0x870)
MAC_ADDRESS(0x0aac80, 0xab0)  // dc-bracket forced, ret 0x18=p7 + format_string reward text
bool advManager::GiveBlackBoxReward(const char* text, hero* current_hero,
    NewmapCell* cell, type_point point, bool human_player,
    BlackBoxData* BlackBox)
{
    long experienceGained = 0;
    bool rewardGiven = false;
    std::string msg(text);
    std::string alternate;
    std::vector<type_dialog_resource> rewards;
    int i;
    alternate = format_string((*g_adventureEventText)[ADV_EVENT_TEXT_BLACK_BOX_REWARD_FORMAT],
                              current_hero->name);

    if (BlackBox->ExperienceBonus > 0) {
        experienceGained = current_hero->GetExperienceBonusFactor()
              * BlackBox->ExperienceBonus;
        if (human_player)
            add_reward(msg, alternate, rewards, RES_EXPERIENCE, experienceGained);
        rewardGiven = true;
    }

    for (i = 0; i < kNumPrimarySkills; i++) {
        if (BlackBox->PrimarySkillBonus[i] > 0) {
            if (human_player)
                add_reward(msg, alternate, rewards,
                          EGameResource(RES_PRIMARY_SKILL_ATTACK + i),
                           BlackBox->PrimarySkillBonus[i]);
            current_hero->AdjustPrimarySkill(i, BlackBox->PrimarySkillBonus[i]);
            rewardGiven = true;
        }
    }

    for (i = 0; i < BlackBox->SecondarySkills.size(); i++) {
        TSecondarySkill skill = BlackBox->SecondarySkills[i].type;
        TSkillMastery level = BlackBox->SecondarySkills[i].level;
        unsigned char skillGiven = 0;
        if (current_hero->SSLevel[skill] == 0
            && current_hero->numSSs < kNumSecSkillsPerHero) {
            current_hero->GiveSS(skill, level);
            skillGiven = 1;
        } else if (current_hero->SSLevel[skill] > 0
                   && current_hero->SSLevel[skill] < level) {
            current_hero->GiveSS(skill,
                level - current_hero->SSLevel[skill]);
            skillGiven = 1;
        }
        if (!skillGiven)
            continue;
        if (human_player)
            add_reward(msg, alternate, rewards, RES_SECONDARY_SKILL,
                       skill * 3 + level + 2);
        rewardGiven = true;
    }

    long amount = BlackBox->ManaBonus;
    if (amount != 0) {
        if (current_hero->mana + amount > 999) {
            amount = 999 - current_hero->mana;
        } else if (current_hero->mana + amount < 0) {
            amount = -current_hero->mana;
            alternate = format_string(g_adventureEventText->GetText(ADV_EVENT_TEXT_BLACK_BOX_LOSE_MANA_FORMAT),
                                      current_hero->name);
        } else {
            alternate = format_string(g_adventureEventText->GetText(ADV_EVENT_TEXT_BLACK_BOX_GAIN_MANA_FORMAT),
                                      current_hero->name);
        }
        if (human_player && amount != 0)
            add_reward(msg, alternate, rewards, RES_MANA, amount);
        current_hero->mana += amount;
        rewardGiven = true;
    }

    if (BlackBox->MoraleBonus != 0) {
        if (human_player) {
            if (BlackBox->MoraleBonus < 0) {
                add_reward(msg, format_string(
                    g_adventureEventText->GetText(ADV_EVENT_TEXT_BLACK_BOX_LOSE_MORALE_FORMAT),
                    current_hero->name), rewards, RES_BAD_MORALE,
                           BlackBox->MoraleBonus);
            } else {
                add_reward(msg, format_string(
                    g_adventureEventText->GetText(ADV_EVENT_TEXT_BLACK_BOX_GAIN_MORALE_FORMAT),
                    current_hero->name), rewards, RES_GOOD_MORALE,
                           BlackBox->MoraleBonus);
            }
        }
        current_hero->moraleBonus += BlackBox->MoraleBonus;
        rewardGiven = true;
    }

    if (BlackBox->LuckBonus != 0) {
        if (human_player) {
            if (BlackBox->LuckBonus < 0) {
                add_reward(msg, format_string(
                    g_adventureEventText->GetText(ADV_EVENT_TEXT_BLACK_BOX_LOSE_LUCK_FORMAT),
                    current_hero->name), rewards, RES_BAD_LUCK,
                           BlackBox->LuckBonus);
            } else {
                add_reward(msg, format_string(
                    g_adventureEventText->GetText(ADV_EVENT_TEXT_BLACK_BOX_GAIN_LUCK_FORMAT),
                    current_hero->name), rewards, RES_GOOD_LUCK,
                           BlackBox->LuckBonus);
            }
        }
        current_hero->luckBonus += BlackBox->LuckBonus;
        rewardGiven = true;
    }
    show_rewards(msg, rewards, 1);

    for (i = 0; i < NUM_RESOURCES; i++) {
        if (BlackBox->ResQty[i] != 0) {
            if (human_player) {
                if (BlackBox->ResQty[i] > 0)
                    add_reward(msg, format_string(
                        g_adventureEventText->GetText(ADV_EVENT_TEXT_BLACK_BOX_GAIN_TREASURE_FORMAT),
                        current_hero->name), rewards, EGameResource(i),
                               BlackBox->ResQty[i]);
                else
                    add_reward(msg, format_string(
                        g_adventureEventText->GetText(ADV_EVENT_TEXT_BLACK_BOX_LOSE_TREASURE_FORMAT),
                        current_hero->name), rewards, EGameResource(i),
                               BlackBox->ResQty[i] - 100000);
            }
            current_hero->GiveResource(i, BlackBox->ResQty[i]);
            rewardGiven = true;
        }
    }
    show_rewards(msg, rewards, 1);

    type_artifact artifact(eArtifactNone);
    for (i = 0; i < BlackBox->Artifacts.size(); i++) {
        if (current_hero->get_number_in_backpack(true) < HERO_BACKPACK_CAPACITY) {
            if (human_player)
                add_reward(msg, format_string(
                    g_adventureEventText->GetText(ADV_EVENT_TEXT_BLACK_BOX_GAIN_TREASURE_FORMAT),
                    current_hero->name), rewards, RES_ARTIFACT,
                           BlackBox->Artifacts[i]);
            artifact.type = BlackBox->Artifacts[i];
            current_hero->GiveArtifact(artifact, 1, 1);
            if (!human_player)
                AI_equip_artifacts(current_hero);
            rewardGiven = true;
        }
    }
    show_rewards(msg, rewards, 1);

    if (current_hero->IsWieldingArtifact(eArtifactSpellbook)) {
        for (i = 0; i < BlackBox->Spells.size(); i++) {
            if (akSpellTraits[BlackBox->Spells[i]].m_level
                    <= current_hero->SSLevel[eSecSkillWisdom] + 2
                && !current_hero->is_in_spellbook(BlackBox->Spells[i])) {
                if (human_player) {
                    // Mac 0xab3c8..0xab3e8 assigns the returned string
                    // directly. A named copy adds a CodeWarrior copy ctor
                    // and destructor absent from native; preserve this
                    // lifetime despite Windows 96.35 -> 95.28%.
                    if (rewards.size() > 0) {
                        msg = format_string(
                            g_adventureEventText->GetText(ADV_EVENT_TEXT_BLACK_BOX_LEARN_SPELLS_FORMAT),
                            current_hero->name);
                    }
                    add_reward(msg, format_string(
                        g_adventureEventText->GetText(ADV_EVENT_TEXT_BLACK_BOX_LEARN_SPELL_FORMAT),
                        current_hero->name), rewards, RES_SPELL,
                               BlackBox->Spells[i]);
                }
                current_hero->AddSpell(BlackBox->Spells[i]);
                rewardGiven = true;
            }
        }
    }
    show_rewards(msg, rewards, 1);

    bool joinDialogNeeded = false;
    armyGroup newCreatures = BlackBox->Creatures;
    // The retail loop-back uses signed jl; an unsigned index emits jb.
    // DC events.cpp:1062 (0x91a02..0x91a08) stores the creature quantity
    // into the same procedure-local long amount at sp+0x24 used for mana;
    // 1069/1078/1081/1086 read that carrier. Reusing it here preserves the
    // native model and improves the full Windows caller 95.28% -> 95.62%.
    for (i = 0; i < armyGroup::ARMY_GROUP_SLOT_COUNT; i++) {
        // Read the native creature enum view and pass it directly to the
        // typed AI boundary; legacy Add/GetArmyName accept its int value.
        TCreatureType type = newCreatures.armies[i];
        amount = newCreatures.numTroops[i];
        if (type == eCreatureNone)
            continue;
        if (human_player) {
            if (amount == 1)
                alternate = format_string(
                    g_adventureEventText->GetText(ADV_EVENT_TEXT_BLACK_BOX_CREATURE_JOINS_FORMAT),
                    GetArmyName(type, 1), current_hero->name);
            else
                alternate = format_string(
                    g_adventureEventText->GetText(ADV_EVENT_TEXT_BLACK_BOX_CREATURES_JOIN_FORMAT),
                    GetArmyName(type, 2), current_hero->name);
            add_reward(msg, alternate, rewards, RES_MONSTER,
                       MAKELONG(type, amount));
        }
        if (current_hero->heroArmy.Add(type, amount, -1)) {
            newCreatures.Dismiss(i);
        } else if (human_player) {
            joinDialogNeeded = true;
        } else {
            AI_join_decision(current_hero, type, amount);
        }
        rewardGiven = true;
    }

    if (human_player) {
        if (msg.length() > 0)
            extended_dialog(msg.c_str(), rewards, -1, -1, 0);
    }
    if (joinDialogNeeded) {
        do_monster_join_dialog(current_hero, &newCreatures, 0);
    }
    if (experienceGained > 0)
        current_hero->GiveExperience(experienceGained, 1, true);
    if (human_player)
        advWindow->UpdateHeroLocators(-1, true, true);
    UpdBottomView(1, 1, 1);
    return rewardGiven;
}

VA_COMPGEN(0x0054c120, 0x43, VECTOR_CLEAR, type_dialog_resource)

VA_COMPGEN(0x005b8cc0, 0x0f, STD_CONSTRUCT, type_dialog_resource)

VA(0x004a0c20, 0x23)
DC_ADDRESS(0x091bfc, 0x1c)
MAC_ADDRESS(0x0ab730, 0x1c)  // decorated identity + event-pool index arithmetic
BlackBoxData* advManager::get_black_box(const ExtraInfoUnion* cell) const
{
    unsigned index = cell->m_value & 0x3ff;
    return &map->BlackBoxList[index];
}

// The BlackBox pointer is HOMED on the frame because the guardians test
// walks a working copy of it forward to the armyGroup at +0x14 and the
// reward call needs the original back.
VA(0x004a0c50, 0x277)
DC_ADDRESS(0x091c18, 0x1a0)
MAC_ADDRESS(0x0ab74c, 0x268)
void advManager::DoEventBlackBox(hero* current_hero, NewmapCell* cell,
                                 type_point point, bool human_player)
{
    BlackBoxData* BlackBox = cell->get_black_box();

    if (human_player) {
        if (strlen(BlackBox->Message.c_str()) != 0)
            NormalDialog(BlackBox->Message.c_str(), NORMAL_DIALOG_DEFAULT,
                         -1, -1, -1, 0, -1, 0, -1, 0, -1, 0);
        NormalDialog((*g_adventureEventText)[ADV_EVENT_TEXT_BLACK_BOX_PROMPT],
                     NORMAL_DIALOG_YESNO, -1, -1, -1, 0, -1, 0, -1, 0, -1, 0);
        if (gpWindowManager->dialogReturn != DIALOG_RETURN_ACCEPT)
            return;
    } else if (AI_value_of_event(current_hero, point) <= 0) {
        return;
    }

    if (BlackBox->HasCustomGuardians && BlackBox->Guardians.GetNumArmies()) {
        if (human_player)
            NormalDialog(
                (*g_adventureEventText)[ADV_EVENT_TEXT_BLACK_BOX_GUARDED],
                NORMAL_DIALOG_DEFAULT, -1, -1, -1, 0, -1, 0, -1, 0, -1, 0);
        if (DoCombat(point, current_hero, &current_hero->heroArmy, -1, NULL, NULL,
                     &BlackBox->Guardians, -1, true, false))
            return;
        current_hero->CheckLevel();
    }

    if (!GiveBlackBoxReward("", current_hero, cell, point,
                            human_player, BlackBox)) {
        if (human_player)
            NormalDialog(
                (*g_adventureEventText)[ADV_EVENT_TEXT_BLACK_BOX_NOTHING],
                NORMAL_DIALOG_DEFAULT, -1, -1, -1, 0, -1, 0, -1, 0, -1, 0);
    }

    EraseAndFizzle(cell, point, FIZZLE_SOUND_PICKUP);
}

VA(0x004a0ed0, 0x13D)
DC_ADDRESS(0x091db8, 0x18c)
MAC_ADDRESS(0x0ab9b4, 0x1f0)
void advManager::HandleMapEvent(hero* current_hero, NewmapCell* cell,
                                type_point point, bool human_player)
{
    unsigned index = cell->m_extraInfo & 0x3ff;
    BlackBoxData* blackBox = &map->BlackBoxList[index];
    const char* text = blackBox->Message.c_str();

    if (blackBox->HasCustomGuardians && blackBox->Guardians.GetNumArmies()) {
        if (human_player) {
            if (!*text) {
                NormalDialog(
                    (*g_adventureEventText)[ADV_EVENT_TEXT_BLACK_BOX_GUARDED],
                    NORMAL_DIALOG_DEFAULT, -1, -1, -1, 0, -1, 0, -1, 0, -1, 0);
            } else {
                NormalDialog(text, NORMAL_DIALOG_DEFAULT, -1, -1, -1, 0, -1, 0,
                             -1, 0, -1, 0);
                text = "";
            }
        }
        if (DoCombat(point, current_hero, &current_hero->heroArmy, -1, NULL, NULL,
                     &blackBox->Guardians, -1, true, false))
            return;
        current_hero->CheckLevel();
    }

    GiveBlackBoxReward(text, current_hero, cell, point, human_player,
                       blackBox);

    if (cell->m_extraInfo & 0x80000) {
        cell->cellFlags &= 0xefff;
        cell->m_extraInfo = 0;
        cell->m_typeValue = NOTHING;
    }
    if (gpGame->sMapHeader.m_victoryCondition.CheckForTotalCreatures())
        CheckEndGame(0);
    if (gpGame->sMapHeader.m_victoryCondition.CheckForTotalResources())
        CheckEndGame(0);
}

// The movement rewrite is skipped for a hero under the unlimited-movement
// cheat (HERO_FLAG_CHEAT_MOVEMENT); otherwise it PRESERVES THE FRACTION:
// the new allowance is GetMobility(1) and the remainder is scaled by the
// old ratio with a signed `imul`/`cdq`/`idiv`. Without the Admiral's Hat
// (artifact 0x88) the remainder is simply zeroed - boarding costs the rest
// of the turn.
VA(0x004a1010, 0x10D)
DC_ADDRESS(0x091f44, 0xa6)
MAC_ADDRESS(0x0abba4, 0x148)
void advManager::DoEventBoat(hero* current_hero, NewmapCell* cell)
{
    boat* heroBoat = gpGame->GetBoat(cell->m_extraInfo);

    heroBoat->restore_cell();
    current_hero->flags |= hero::HERO_FLAG_IN_BOAT;
    current_hero->flightLevel = eMasteryInvalid;
    current_hero->waterWalkLevel = eMasteryInvalid;
    if (!(current_hero->flags & hero::HERO_FLAG_CHEAT_MOVEMENT)) {
        if (current_hero->IsWieldingArtifact(eArtifactAdmiralsHat)) {
            int oldMaxMovePoints = current_hero->maxMobility;
            int oldMovePoints = current_hero->currMobility;
            int newMaxMovePoints = current_hero->GetMobility(true);
            current_hero->maxMobility = newMaxMovePoints;
            current_hero->currMobility =
                newMaxMovePoints * oldMovePoints / oldMaxMovePoints;
        } else {
            current_hero->currMobility = 0;
        }
        advWindow->UpdateHeroLocator(-1, true, true);
    }

    heroBoat->occupying_hero = current_hero->id;
    heroBoat->occupied = 1;
    char owner = current_hero->playerOwner;
    heroBoat->playerOwner = owner;
    if (gpGame->IsLocalHuman(owner)) {
        cursorType = BOAT;
        cursorDirection = heroBoat->facing;
        cursorBaseFrame = 0;
        cursorSequence = heroBoat->GetStandSequence();
        cursorVisible = 1;
        CompleteDraw(false);
        UpdateScreen(0, 0);
    }
}

// EraseAndFizzle is inlined here, as in monsters_fight, and FizzleCenter
// inside it.

// DC 1361 gives the dialog one unbraced if-body; only the closing
// SetEnvironmentOrigin is braced (DC 1369).
VA(0x004a1120, 0x1C4)
DC_ADDRESS(0x0922e8, 0xc6)
MAC_ADDRESS(0x0ac3dc, 0x124)
void advManager::DoEventCampfire(hero* current_hero, NewmapCell* cell,
                                 type_point point, bool human_player)
{
    int qty = cell->GetCampfireSize();
    int resource = cell->GetCampfireResource();

    if (human_player)
        NormalDialog((*g_adventureEventText)[ADV_EVENT_TEXT_CAMPFIRE],
                     NORMAL_DIALOG_DEFAULT, -1, -1, GOLD, qty * 100,
                     resource, qty, -1, 0, -1, 0);
    current_hero->GiveResource(GOLD, qty * 100);
    current_hero->GiveResource(resource, qty);

    EraseAndFizzle(cell, point, FIZZLE_SOUND_PICKUP);
    if (human_player) {
        SetEnvironmentOrigin(current_hero->get_location(), 1);
    }
}

VA(0x004a12f0, 0x1B3)
DC_ADDRESS(0x0923b0, 0x190)
MAC_ADDRESS(0x0ac500, 0x324)
void advManager::DoEventIdol(hero* current_hero, NewmapCell* cell,
                             bool human_player)
{
    if (!(current_hero->flags & hero::HERO_FLAG_IDOL_LUCK)
        && !(current_hero->flags & hero::HERO_FLAG_IDOL_MORALE)) {
        unsigned short day = gpGame->day;
        if (day == DAY_OF_WEEK_SUNDAY) {
            if (human_player)
                NormalDialog((*g_adventureEventText)[ADV_EVENT_TEXT_IDOL],
                             NORMAL_DIALOG_DEFAULT, -1, -1, RES_GOOD_LUCK, 0,
                             RES_GOOD_MORALE, 0, -1, 0, -1, 0);
            current_hero->luckBonus++;
            current_hero->moraleBonus++;
            current_hero->flags |=
                hero::HERO_FLAG_IDOL_LUCK | hero::HERO_FLAG_IDOL_MORALE;
        } else if (day & 1) {
            if (human_player)
                NormalDialog((*g_adventureEventText)[ADV_EVENT_TEXT_IDOL],
                             NORMAL_DIALOG_DEFAULT, -1, -1,
                             RES_GOOD_LUCK, 0, -1, 0, -1, 0, -1, 0);
            current_hero->luckBonus++;
            current_hero->flags |= hero::HERO_FLAG_IDOL_LUCK;
        } else {
            if (human_player)
                NormalDialog((*g_adventureEventText)[ADV_EVENT_TEXT_IDOL],
                             NORMAL_DIALOG_DEFAULT, -1, -1,
                             RES_GOOD_MORALE, 0, -1, 0, -1, 0, -1, 0);
            current_hero->moraleBonus++;
            current_hero->flags |= hero::HERO_FLAG_IDOL_MORALE;
        }
        game* g = gpGame;
        g->SetInfoFlag(IdolOfFortuneInfo, g_netLocalGamePos);
    } else if (human_player) {
        NormalDialog((*g_adventureEventText)[ADV_EVENT_TEXT_IDOL_VISITED],
                     NORMAL_DIALOG_DEFAULT, -1, -1, -1, 0, -1, 0, -1, 0, -1, 0);
    }
}

VA(0x004a14b0, 0xEC)
DC_ADDRESS(0x092540, 0xba)
MAC_ADDRESS(0x0ac824, 0x154)
void advManager::DoEventCoverOfDarkness(NewmapCell* cell, type_point point,
                                        bool human_player)
{
    if (human_player)
        NormalDialog((*g_adventureEventText)[ADV_EVENT_TEXT_COVER_OF_DARKNESS],
                     NORMAL_DIALOG_DEFAULT, -1, -1, -1, 0, -1, 0, -1, 0, -1, 0);

    if (gbRemoteOn) {
        CResetVisibilityMsg msg(point, g_netLocalGamePos, 20);
        TransmitRemoteData(&msg, NET_MESSAGE_RECIPIENT_ALL, false, true);
    }
    gpGame->ResetVisibility(point.x, point.y, point.z, g_netLocalGamePos, 20);
    gpGame->ResetAllPlayerVisibility();
    CompleteDraw(false);
    UpdateScreen(0, 0);
}

VA(0x004a15a0, 0x301)
DC_ADDRESS(0x0925fc, 0x218)
MAC_ADDRESS(0x0ac978, 0x274)
void advManager::DoEventCreatureBank(hero* current_hero, NewmapCell* cell,
                                     type_point point, bool human_player)
{
    std::string name = g_constCreatureBankTraits[cell->objectIndex].m_name;
    std::string dialogText;

    cell->SetCellVisited(current_hero->playerOwner);
    if (cell->m_extraInfo & 0x2000000) {
        if (human_player) {
            dialogText = format_string((*g_adventureEventText)[ADV_EVENT_TEXT_CREATURE_BANK_EMPTY_FORMAT],
                                        name.c_str());
            NormalDialog(dialogText.c_str(), NORMAL_DIALOG_DEFAULT, -1, -1,
                         -1, 0, -1, 0, -1, 0, -1, 0);
        }
        return;
    }

    if (human_player) {
        dialogText = format_string((*g_adventureEventText)[ADV_EVENT_TEXT_CREATURE_BANK_PROMPT_FORMAT],
                                    name.c_str());
        OverrideBottomView(BVTYPE_NONE, -1);
        UpdBottomView(0, 1, 1);
        NormalDialog(dialogText.c_str(),
                     NORMAL_DIALOG_YESNO, -1, -1, -1, 0, -1, 0, -1, 0, -1, 0);
        if (gpWindowManager->dialogReturn != DIALOG_RETURN_ACCEPT)
            return;
    } else if (AI_value_of_event(current_hero, point) <= 0) {
        return;
    }

    CreatureBankEvent(current_hero, cell, "", point,
                      human_player);
}

// E:\gamedcs\events.cpp:1505.  The creature dwelling (jump-table arms
// 0x11 and 0x14): fight the guards if an enemy owns it, claim it, then
// either sweep the free growth (GeneratorEvent's own loop, with a line
// per outcome) or fall through to the recruit window when a leveled
// dwelling is present. The Dreamcast publishes the locals - the two
// rollover-name tables pick generator_name, the guarded prompt is a
// block-scoped string destroyed before the combat, and the AI tail hands
// an owned-or-unowned dwelling to AI_PurchaseCreatures.
// DC 1558 re-tests the owner after the hostile-owner block, at function
// scope: the friendly branch of 1523 jumps straight to it, so the claim
// test runs on both paths.
VA(0x004a18b0, 0x79A)
DC_ADDRESS(0x092814, 0x52a)
MAC_ADDRESS(0x0acbec, 0x7c8)  // dc-bracket forced, ret 0x10=p5
void advManager::DoEventCreatureGenerator(hero* current_hero, NewmapCell* cell,
                                          type_point point, bool human_player)
{
    TAdventureObjectType generatorCount = cell->type;
    int index = cell->objectIndex;
    const char* generatorName;
    if (generatorCount == CREATURE_GENERATOR_1)
        generatorName = g_creatureGenerator1RolloverNames[index];
    else
        generatorName = g_creatureGenerator4RolloverNames[index];

    int generatorId = gpGame->GetGeneratorId(point.x, point.y, point.z);
    generator& currentGenerator = gpGame->generatorPool[generatorId];

    if (!gpGame->OnSameTeam(currentGenerator.get_owner(), g_netLocalGamePos)) {
        if (currentGenerator.guards.HasCreatures()) {
            if (human_player) {
                std::string prompt;
                int i;
                for (i = 0; i < armyGroup::ARMY_GROUP_SLOT_COUNT; i++) {
                    if (currentGenerator.guards.m_armies[i] != eCreatureNone)
                        break;
                }
                TCreatureType guardType =
                    TCreatureType(currentGenerator.guards.m_armies[i]);
                long guardQty = currentGenerator.guards.get_creature_total();
                OverrideBottomView(BVTYPE_NONE, -1);
                UpdBottomView(0, 1, 1);
                prompt = format_string(
                    (*g_generalText)[GENERAL_TEXT_GUARDED_OBJECT_PROMPT_FORMAT], generatorName,
                    armyGroup::GetArmySizeName(guardQty, 2),
                    GetArmyName(guardType, 2));
                NormalDialog(prompt.c_str(), NORMAL_DIALOG_YESNO, -1, -1, -1, 0,
                             -1, 0, -1, 0, -1, 0);
                if (gpWindowManager->dialogReturn == DIALOG_RETURN_DECLINE)
                    return;
            } else if (AI_value_of_event(current_hero, point) <= 0) {
                return;
            }
            if (DoCombat(point, current_hero, &current_hero->heroArmy, -1, NULL, NULL,
                         &currentGenerator.guards, -1, true, false))
                return;
        }
    }
    if (!gpGame->OnSameTeam(currentGenerator.get_owner(),
                            g_netLocalGamePos))
        gpGame->ClaimGenerator(generatorId, g_netLocalGamePos);

    if (human_player) {
        if (generatorCount != CREATURE_GENERATOR_1) {
            if (generatorCount == CREATURE_GENERATOR_4) {
                sprintf(gText, (*g_adventureEventText)[ADV_EVENT_TEXT_DWELLING_RECRUIT_MULTIPLE_FORMAT],
                        generatorName,
                        GetArmyName(currentGenerator.type[0], 2),
                        GetArmyName(currentGenerator.type[1], 2),
                        GetArmyName(currentGenerator.type[2], 2),
                        GetArmyName(currentGenerator.type[3], 2));
            }
        } else {
            sprintf(gText, (*g_adventureEventText)[ADV_EVENT_TEXT_DWELLING_RECRUIT_ONE_FORMAT],
                    generatorName,
                    GetArmyName(currentGenerator.type[0], 2));
        }
        NormalDialog(gText, NORMAL_DIALOG_YESNO, -1, -1, -1, 0, -1, 0, -1, 0,
                     -1, 0);
        if (gpWindowManager->dialogReturn == DIALOG_RETURN_DECLINE)
            return;

        if (currentGenerator.get_owner() == g_netLocalGamePos) {
            bool canRecruit = false;
            std::string result;
            for (int i = 0; i < 4; i++) {
                TCreatureType creature = currentGenerator.type[i];
                if (creature == eCreatureNone)
                    continue;

                if (akCreatureTypeTraits[creature].level != 0) {
                    canRecruit = true;
                    continue;
                }

                if (currentGenerator.population[i] == 0) {
                    result += format_string((*g_generalText)[GENERAL_TEXT_NO_CREATURES_TO_RECRUIT_FORMAT],
                        akCreatureTypeTraits[creature].m_plural_name);
                } else if (!current_hero->heroArmy.Add(
                               creature, currentGenerator.population[i],
                               -1)) {
                    result += format_string((*g_generalText)[GENERAL_TEXT_RECRUIT_INSUFFICIENT_PROVISIONS_FORMAT],
                        GetArmyName(creature,
                                    currentGenerator.population[i]));
                } else {
                    result += format_string((*g_generalText)[GENERAL_TEXT_CREATURES_JOIN_FORMAT],
                        currentGenerator.population[i],
                        GetArmyName(creature,
                                    currentGenerator.population[i]));
                    currentGenerator.population[i] = 0;
                }
            }

            if (result.length() > 0)
                NormalDialog(result.c_str(), NORMAL_DIALOG_DEFAULT, -1, -1,
                             -1, 0, -1, 0, -1, 0, -1, 0);
            if (!canRecruit)
                return;
        }
        GeneratorEvent(current_hero, cell, point);
    } else {
        if (currentGenerator.get_owner() == g_netLocalGamePos
            || currentGenerator.get_owner() < 0)
            AI_PurchaseCreatures(current_hero, &currentGenerator);
    }
}

// DC1653/1661 call TTextResource::operator[], as do Garden (1858/1866),
// MercenaryCamp (2303/2311) and PowerSchool (2492/2500). humanPlayer is
// bool: the DC publics for all four handlers end in PAVNewmapCell@@_N@Z.
VA(0x004a2050, 0xE4)
DC_ADDRESS(0x092d40, 0xac)
MAC_ADDRESS(0x0ad3b4, 0x224)
void advManager::DoEventDefenseTower(hero* current_hero, NewmapCell* cell,
                                     bool human_player)
{
    if (current_hero->DefenseTowerFlags & (1 << cell->m_extraInfo)) {
        if (human_player)
            NormalDialog(
                (*g_adventureEventText)[ADV_EVENT_TEXT_DEFENSE_TOWER_VISITED],
                NORMAL_DIALOG_DEFAULT, -1, -1, -1, 0, -1, 0, -1, 0, -1, 0);
    } else {
        if (human_player) {
            NormalDialog((*g_adventureEventText)[ADV_EVENT_TEXT_DEFENSE_TOWER],
                         NORMAL_DIALOG_DEFAULT, -1, -1,
                         RES_PRIMARY_SKILL_DEFENSE, 1, -1, 0, -1, 0, -1, 0);
        }
        current_hero->AdjustPrimarySkill(ePriSkillDefense, 1);
        gpGame->SetInfoFlag(DefenseTowerInfo, g_netLocalGamePos);
        current_hero->DefenseTowerFlags |= 1 << cell->m_extraInfo;
    }
}

// DC events.cpp:1677 isolates the creature-bank empty bit; the canonical
// bank record reads it.
VA(0x004a2140, 0xE8)
DC_ADDRESS(0x092dec, 0x11a)
MAC_ADDRESS(0x0ad5d8, 0x18c)
void advManager::do_event_dragon_city(hero* current_hero, NewmapCell* cell,
                                   type_point point, bool human_player)
{
    cell->SetCellVisited(current_hero->playerOwner);
    if (cell->m_creatureBankInfo.empty) {
        if (human_player) {
            NormalDialog((*g_generalText)[GENERAL_TEXT_DRAGON_CITY_EMPTIED],
                         NORMAL_DIALOG_DEFAULT, -1, -1, -1, 0, -1, 0, -1, 0,
                         -1, 0);
            return;
        }
    } else if (human_player) {
        OverrideBottomView(BVTYPE_NONE, -1);
        UpdBottomView(0, 1, 1);
        NormalDialog((*g_adventureEventText)[ADV_EVENT_TEXT_DRAGON_CITY_PROMPT],
                     NORMAL_DIALOG_YESNO, -1, -1, -1, 0, -1, 0, -1, 0, -1, 0);
        if (gpWindowManager->dialogReturn == DIALOG_RETURN_DECLINE)
            return;
    }

    if (!human_player && AI_value_of_event(current_hero, point) <= 0)
        return;
    CreatureBankEvent(current_hero, cell, "", point,
                      human_player);
}

VA(0x004a2230, 0x250)
DC_ADDRESS(0x092fa8, 0x184)
MAC_ADDRESS(0x0ad964, 0x234)
void advManager::DoEventFlotsam(hero* current_hero, NewmapCell* cell,
                                type_point point, bool human_player)
{
    switch (cell->m_extraInfo) {
    case FLOTSAM_NOTHING:
        if (human_player)
            NormalDialog(
                (*g_adventureEventText)[ADV_EVENT_TEXT_FLOTSAM_NOTHING],
                NORMAL_DIALOG_DEFAULT, -1, -1, -1, 0, -1, 0, -1, 0, -1, 0);
        break;
    case FLOTSAM_WOOD:
        if (human_player)
            NormalDialog((*g_adventureEventText)[ADV_EVENT_TEXT_FLOTSAM_WOOD],
                         NORMAL_DIALOG_DEFAULT, -1, -1, WOOD, 5, -1, 0, -1, 0,
                         -1, 0);
        current_hero->GiveResource(WOOD, 5);
        break;
    case FLOTSAM_WOOD_AND_GOLD:
        if (human_player)
            NormalDialog(
                (*g_adventureEventText)[ADV_EVENT_TEXT_FLOTSAM_WOOD_AND_GOLD],
                NORMAL_DIALOG_DEFAULT, -1, -1, WOOD, 5, GOLD, 200, -1, 0, -1,
                0);
        current_hero->GiveResource(WOOD, 5);
        current_hero->GiveResource(GOLD, 200);
        break;
    case FLOTSAM_LARGE:
        if (human_player)
            NormalDialog((*g_adventureEventText)[ADV_EVENT_TEXT_FLOTSAM_LARGE],
                         NORMAL_DIALOG_DEFAULT, -1, -1, WOOD, 10, GOLD, 500,
                         -1, 0, -1, 0);
        current_hero->GiveResource(WOOD, 10);
        current_hero->GiveResource(GOLD, 500);
        break;
    }

    EraseAndFizzle(cell, point, FIZZLE_SOUND_PICKUP);
}

VA(0x004a2480, 0x16C)
DC_ADDRESS(0x09312c, 0x16a)
MAC_ADDRESS(0x0adb98, 0x318)
void advManager::DoEventFountain(hero* currentHero, ExtraInfoUnion* cell,
                                 bool humanPlayer)
{
    cell->SetCellVisited(currentHero->playerOwner);
    if ((currentHero->flags & hero::HERO_FLAG_FOUNTAIN_LUCK_MINUS_1)
        || (currentHero->flags
            & (hero::HERO_FLAG_FOUNTAIN_LUCK_PLUS_1
               | hero::HERO_FLAG_FOUNTAIN_LUCK_PLUS_2
               | hero::HERO_FLAG_FOUNTAIN_LUCK_PLUS_3))) {
        if (humanPlayer)
            NormalDialog(
                (*g_adventureEventText)[ADV_EVENT_TEXT_FOUNTAIN_OF_FORTUNE_VISITED],
                NORMAL_DIALOG_DEFAULT, -1, -1, -1, 0, -1, 0, -1, 0, -1, 0);
        return;
    }

    if (humanPlayer) {
        if (cell->m_fountainInfo.m_luck > 0)
            NormalDialog(
                (*g_adventureEventText)[ADV_EVENT_TEXT_FOUNTAIN_OF_FORTUNE],
                NORMAL_DIALOG_DEFAULT, -1, -1, RES_GOOD_LUCK, 0, -1, 0, -1, 0,
                -1, 0);
        else
            NormalDialog(
                (*g_adventureEventText)[ADV_EVENT_TEXT_FOUNTAIN_OF_FORTUNE],
                NORMAL_DIALOG_DEFAULT, -1, -1, RES_BAD_LUCK, 0, -1, 0, -1, 0,
                -1, 0);
    }

    switch (cell->m_fountainInfo.m_luck) {
    case FOUNTAIN_LUCK_CURSED:
        currentHero->flags |= hero::HERO_FLAG_FOUNTAIN_LUCK_MINUS_1;
        break;
    case FOUNTAIN_LUCK_PLUS_1:
        currentHero->flags |= hero::HERO_FLAG_FOUNTAIN_LUCK_PLUS_1;
        break;
    case FOUNTAIN_LUCK_PLUS_2:
        currentHero->flags |= hero::HERO_FLAG_FOUNTAIN_LUCK_PLUS_2;
        break;
    case FOUNTAIN_LUCK_PLUS_3:
        currentHero->flags |= hero::HERO_FLAG_FOUNTAIN_LUCK_PLUS_3;
        break;
    }

    game* g = gpGame;
    g->SetInfoFlag(FountainOfFortuneInfo, g_netLocalGamePos);
    currentHero->luckBonus += cell->m_fountainInfo.m_luck;
}

VA(0x004a25f0, 0x113)
DC_ADDRESS(0x093298, 0xce)
MAC_ADDRESS(0x0adeb0, 0x24c)
void advManager::DoEventFountainOfYouth(hero* current_hero, NewmapCell* cell,
                                        bool human_player)
{
    if (current_hero->flags & hero::HERO_FLAG_VISITED_FOUNTAIN_OF_YOUTH) {
        if (human_player)
            NormalDialog(
                (*g_adventureEventText)[ADV_EVENT_TEXT_FOUNTAIN_OF_YOUTH_VISITED],
                NORMAL_DIALOG_DEFAULT, -1, -1, -1, 0, -1, 0, -1, 0, -1, 0);
        return;
    }
    if (human_player)
        NormalDialog((*g_adventureEventText)[ADV_EVENT_TEXT_FOUNTAIN_OF_YOUTH],
                     NORMAL_DIALOG_DEFAULT, -1, -1,
                     RES_GOOD_MORALE, 0, -1, 0, -1, 0, -1, 0);
    game* g = gpGame;
    g->SetInfoFlag(FountainOfYouthInfo, g_netLocalGamePos);
    current_hero->flags |= hero::HERO_FLAG_VISITED_FOUNTAIN_OF_YOUTH;
    current_hero->moraleBonus++;
    current_hero->maxMobility += 400;
    current_hero->currMobility += 400;
    if (human_player)
        advWindow->UpdateHeroLocators(-1, true, true);
}

VA(0x004a2710, 0xE4)
DC_ADDRESS(0x093368, 0xfc)
MAC_ADDRESS(0x0ae0fc, 0x224)
void advManager::DoEventGarden(hero* current_hero, NewmapCell* cell,
                               bool human_player)
{
    if (current_hero->GardenOfRevelationFlags & (1 << cell->m_extraInfo)) {
        if (human_player)
            NormalDialog((*g_adventureEventText)[ADV_EVENT_TEXT_GARDEN_VISITED],
                         NORMAL_DIALOG_DEFAULT, -1, -1, -1, 0, -1, 0, -1, 0,
                         -1, 0);
    } else {
        if (human_player) {
            NormalDialog((*g_adventureEventText)[ADV_EVENT_TEXT_GARDEN],
                         NORMAL_DIALOG_DEFAULT, -1, -1,
                         RES_PRIMARY_SKILL_KNOWLEDGE, 1, -1, 0, -1, 0, -1, 0);
        }
        current_hero->AdjustPrimarySkill(ePriSkillKnowledge, 1);
        gpGame->SetInfoFlag(GardenOfRevelationInfo, g_netLocalGamePos);
        current_hero->GardenOfRevelationFlags |= 1 << cell->m_extraInfo;
    }
}

// Dreamcast keeps these object visitors as named source boundaries; Mac
// retains their bodies, and retail inlines them in DispatchEvent.
DC_ADDRESS(0x091fec, 0xf4)
MAC_ADDRESS(0x0abcec, 0x138)
inline void advManager::DoEventBorderGuard(type_point point, NewmapCell* cell,
                                           unsigned char human_player)
{
    unsigned char visitedFlags =
        gpGame->GuardFlags[cell->objectIndex];
    if (visitedFlags & g_curPlayerBit) {
        if (human_player) {
            NormalDialog(
                g_adventureEventText->GetText(ADV_EVENT_TEXT_BORDER_GUARD_PROMPT),
                NORMAL_DIALOG_YESNO, -1, -1, -1, 0, -1, 0, -1, 0, -1, 0);
            if (gpWindowManager->dialogReturn != DIALOG_RETURN_ACCEPT)
                return;
        }
        EraseAndFizzle(cell, point, FIZZLE_SOUND_PICKUP);
    } else if (human_player) {
        NormalDialog(g_adventureEventText->GetText(
                         ADV_EVENT_TEXT_BORDER_GUARD_DENIED),
                     NORMAL_DIALOG_DEFAULT, -1, -1, -1, 0, -1, 0, -1, 0, -1, 0);
    }
}

// Mac's separate border-gate visitor, called by DispatchEvent; this body
// does not use point. The earlier Dreamcast build has no named body.
MAC_ADDRESS(0x0abe24, 0x9c)
void advManager::doEventBorderGate(type_point, NewmapCell* cell,
                                   unsigned char humanPlayer)
{
    if (!(gpGame->GuardFlags[cell->objectIndex]
          & g_curPlayerBit)) {
        if (humanPlayer)
            NormalDialog(
                (*g_adventureEventText)[ADV_EVENT_TEXT_BORDER_GUARD_DENIED],
                NORMAL_DIALOG_DEFAULT, -1, -1, -1, 0, -1, 0, -1, 0, -1, 0);
    }
}

DC_ADDRESS(0x0920e0, 0xa6)
MAC_ADDRESS(0x0abec0, 0x130)
inline void advManager::DoEventBorderTent(NewmapCell* cell,
                                          unsigned char human_player)
{
    if (gpGame->GuardFlags[cell->objectIndex]
        & g_curPlayerBit) {
        if (human_player)
            NormalDialog(
                g_adventureEventText->GetText(ADV_EVENT_TEXT_BORDER_TENT_VISITED),
                NORMAL_DIALOG_DEFAULT, -1, -1, -1, 0, -1, 0, -1, 0, -1, 0);
    } else {
        if (human_player)
            NormalDialog(
                g_adventureEventText->GetText(ADV_EVENT_TEXT_BORDER_TENT),
                NORMAL_DIALOG_DEFAULT, -1, -1, -1, 0, -1, 0, -1, 0, -1, 0);
        gpGame->GuardFlags[cell->objectIndex] |= g_curPlayerBit;
    }
}

DC_ADDRESS(0x092188, 0x96)
MAC_ADDRESS(0x0abff0, 0x1f0)
inline void advManager::DoEventBouy(hero* current_hero, NewmapCell* cell,
                                    unsigned char human_player)
{
    if (current_hero->flags & hero::HERO_FLAG_VISITED_BUOY) {
        if (human_player)
            NormalDialog(
                g_adventureEventText->GetText(ADV_EVENT_TEXT_BUOY_VISITED),
                NORMAL_DIALOG_DEFAULT, -1, -1, -1, 0, -1, 0, -1, 0, -1, 0);
    } else {
        current_hero->flags |= hero::HERO_FLAG_VISITED_BUOY;
        current_hero->moraleBonus += 1;
        gpGame->SetInfoFlag(BuoyInfo, g_netLocalGamePos);
        if (human_player)
            NormalDialog(g_adventureEventText->GetText(
                             ADV_EVENT_TEXT_BUOY),
                         NORMAL_DIALOG_DEFAULT, -1, -1,
                         RES_GOOD_MORALE, 0, -1, 0, -1, 0, -1, 0);
    }
}

DC_ADDRESS(0x092220, 0xc8)
MAC_ADDRESS(0x0ac1e0, 0x1fc)
inline void advManager::DoEventCloverField(hero* current_hero,
                                           NewmapCell* cell,
                                           unsigned char human_player)
{
    if (current_hero->flags & hero::HERO_FLAG_VISITED_CLOVER_FIELD) {
        if (human_player)
            NormalDialog(
                g_adventureEventText->GetText(ADV_EVENT_TEXT_CLOVER_FIELD_VISITED),
                NORMAL_DIALOG_DEFAULT, -1, -1, -1, 0, -1, 0, -1, 0, -1, 0);
    } else {
        current_hero->flags |= hero::HERO_FLAG_VISITED_CLOVER_FIELD;
        gpGame->SetInfoFlag(CloverFieldInfo, g_netLocalGamePos);
        current_hero->luckBonus += 2;
        current_hero->currMobility = 0;
        if (human_player)
            NormalDialog(g_adventureEventText->GetText(
                             ADV_EVENT_TEXT_CLOVER_FIELD),
                         NORMAL_DIALOG_DEFAULT, -1, -1,
                         RES_GOOD_LUCK, 0, -1, 0, -1, 0, -1, 0);
    }
}

DC_ADDRESS(0x092f08, 0x9e)
MAC_ADDRESS(0x0ad764, 0x200)
inline void advManager::DoEventFaerieRing(hero* current_hero,
                                          NewmapCell* cell,
                                          unsigned char human_player)
{
    if (current_hero->flags & hero::HERO_FLAG_VISITED_FAERIE_RING) {
        if (human_player)
            NormalDialog(
                g_adventureEventText->GetText(ADV_EVENT_TEXT_FAERIE_RING_VISITED),
                NORMAL_DIALOG_DEFAULT, -1, -1, -1, 0, -1, 0, -1, 0, -1, 0);
    } else {
        if (human_player)
            NormalDialog(g_adventureEventText->GetText(
                             ADV_EVENT_TEXT_FAERIE_RING),
                         NORMAL_DIALOG_DEFAULT, -1, -1,
                         RES_GOOD_LUCK, 0, -1, 0, -1, 0, -1, 0);
        current_hero->flags |= hero::HERO_FLAG_VISITED_FAERIE_RING;
        gpGame->SetInfoFlag(FaerieRingInfo, g_netLocalGamePos);
        current_hero->luckBonus += 1;
    }
}

// Original ??Rspell_level_order@@QBA_NW4SpellID@@0@Z proves bool output,
// enum operands and the const member qualifier.
VA(0x004b0000, 0x8A)  // retained comparator
DC_ADDRESS(0x09cdc0, 0x48)
inline bool spell_level_order::operator()(ESpellId first,
                                          ESpellId second) const
{
    if (akSpellTraits[first].m_level == akSpellTraits[second].m_level)
        return strcmp(akSpellTraits[first].m_name,
                      akSpellTraits[second].m_name) < 0;
    return akSpellTraits[first].m_level > akSpellTraits[second].m_level;
}

// The two events.obj/philai.obj helpers this handler needs. 0x4a2940 is
// exchange_spells (dc 0x93464), the ONE events.obj row the Dreamcast
// xref graph gives do_event_hero as a bsr call, and retail reaches it as
// a /Gr fastcall with the two heroes in ecx and edx. 0x525dc0 is
// AI_friendly_hero_meeting (philai.obj, dc 0x10e678) - do_event_hero's
// only philai callee, taking the same pair in the same registers, and it
// is the AI's alternative to the human's HeroSwap on the very same
// branch. Declared file locally, the AI_approximate_strength precedent.
static void exchange_spells(hero* first_hero, hero* second_hero);
void AI_friendly_hero_meeting(hero* current_hero, hero* otherHero);

// game::GetHero is inlined at the top - its `-1` arm gives the null hero
// the cell can carry - and so is game::OnSameTeam.

// The town test passes the point's three coordinates separately to
// GetTownId.
VA(0x004a2800, 0x13F)
DC_ADDRESS(0x0939bc, 0x15a)
MAC_ADDRESS(0x0aeab8, 0x1c0)
void advManager::do_event_hero(hero* current_hero, NewmapCell* cell,
                             type_point point, bool human_player)
{
    DemobilizeCurrHero(false, true);

    hero* target_hero = gpGame->GetHero(cell->m_extraInfo);
    if (human_player || target_hero->belongs_to_human()) {
        gpMouseManager->SetPointer(ADV_ARROW_POINTER, mouseManager::ADVENTURE_SET);
        gpMouseManager->ShowPointer(true);
    }

    if (gpGame->OnSameTeam(target_hero->playerOwner, g_netLocalGamePos)) {
        exchange_spells(current_hero, target_hero);
        if (human_player)
            HeroSwap(current_hero, target_hero);
        else
            AI_friendly_hero_meeting(current_hero, target_hero);
        return;
    }

    if (gpGame->GetTownId(point.x, point.y, point.z) >= 0) {
        TownEvent(cell, point, human_player);
        return;
    }

    DoCombat(point, current_hero, &current_hero->heroArmy, target_hero->playerOwner, NULL,
             target_hero, &target_hero->heroArmy, -1, true, false);
}

// E:\gamedcs\events.cpp:1898. Allied heroes exchange every spell the other
// can learn through Scholar. Dreamcast supplies the original helper, local
// inventory and scope order; retail proves the Complete limits, dialog rows
// and asymmetric seven-icon packing policy. Both builds put the two transfer
// directions under an exclusive spell-ownership if/else and reload the first
// hero's Scholar level for the dialog icon after swapping heroes.
// DC calls min at lines 1913/1915 and appends spells with push_back.
// DC 1900 uses signed-char std::max's operand-reference selector, unlike
// the by-value includes.h min/max wrappers used at the later sites. Retail
// 0x4a2969..0x4a298b selects between promoted four-byte copies; retain the
// Complete mastery domain through the canonical cppMax selector instead of
// adding wrapper-owned copies. This recovers 91.2712 -> 97.19% Windows.
// DC 1979-2019 builds the message with operator+=.
// DC's local records retain enum SpellID vectors and loop variable; use the
// canonical ESpellId domain through their comparator and sort instantiations.
// Exact with hero's bool spell tables: retail repeats the first hero's
// ownership test in the else arm (0x4a2a8c) and loads the second hero's
// flag separately in each arm; over byte tables compared `!= 0` VC6 folds
// that test and hoists the load (99.24%). Both builds destroy
// format_string's temporary at expression end; do not extend its lifetime.
VA(0x004a2940, 0x85C)
DC_ADDRESS(0x093464, 0x556)
MAC_ADDRESS(0x0ae320, 0x6dc)  // anchor-callee from do_event_hero + full retail semantics
static void exchange_spells(hero* first_hero, hero* second_hero)
{
    const int magicScholarLevel = cppMax(
        first_hero->get_secondary_skill(eSecSkillMagicScholar),
        second_hero->get_secondary_skill(eSecSkillMagicScholar));
    std::vector<ESpellId> spellsLearned;
    std::vector<ESpellId> spellsTaught;
    ESpellId spell;

    if (first_hero->get_secondary_skill(eSecSkillMagicScholar)
        < second_hero->get_secondary_skill(eSecSkillMagicScholar))
        std::swap(first_hero, second_hero);

    if (magicScholarLevel > 0
        && first_hero->IsWieldingArtifact(eArtifactSpellbook)
        && second_hero->IsWieldingArtifact(eArtifactSpellbook)) {
        const int firstSpellLevel = min(
            magicScholarLevel + 1,
            first_hero->get_secondary_skill(eSecSkillWisdom) + 2);
        const int secondSpellLevel = min(
            magicScholarLevel + 1,
            second_hero->get_secondary_skill(eSecSkillWisdom) + 2);

        for (spell = eSpellSummonBoat; spell < kNumSpells;
             spell = static_cast<ESpellId>(spell + 1)) {
            if (first_hero->is_in_spellbook(spell)) {
                if (!second_hero->is_in_spellbook(spell)
                    && akSpellTraits[spell].m_level <= secondSpellLevel) {
                    second_hero->AddSpell(spell);
                    if (g_currentPlayer->IsLocalHuman())
                        spellsTaught.push_back(spell);
                }
            } else if (second_hero->is_in_spellbook(spell)) {
                if (!first_hero->is_in_spellbook(spell)
                    && akSpellTraits[spell].m_level <= firstSpellLevel) {
                    first_hero->AddSpell(spell);
                    if (g_currentPlayer->IsLocalHuman())
                        spellsLearned.push_back(spell);
                }
            }
        }
    }

    if (spellsLearned.size() + spellsTaught.size() == 0)
        return;

    std::string msg;
    std::vector<type_dialog_resource> spellsExchanged;
    type_dialog_resource spellInfo;

    msg = format_string((*g_generalText)[GENERAL_TEXT_SCHOLAR_MAGIC_INTRO_FORMAT], first_hero->name);
    spellInfo.resource = RES_SECONDARY_SKILL;
    spellInfo.qualifier = eSecSkillMagicScholar * 3
                           + first_hero->get_secondary_skill(eSecSkillMagicScholar) + 2;
    spellsExchanged.push_back(spellInfo);

    std::sort(spellsLearned.begin(), spellsLearned.end(),
              spell_level_order());
    std::sort(spellsTaught.begin(), spellsTaught.end(),
              spell_level_order());

    const int learnedIconCount = max(
        4, 7 - static_cast<int>(spellsTaught.size()));
    const int taughtIconCount = max(
        3, 7 - static_cast<int>(spellsLearned.size()));

    if (spellsLearned.size() > 0) {
        msg += (*g_generalText)[GENERAL_TEXT_LEARNS_FRAGMENT];
        for (int i = 0; i < spellsLearned.size(); i++) {
            if (i < learnedIconCount) {
                spellInfo.resource = RES_SPELL;
                spellInfo.qualifier = spellsLearned[i];
                spellsExchanged.push_back(spellInfo);
            }
            if (i > 0) {
                if (i == spellsLearned.size() - 1)
                    msg += (*g_generalText)[GENERAL_TEXT_LIST_AND];
                else
                    msg += DATA_COMPGEN(0x0066032c, listSeparator, ", ");
            }
            msg += akSpellTraits[spellsLearned[i]].m_name;
        }
        msg += format_string((*g_generalText)[GENERAL_TEXT_FROM_HERO_FORMAT], second_hero->name);
    }

    if (spellsTaught.size() > 0) {
        if (spellsLearned.size() > 0) {
            msg += DATA_COMPGEN(0x00660db4, commaText, ",");
            msg += (*g_generalText)[GENERAL_TEXT_LIST_AND];
        }
        msg += (*g_generalText)[GENERAL_TEXT_TEACHES_FRAGMENT];
        for (int i = 0; i < spellsTaught.size(); i++) {
            if (i < taughtIconCount) {
                spellInfo.resource = RES_SPELL;
                spellInfo.qualifier = spellsTaught[i];
                spellsExchanged.push_back(spellInfo);
            }
            if (i > 0) {
                if (i == spellsTaught.size() - 1)
                    msg += (*g_generalText)[GENERAL_TEXT_LIST_AND];
                else
                    msg += DATA_COMPGEN(0x0066032c, listSeparator, ", ");
            }
            msg += akSpellTraits[spellsTaught[i]].m_name;
        }
        msg += format_string((*g_generalText)[GENERAL_TEXT_TO_HERO_FORMAT], second_hero->name);
    }

    msg += DATA_COMPGEN(0x006603ec, saveExtensionDot, ".");
    extended_dialog(msg.c_str(), spellsExchanged, -1, -1, 0);
}

// GetLeanToAmount is decorated `short`.
VA(0x004a31a0, 0xDF)
DC_ADDRESS(0x093b18, 0xde)
MAC_ADDRESS(0x0aec78, 0x170)
void advManager::DoEventLeanTo(hero* currentHero, ExtraInfoUnion* cell,
                               bool humanPlayer)
{
    short itemId = cell->GetItemId();
    short amount = cell->GetLeanToAmount();

    if (amount == 0) {
        if (humanPlayer)
            NormalDialog((*g_adventureEventText)[ADV_EVENT_TEXT_LEAN_TO_EMPTY],
                         NORMAL_DIALOG_DEFAULT, -1, -1, -1, 0, -1, 0, -1, 0,
                         -1, 0);
        g_currentPlayer->LeanToFlags |= 1 << itemId;
    } else {
        int resource = cell->GetLeanToResource();
        if (humanPlayer)
            NormalDialog((*g_adventureEventText)[ADV_EVENT_TEXT_LEAN_TO],
                         NORMAL_DIALOG_DEFAULT, -1, -1, resource, amount, -1, 0,
                         -1, 0, -1, 0);
        currentHero->GiveResource(resource, amount);
        cell->SetLeanTo(itemId, 0, 0);
        g_currentPlayer->LeanToFlags |= 1 << itemId;
    }
}

VA(0x004a3280, 0x15C)
DC_ADDRESS(0x093bf8, 0x13a)
MAC_ADDRESS(0x0aede8, 0x2ac)
void advManager::DoEventLibrary(hero* current_hero, NewmapCell* cell,
                                bool human_player)
{
    unsigned long visit = 1 << cell->m_extraInfo;

    if (current_hero->LibraryFlags & visit) {
        if (human_player)
            NormalDialog(
                (*g_adventureEventText)[ADV_EVENT_TEXT_LIBRARY_VISITED],
                NORMAL_DIALOG_DEFAULT, -1, -1, -1, 0, -1, 0, -1, 0, -1, 0);
        return;
    }
    if (current_hero->Level
        + current_hero->get_secondary_skill(eSecSkillDiplomacy) * 2 >= 10) {
        if (human_player)
            NormalDialog((*g_adventureEventText)[ADV_EVENT_TEXT_LIBRARY],
                         NORMAL_DIALOG_DEFAULT, -1, -1, -1, 0, -1, 0, -1, 0,
                         -1, 0);
        current_hero->AdjustPrimarySkill(ePriSkillAttack, 2);
        current_hero->AdjustPrimarySkill(ePriSkillDefense, 2);
        current_hero->AdjustPrimarySkill(ePriSkillKnowledge, 2);
        current_hero->AdjustPrimarySkill(ePriSkillPower, 2);
        game* g = gpGame;
        g->SetInfoFlag(LibraryInfo, g_netLocalGamePos);
        current_hero->LibraryFlags |= visit;
        return;
    }
    if (human_player)
        NormalDialog((*g_adventureEventText)[ADV_EVENT_TEXT_LIBRARY_UNWORTHY],
                     NORMAL_DIALOG_DEFAULT, -1, -1, -1, 0, -1, 0, -1, 0, -1, 0);
}

TPrimarySkill AI_ChooseMagicSkill(hero* current_hero);

// `game* g = gpGame;` is spelled out, as in the war school.
VA(0x004a33e0, 0x1AD)
DC_ADDRESS(0x093db0, 0x1bc)
MAC_ADDRESS(0x0af1a8, 0x330)
void advManager::DoEventMagicSchool(hero* current_hero, NewmapCell* cell,
                                    type_point point, bool human_player)
{
    if (current_hero->MagicSchoolFlags & (1 << cell->m_extraInfo)) {
        if (human_player)
            NormalDialog(
                (*g_adventureEventText)[ADV_EVENT_TEXT_MAGIC_SCHOOL_VISITED],
                NORMAL_DIALOG_DEFAULT, -1, -1, -1, 0, -1, 0, -1, 0, -1, 0);
        return;
    }

    game* g = gpGame;
    g->SetInfoFlag(MagicSchoolInfo, g_netLocalGamePos);
    if (g_currentPlayer->resources[GOLD] < 1000) {
        if (human_player)
            NormalDialog(
                (*g_adventureEventText)[ADV_EVENT_TEXT_MAGIC_SCHOOL_NO_GOLD],
                NORMAL_DIALOG_DEFAULT, -1, -1, -1, 0, -1, 0, -1, 0, -1, 0);
        return;
    }

    TPrimarySkill skill = ePriSkillPower;
    if (human_player) {
        OverrideBottomView(BVTYPE_NONE, -1);
        UpdBottomView(0, 1, 1);
        NormalDialog(
            (*g_adventureEventText)[ADV_EVENT_TEXT_MAGIC_SCHOOL_CHOOSE],
            NORMAL_DIALOG_CHOOSE_OPTIONAL, -1, -1, RES_PRIMARY_SKILL_POWER, 1,
            RES_PRIMARY_SKILL_KNOWLEDGE, 1, -1, 0, -1, 0);
        switch (gpWindowManager->dialogReturn) {
        case DIALOG_RETURN_CANCEL:
            return;
        case DIALOG_RETURN_CHOICE_1:
            skill = ePriSkillPower;
            break;
        case DIALOG_RETURN_CHOICE_2:
            skill = ePriSkillKnowledge;
            break;
        }
    } else {
        if (AI_value_of_event(current_hero, point) <= 0)
            return;
        skill = AI_ChooseMagicSkill(current_hero);
    }

    current_hero->AdjustPrimarySkill(skill, 1);
    current_hero->MagicSchoolFlags |= 1 << cell->m_extraInfo;
    g_currentPlayer->resources[GOLD] -= 1000;
}

VA(0x004a3590, 0x19C)
DC_ADDRESS(0x093f6c, 0x11c)
MAC_ADDRESS(0x0af4d8, 0x330)
void advManager::DoEventMagicSpring(hero* currentHero, ExtraInfoUnion* cell,
                                    bool humanPlayer)
{
    game* g = gpGame;
    g->SetInfoFlag(MagicSpringInfo, g_netLocalGamePos);
    short itemId = cell->GetItemId();
    g_currentPlayer->MagicSpringFlags |= 1 << itemId;

    if (!cell->MagicSpringIsFull()) {
        if (humanPlayer)
            NormalDialog(
                (*g_adventureEventText)[ADV_EVENT_TEXT_MAGIC_SPRING_EMPTY],
                NORMAL_DIALOG_DEFAULT, -1, -1, -1, 0, -1, 0, -1, 0, -1, 0);
        return;
    }

    int cap = currentHero->GetMaxMana() * 2;
    if (currentHero->mana >= cap) {
        if (humanPlayer)
            NormalDialog(
                (*g_adventureEventText)[ADV_EVENT_TEXT_MAGIC_SPRING_NO_ROOM],
                NORMAL_DIALOG_DEFAULT, -1, -1, -1, 0, -1, 0, -1, 0, -1, 0);
    } else {
        if (humanPlayer)
            NormalDialog((*g_adventureEventText)[ADV_EVENT_TEXT_MAGIC_SPRING],
                         NORMAL_DIALOG_DEFAULT, -1, -1, -1, 0, -1, 0, -1, 0,
                         -1, 0);
        currentHero->mana = cap;
        cell->FillMagicSpring(false);
    }
    if (humanPlayer)
        advWindow->UpdateHeroLocators(-1, true, true);
    UpdBottomView(1, 1, 1);
}

VA(0x004a3730, 0x17E)
DC_ADDRESS(0x094088, 0x140)
MAC_ADDRESS(0x0af808, 0x304)
void advManager::DoEventMagicWell(hero* currentHero, ExtraInfoUnion* cell,
                                  bool humanPlayer)
{
    if (currentHero->flags & hero::HERO_FLAG_VISITED_MAGIC_WELL) {
        if (humanPlayer)
            NormalDialog(
                (*g_adventureEventText)[ADV_EVENT_TEXT_MAGIC_WELL_VISITED],
                NORMAL_DIALOG_DEFAULT, -1, -1, -1, 0, -1, 0, -1, 0, -1, 0);
        return;
    }

    cell->m_value = 0;
    int cap = currentHero->GetMaxMana();
    if (currentHero->mana >= cap) {
        if (humanPlayer)
            NormalDialog(
                (*g_adventureEventText)[ADV_EVENT_TEXT_MAGIC_WELL_NO_ROOM],
                NORMAL_DIALOG_DEFAULT, -1, -1, -1, 0, -1, 0, -1, 0, -1, 0);
    } else {
        if (humanPlayer)
            NormalDialog((*g_adventureEventText)[ADV_EVENT_TEXT_MAGIC_WELL],
                         NORMAL_DIALOG_DEFAULT, -1, -1, -1, 0, -1, 0, -1, 0,
                         -1, 0);
        currentHero->mana = cap;
        currentHero->flags |= hero::HERO_FLAG_VISITED_MAGIC_WELL;
    }
    game* g = gpGame;
    g->SetInfoFlag(MagicWellInfo, g_netLocalGamePos);
    if (humanPlayer)
        advWindow->UpdateHeroLocators(-1, true, true);
    UpdBottomView(1, 1, 1);
}

VA(0x004a38b0, 0xE4)
DC_ADDRESS(0x0941c8, 0xac)
MAC_ADDRESS(0x0afb0c, 0x224)
void advManager::DoEventMercenaryCamp(hero* current_hero, NewmapCell* cell,
                                      bool human_player)
{
    if (current_hero->MercCampFlags & (1 << cell->m_extraInfo)) {
        if (human_player)
            NormalDialog(
                (*g_adventureEventText)[ADV_EVENT_TEXT_MERC_CAMP_VISITED],
                NORMAL_DIALOG_DEFAULT, -1, -1, -1, 0, -1, 0, -1, 0, -1, 0);
    } else {
        if (human_player) {
            NormalDialog((*g_adventureEventText)[ADV_EVENT_TEXT_MERC_CAMP],
                         NORMAL_DIALOG_DEFAULT, -1, -1,
                         RES_PRIMARY_SKILL_ATTACK, 1, -1, 0, -1, 0, -1, 0);
        }
        current_hero->AdjustPrimarySkill(ePriSkillAttack, 1);
        gpGame->SetInfoFlag(MercCampInfo, g_netLocalGamePos);
        current_hero->MercCampFlags |= 1 << cell->m_extraInfo;
    }
}

void do_monster_join_dialog(hero* inHero, armyGroup* monsters, int flag);

VA(0x004a39a0, 0x21D)
DC_ADDRESS(0x094314, 0x1c0)
MAC_ADDRESS(0x0aff30, 0x368)
void advManager::DoEventMine(NewmapCell* cell, hero* current_hero,
                             type_point point, bool human)
{
    mine* currentMine = gpGame->GetMine(cell->m_extraInfo);
    if (gpGame->OnSameTeam(currentMine->playerOwner, g_netLocalGamePos)) {
        if (currentMine->playerOwner == g_netLocalGamePos && human)
            do_monster_join_dialog(current_hero, &currentMine->m_guards, 1);
        return;
    }

    if (currentMine->m_guards.HasCreatures()) {
        if (human) {
            OverrideBottomView(BVTYPE_NONE, -1);
            UpdBottomView(0, 1, 1);
            if (currentMine->playerOwner < 0)
                NormalDialog(
                    (*g_adventureEventText)[ADV_EVENT_TEXT_MINE_GUARDED_PROMPT],
                    NORMAL_DIALOG_YESNO, -1, -1, -1, 0, -1, 0, -1, 0, -1, 0);
            else
                NormalDialog(
                    (*g_adventureEventText)[ADV_EVENT_TEXT_MINE_DEFENDED_PROMPT],
                    NORMAL_DIALOG_YESNO, -1, -1, -1, 0, -1, 0, -1, 0, -1, 0);
            if (gpWindowManager->dialogReturn != DIALOG_RETURN_ACCEPT)
                return;
        } else if (AI_value_of_event(current_hero, point) <= 0) {
            return;
        }

        if (currentMine->playerOwner < 0
            && currentMine->m_guards.GetNumArmies() == 1) {
            int guardCount = currentMine->m_guards.numTroops[0];
            if (CombatMonsterEvent(
                    current_hero, currentMine->m_guards.armies[0],
                    &guardCount, cell, point,
                    eCreatureNone, 0, 0,
                    eCreatureNone, 0, 0)) {
                currentMine->m_guards.numTroops[0] = guardCount;
                return;
            }
            currentMine->m_guards.Initialize();
            if (human)
                NormalDialog(
                    (*g_adventureEventText)[ADV_EVENT_TEXT_MINE_CLEARED],
                    NORMAL_DIALOG_DEFAULT, -1, -1, -1, 0, -1, 0, -1, 0, -1, 0);
        } else if (DoCombat(point, current_hero, &current_hero->heroArmy,
                            currentMine->playerOwner, NULL, NULL,
                            &currentMine->m_guards, -1, true, false)) {
            return;
        }
        current_hero->restore_cell();
    }

    if (human)
        NormalDialog(gMineEventText[currentMine->type],
                     NORMAL_DIALOG_DEFAULT, -1, -1, currentMine->type,
                     -gMineCharacteristics[currentMine->type], -1, 0, -1, 0,
                     -1, 0);
    gpGame->ClaimMine(cell->m_extraInfo, g_netLocalGamePos, const_normal_action);
}

VA(0x004a3bc0, 0xDC)
DC_ADDRESS(0x0944d4, 0xc8)
MAC_ADDRESS(0x0b0298, 0x168)
void advManager::DoEventMysticalGarden(hero* currentHero, ExtraInfoUnion* cell,
                                       bool humanPlayer)
{
    // Retail records the visit before the empty-garden branch; Dreamcast's
    // GetItemId call follows GiveResource on the reward path instead.
    short itemId = cell->GetItemId();
    EGameResource resource = cell->GetGardenResource();
    g_currentPlayer->MysticalGardenFlags |= 1 << itemId;

    if (!cell->GardenIsFull()) {
        if (humanPlayer)
            NormalDialog(
                (*g_adventureEventText)[ADV_EVENT_TEXT_MYSTICAL_GARDEN_EMPTY],
                NORMAL_DIALOG_DEFAULT, -1, -1, -1, 0, -1, 0, -1, 0, -1, 0);
        return;
    }

    short amount = resource == GOLD ? 500 : 5;
    if (humanPlayer)
        NormalDialog((*g_adventureEventText)[ADV_EVENT_TEXT_MYSTICAL_GARDEN],
                     NORMAL_DIALOG_DEFAULT, -1, -1, resource, amount, -1, 0,
                     -1, 0, -1, 0);
    currentHero->GiveResource(resource, amount);
    cell->SetGardenEmpty();
}

VA(0x004a3ca0, 0x11C)
DC_ADDRESS(0x09459c, 0x116)
MAC_ADDRESS(0x0b0400, 0x24c)
void advManager::DoEventOasis(hero* current_hero, NewmapCell* cell,
                              bool human_player)
{
    if (current_hero->flags & hero::HERO_FLAG_VISITED_OASIS) {
        if (human_player)
            NormalDialog((*g_adventureEventText)[ADV_EVENT_TEXT_OASIS_VISITED],
                         NORMAL_DIALOG_DEFAULT, -1, -1, -1, 0, -1, 0, -1, 0,
                         -1, 0);
        return;
    }
    if (human_player)
        NormalDialog((*g_adventureEventText)[ADV_EVENT_TEXT_OASIS],
                     NORMAL_DIALOG_DEFAULT, -1, -1,
                     RES_GOOD_MORALE, 0, -1, 0, -1, 0, -1, 0);
    current_hero->flags |= hero::HERO_FLAG_VISITED_OASIS;
    game* g = gpGame;
    g->SetInfoFlag(OasisInfo, g_netLocalGamePos);
    current_hero->moraleBonus++;
    current_hero->maxMobility += 800;
    current_hero->currMobility += 800;
    if (human_player)
        advWindow->UpdateHeroLocators(-1, true, true);
}

VA(0x004a3dc0, 0xE4)
DC_ADDRESS(0x0946b4, 0xac)
MAC_ADDRESS(0x0b064c, 0x224)
void advManager::DoEventPowerSchool(hero* current_hero, NewmapCell* cell,
                                    bool human_player)
{
    if (current_hero->PowerSchoolFlags & (1 << cell->m_extraInfo)) {
        if (human_player)
            NormalDialog(
                (*g_adventureEventText)[ADV_EVENT_TEXT_POWER_SCHOOL_VISITED],
                NORMAL_DIALOG_DEFAULT, -1, -1, -1, 0, -1, 0, -1, 0, -1, 0);
    } else {
        if (human_player) {
            NormalDialog((*g_adventureEventText)[ADV_EVENT_TEXT_POWER_SCHOOL],
                         NORMAL_DIALOG_DEFAULT, -1, -1,
                         RES_PRIMARY_SKILL_POWER, 1, -1, 0, -1, 0, -1, 0);
        }
        current_hero->AdjustPrimarySkill(ePriSkillPower, 1);
        gpGame->SetInfoFlag(PowerSchoolInfo, g_netLocalGamePos);
        current_hero->PowerSchoolFlags |= 1 << cell->m_extraInfo;
    }
}

VA(0x004a3eb0, 0x376)
DC_ADDRESS(0x094760, 0x280)
MAC_ADDRESS(0x0b0870, 0x348)
void advManager::DoEventPrison(hero* current_hero, NewmapCell* cell,
                               type_point point, bool human_player)
{
    int heroID = cell->m_extraInfo;
    if (gpGame->heroAllocInfo[heroID]
            != hero::HERO_AVAILABILITY_PRISON) {
        if (human_player)
            NormalDialog((*g_adventureEventText)[ADV_EVENT_TEXT_PRISON_EMPTY],
                         NORMAL_DIALOG_DEFAULT, -1, -1, -1, 0, -1, 0, -1, 0,
                         -1, 0);
        EraseAndFizzle(cell, point, FIZZLE_SOUND_PICKUP);
        return;
    }

    if (g_currentPlayer->numHeroes >= playerData::HERO_SLOT_COUNT) {
        if (human_player)
            NormalDialog(
                (*g_adventureEventText)[ADV_EVENT_TEXT_PRISON_HERO_LIMIT],
                NORMAL_DIALOG_DEFAULT, -1, -1, -1, 0, -1, 0, -1, 0, -1, 0);
        return;
    }

    if (human_player)
        NormalDialog((*g_adventureEventText)[ADV_EVENT_TEXT_PRISON_RESCUE],
                     NORMAL_DIALOG_DEFAULT, -1, -1, -1, 0, -1, 0, -1, 0, -1, 0);

    unsigned char oldColorCycling = ColorCyclingEnabled;
    ColorCyclingEnabled = 0;
    unsigned char oldAnimCtrPaused = animCtrPaused;
    animCtrPaused = 1;
    CompleteDraw(false);
    UpdateScreen(0, 0);
    EraseObj(cell, point, true);

    // The hero pool is indexed directly, with no getHero sentinel guard.
    hero* prisoner = &gpGame->heroPool[heroID];
    gpGame->record_show_hero(prisoner, current_hero->playerOwner, point, 0);
    prisoner->playerOwner = current_hero->playerOwner;
    gpGame->heroAllocInfo[heroID] = current_hero->playerOwner;
    gpGame->m_heroPoolMap[heroID][current_hero->playerOwner] = true;
    g_currentPlayer->heroes[g_currentPlayer->numHeroes] =
        static_cast<THeroID>(heroID);
    ++g_currentPlayer->numHeroes;
    prisoner->mapX = point.x;
    prisoner->mapY = point.y;
    prisoner->mapZ = point.z;
    prisoner->flags = 0;
    prisoner->facing = MAP_DIRECTION_EAST;
    prisoner->currMobility = prisoner->GetMobility();
    prisoner->maxMobility = prisoner->currMobility;
    cell->is_trigger = 0;
    cell->m_typeValue = 0;
    prisoner->obscure_cell();

    FizzleCenter(FIZZLE_SOUND_PICKUP);
    animCtrPaused = oldAnimCtrPaused;
    ColorCyclingEnabled = oldColorCycling;

    CMCRecruitHero change(heroID, point, g_netLocalGamePos);
    SendMapChange(&change);
    advWindow->UpdateHeroLocators(-1, true, true);
}

// The spell is written back BEFORE the hero is asked whether he can carry
// it: set_pyramid clears the guarded bit and re-stamps the same spell in
// one masked read-modify-write, and every later arm reads the local copy.
VA(0x004a4230, 0x28A)
DC_ADDRESS(0x0949e0, 0x2ac)
MAC_ADDRESS(0x0b0bb8, 0x368)
void advManager::do_event_pyramid(hero* current_hero, NewmapCell* cell,
                                type_point point, bool human_player)
{
    if (human_player) {
        OverrideBottomView(BVTYPE_NONE, -1);
        UpdBottomView(0, 1, 1);
        NormalDialog(g_adventureEventText->GetText(
                         ADV_EVENT_TEXT_PYRAMID_PROMPT),
                     NORMAL_DIALOG_YESNO, -1, -1, -1, 0, -1, 0, -1, 0, -1, 0);
        if (gpWindowManager->dialogReturn == DIALOG_RETURN_DECLINE)
            return;
    } else if (AI_value_of_event(current_hero, point) <= 0) {
        return;
    }

    cell->SetCellVisited(current_hero->playerOwner);
    if (!cell->pyramid_is_guarded()) {
        if (human_player)
            NormalDialog(g_adventureEventText->GetText(
                             ADV_EVENT_TEXT_PYRAMID_ROBBED),
                         NORMAL_DIALOG_DEFAULT, -1, -1,
                         RES_BAD_LUCK, 0, RES_BAD_LUCK, 0, -1, 0, -1, 0);
        if (!(current_hero->flags & hero::HERO_FLAG_EMPTY_PYRAMID)) {
            current_hero->flags |= hero::HERO_FLAG_EMPTY_PYRAMID;
            current_hero->luckBonus -= 2;
        }
        return;
    }

    int goldGolems = 40;
    if (CombatMonsterEvent(current_hero, eCreatureGoldGolem, &goldGolems, cell, point,
                           eCreatureDiamondGolem, 20, 2,
                           eCreatureNone, 0, 0))
        return;
    current_hero->CheckLevel();

    ESpellId spell = cell->get_pyramid_spell();
    char text[500];
    sprintf(text, DATA_COMPGEN(0x00677750, quotedNameFormat, "%s'%s'."),
            g_adventureEventText->GetText(ADV_EVENT_TEXT_PYRAMID_SPELL_PREFIX),
            akSpellTraits[spell].m_name);
    cell->set_pyramid(false, ESpellId(spell));

    if (!current_hero->IsWieldingArtifact(eArtifactSpellbook)) {
        if (human_player) {
            strcat(text, g_adventureEventText->GetText(
                              ADV_EVENT_TEXT_PYRAMID_NO_SPELLBOOK_SUFFIX));
            NormalDialog(text, NORMAL_DIALOG_DEFAULT, -1, -1, -1, 0, -1, 0,
                         -1, 0, -1, 0);
        }
    } else if (akSpellTraits[spell].m_level
               > current_hero->get_secondary_skill(eSecSkillWisdom) + 2) {
        if (human_player) {
            strcat(text, g_adventureEventText->GetText(
                              ADV_EVENT_TEXT_PYRAMID_NO_WISDOM_SUFFIX));
            NormalDialog(text, NORMAL_DIALOG_DEFAULT, -1, -1, -1, 0, -1, 0,
                         -1, 0, -1, 0);
        }
    } else {
        current_hero->AddSpell(spell);
        if (human_player)
            NormalDialog(text, NORMAL_DIALOG_DEFAULT, -1, -1, RES_SPELL, spell,
                         -1, 0, -1, 0, -1, 0);
    }
}

// The visit bit is one named mask expression, reused for the write-back.
VA(0x004a44c0, 0x136)
DC_ADDRESS(0x094c8c, 0xf6)
MAC_ADDRESS(0x0b0f20, 0x280)
void advManager::DoEventRallyFlag(hero* current_hero, NewmapCell* cell,
                                  bool human_player)
{
    if (current_hero->flags & hero::HERO_FLAG_VISITED_RALLY_FLAG) {
        if (human_player)
            NormalDialog(
                (*g_adventureEventText)[ADV_EVENT_TEXT_RALLY_FLAG_VISITED],
                NORMAL_DIALOG_DEFAULT, -1, -1, -1, 0, -1, 0, -1, 0, -1, 0);
        return;
    }
    if (human_player)
        NormalDialog((*g_adventureEventText)[ADV_EVENT_TEXT_RALLY_FLAG],
                     NORMAL_DIALOG_DEFAULT, -1, -1,
                     RES_GOOD_MORALE, 0, RES_GOOD_LUCK, 0, -1, 0, -1, 0);
    current_hero->flags |= hero::HERO_FLAG_VISITED_RALLY_FLAG;
    game* g = gpGame;
    g->SetInfoFlag(RallyFlagInfo, g_netLocalGamePos);
    current_hero->moraleBonus++;
    current_hero->luckBonus++;
    current_hero->maxMobility += 400;
    current_hero->currMobility += 400;
    advWindow->UpdateHeroLocators(-1, false, false);
    if (human_player)
        advWindow->UpdateHeroLocators(-1, true, true);
    UpdBottomView(1, 1, 1);
}

void AI_RecruitRefugees(hero* currentHero, TCreatureType type, short* number);

VA(0x004a4600, 0x17C)
DC_ADDRESS(0x094d84, 0x11e)
MAC_ADDRESS(0x0b11a0, 0x194)
void advManager::DoEventRefugeeCamp(hero* current_hero, NewmapCell* cell,
                                    bool human_player)
{
    if (!human_player) {
        if (cell->m_extraInfo == 0)
            return;
    } else {
        if (cell->m_extraInfo == 0) {
            sprintf(gText,
                    (*g_adventureEventText)[ADV_EVENT_TEXT_REFUGEE_CAMP_EMPTY_FORMAT],
                    gQuickViewText[cell->type]);
            NormalDialog(gText, NORMAL_DIALOG_DEFAULT, -1, -1, -1, 0, -1, 0,
                         -1, 0, -1, 0);
            return;
        }
        sprintf(gText,
                (*g_adventureEventText)[ADV_EVENT_TEXT_REFUGEE_CAMP_RECRUIT_FORMAT],
                gQuickViewText[cell->type],
                GetArmyName(cell->objectIndex, 2));
        NormalDialog(gText, NORMAL_DIALOG_YESNO, -1, -1, -1, 0, -1, 0, -1, 0,
                     -1, 0);
        if (gpWindowManager->dialogReturn != DIALOG_RETURN_ACCEPT)
            return;
    }

    cell->m_extraInfo = RecruitEvent(current_hero,
        TCreatureType(cell->objectIndex), cell->m_extraInfo);
}

VA(0x004a4780, 0x45D)
DC_ADDRESS(0x094ea4, 0x288)
MAC_ADDRESS(0x0b1334, 0x300)
void advManager::DoCustomResource(NewmapCell* cell, hero* current_hero,
                                  type_point point, bool human_player)
{
    TreasureData* treasure = get_treasure_data(cell);
    int type = cell->objectIndex;
    int amount = cell->m_extraInfo & 0x7ffff;
    if (type == GOLD)
        amount = amount * 100;

    if (treasure->HasCustomGuardians && treasure->Guardians.GetNumArmies()) {
        if (human_player) {
            if (treasure->Message.length() > 0) {
                OverrideBottomView(BVTYPE_NONE, -1);
                UpdBottomView(0, 1, 1);
                NormalDialog(treasure->Message.c_str(), NORMAL_DIALOG_YESNO,
                             -1, -1, -1, 0, -1, 0, -1, 0, -1, 0);
                if (gpWindowManager->dialogReturn != DIALOG_RETURN_ACCEPT)
                    return;
            }
        } else if (AI_value_of_event(current_hero, point) <= 0) {
            return;
        }

        if (DoCombat(point, current_hero, &current_hero->heroArmy, -1, NULL, NULL,
                     &treasure->Guardians, -1, true, false))
            return;
        current_hero->CheckLevel();
        current_hero->GiveResource(type, amount);
        if (human_player) {
            char prompt[200];
            strcpy(prompt, gResourceNames[type]);
            prompt[0] = tolower(prompt[0]);
            sprintf(gText,
                    (*g_adventureEventText)[ADV_EVENT_TEXT_RESOURCE_PICKUP_FORMAT],
                    prompt);
            BVResMsg(gText, type, amount);
        }
        EraseAndFizzle(cell, point, FIZZLE_SOUND_PICKUP);
        return;
    }

    if (human_player) {
        if (treasure->Message.length() > 0)
            NormalDialog(treasure->Message.c_str(), NORMAL_DIALOG_DEFAULT,
                         -1, -1, -1, 0, -1, 0, -1, 0, -1, 0);
        char prompt[52];
        strcpy(prompt, gResourceNames[type]);
        prompt[0] = tolower(prompt[0]);
        sprintf(gText,
                (*g_adventureEventText)[ADV_EVENT_TEXT_RESOURCE_PICKUP_FORMAT],
                prompt);
        BVResMsg(gText, type, amount);
    }
    current_hero->GiveResource(type, amount);
    EraseAndFizzle(cell, point, FIZZLE_SOUND_PICKUP);
}

// EraseAndFizzle is inlined here exactly as in the campfire, and runs
// whether or not anyone was watching.
VA(0x004a4be0, 0x1D9)
DC_ADDRESS(0x09512c, 0xc6)
MAC_ADDRESS(0x0b1634, 0x128)
void advManager::DoEventResource(NewmapCell* cell, hero* current_hero,
                                 type_point point, bool human_player)
{
    if (cell->IsCustomized()) {
        DoCustomResource(cell, current_hero, point, human_player);
        return;
    }

    int type = cell->objectIndex;
    int amount;
    if (type == GOLD)
        amount = cell->m_extraInfo * 100;
    else
        amount = cell->m_extraInfo;
    current_hero->GiveResource(type, amount);

    if (human_player) {
        char prompt[200];
        strcpy(prompt, gResourceNames[type]);
        prompt[0] = tolower(prompt[0]);
        sprintf(gText,
                (*g_adventureEventText)[ADV_EVENT_TEXT_RESOURCE_PICKUP_FORMAT],
                prompt);
        BVResMsg(gText, type, amount);
    }

    EraseAndFizzle(cell, point, FIZZLE_SOUND_PICKUP);
}

// ONE text row serves all three arms; only the picture pair differs. The
// secondary-skill arm's picture EXTRA is an icon index computed from the
// skill and the level it just reached, which is why the mastery byte is
// read back after GiveSS rather than before it.
VA(0x004a4dc0, 0x263)
DC_ADDRESS(0x0951f4, 0x1d8)
MAC_ADDRESS(0x0b175c, 0x238)
void advManager::DoEventScholar(hero* current_hero, NewmapCell* cell,
                                type_point point, bool human_player)
{
    ExtraInfoUnion* info = static_cast<ExtraInfoUnion*>(
        static_cast<void*>(&cell->m_extraInfo));
    ScholarAwards award = info->GetScholarAward();
    if (award == const_scholar_spell) {
        SpellID spell = info->GetScholarSpell();
        if (current_hero->is_in_spellbook(spell)
            || akSpellTraits[spell].m_level
                   > current_hero->get_secondary_skill(eSecSkillWisdom) + 2
            || !current_hero->IsWieldingArtifact(eArtifactSpellbook)) {
            award = const_scholar_primary_skill;
        } else {
            if (human_player)
                NormalDialog((*g_adventureEventText)[ADV_EVENT_TEXT_SCHOLAR],
                             NORMAL_DIALOG_DEFAULT, -1, -1,
                             RES_SPELL, spell, -1, 0, -1, 0, -1, 0);
            current_hero->AddSpell(spell);
        }
    }
    if (award == const_scholar_secondary_skill) {
        int skill = info->GetScholarSecondarySkill();
        if (!current_hero->GiveSS(skill, 1)) {
            award = const_scholar_primary_skill;
        } else {
            if (human_player)
                NormalDialog((*g_adventureEventText)[ADV_EVENT_TEXT_SCHOLAR],
                    NORMAL_DIALOG_DEFAULT, -1, -1, RES_SECONDARY_SKILL,
                    current_hero->get_secondary_skill(TSecondarySkill(skill)) + skill * 3 + 2,
                    -1, 0, -1, 0, -1, 0);
        }
    }

    if (award == const_scholar_primary_skill) {
        int primary = info->GetScholarPrimarySkill();
        if (human_player)
            NormalDialog((*g_adventureEventText)[ADV_EVENT_TEXT_SCHOLAR],
                         NORMAL_DIALOG_DEFAULT, -1, -1,
                         primary + RES_PRIMARY_SKILL_ATTACK, 1, -1, 0, -1, 0,
                         -1, 0);
        current_hero->AdjustPrimarySkill(primary, 1);
    }

    EraseAndFizzle(cell, point, FIZZLE_SOUND_PICKUP);
}

VA(0x004a5030, 0x26E)
DC_ADDRESS(0x0953cc, 0x198)
MAC_ADDRESS(0x0b1994, 0x228)
void advManager::DoEventSeaChest(hero* current_hero, NewmapCell* cell,
                                 type_point point, bool human_player)
{
    type_artifact artifact;
    int reward = cell->GetSeaChestReward();
    if (reward == const_sea_chest_artifact
        && current_hero->get_number_in_backpack(true) >= HERO_BACKPACK_CAPACITY)
        reward = const_sea_chest_gold;

    switch (reward) {
    case const_sea_chest_nothing:
        if (human_player)
            NormalDialog(
                (*g_adventureEventText)[ADV_EVENT_TEXT_SEA_CHEST_EMPTY],
                NORMAL_DIALOG_DEFAULT, -1, -1, -1, 0, -1, 0, -1, 0, -1, 0);
        break;
    case const_sea_chest_gold:
        if (human_player)
            NormalDialog((*g_adventureEventText)[ADV_EVENT_TEXT_SEA_CHEST_GOLD],
                         NORMAL_DIALOG_DEFAULT, -1, -1, GOLD, 1500, -1, 0,
                         -1, 0, -1, 0);
        current_hero->GiveResource(GOLD, 1500);
        break;
    case const_sea_chest_artifact:
        artifact.type = cell->GetSeaChestArtifact();
        if (human_player) {
            sprintf(gText,
                    (*g_adventureEventText)[ADV_EVENT_TEXT_SEA_CHEST_ARTIFACT_FORMAT],
                    akArtifactTraits[artifact.type].m_name);
            NormalDialog(gText, NORMAL_DIALOG_DEFAULT, -1, -1,
                         RES_ARTIFACT, artifact.type,
                         RES_SMALL_GOLD, 1000, -1, 0, -1, 0);
        }
        current_hero->GiveArtifact(artifact, 1, 1);
        current_hero->GiveResource(GOLD, 1000);
        if (!human_player)
            AI_equip_artifacts(current_hero);
        break;
    }

    EraseAndFizzle(cell, point, FIZZLE_SOUND_PICKUP);
}

VA(0x004a52a0, 0x1DE)
DC_ADDRESS(0x095564, 0xea)
MAC_ADDRESS(0x0b1bbc, 0x174)
void advManager::DoEventSurvivor(hero* current_hero, NewmapCell* cell,
                                 type_point point, bool human_player)
{
    if (current_hero->get_number_in_backpack(true) < HERO_BACKPACK_CAPACITY) {
        if (human_player) {
            sprintf(gText,
                    (*g_adventureEventText)[ADV_EVENT_TEXT_SHIPWRECK_SURVIVOR_ARTIFACT_FORMAT],
                    akArtifactTraits[cell->m_extraInfo].m_name);
            NormalDialog(gText, NORMAL_DIALOG_DEFAULT, -1, -1,
                         RES_ARTIFACT, cell->m_extraInfo, -1, 0, -1, 0, -1, 0);
        }
        type_artifact artifact;
        artifact.type = TArtifact(cell->m_extraInfo);
        current_hero->GiveArtifact(artifact, 1, 1);
        if (!human_player)
            AI_equip_artifacts(current_hero);
    } else {
        if (human_player)
            NormalDialog(
                (*g_adventureEventText)[ADV_EVENT_TEXT_SHIPWRECK_SURVIVOR_BACKPACK_FULL],
                NORMAL_DIALOG_DEFAULT, -1, -1, -1, 0, -1, 0, -1, 0, -1, 0);
    }

    EraseAndFizzle(cell, point, FIZZLE_SOUND_PICKUP);
}

// The gold arm formats a general-text row with the pooled "%s." while the
// artifact arm joins an advevent.txt fragment to the artifact name with
// "%s %s" - two different resources in one body, which is what makes the
// two text pointers different globals.
VA(0x004a5480, 0x187)
DC_ADDRESS(0x095650, 0x1ac)
MAC_ADDRESS(0x0b1d30, 0x244)
void advManager::DoEventSkeleton(hero* currentHero, ExtraInfoUnion* cell,
                                 bool humanPlayer)
{
    if (cell->SkeletonHasTreasure()) {
        if (currentHero->get_number_in_backpack(1) < HERO_BACKPACK_CAPACITY) {
            type_artifact artifact(TArtifact(cell->GetSkeletonArtifact()));
            if (humanPlayer) {
                sprintf(gText,
                        DATA_COMPGEN(0x00660344, twoWordFormat, "%s %s"),
                        (*g_adventureEventText)[ADV_EVENT_TEXT_SKELETON_ARTIFACT_PREFIX],
                        akArtifactTraits[artifact.type].m_name);
                NormalDialog(gText, NORMAL_DIALOG_DEFAULT, -1, -1,
                             RES_ARTIFACT, artifact.type, -1, 0, -1, 0,
                             -1, 0);
            }
            currentHero->GiveArtifact(artifact, 1, 1);
            if (!humanPlayer)
                AI_equip_artifacts(currentHero);
        } else {
            if (humanPlayer) {
                sprintf(gText,
                        DATA_COMPGEN(0x00677758, sentenceFormat, "%s."),
                        (*g_generalText)[GENERAL_TEXT_TREASURE_CAPTION]);
                NormalDialog(gText, NORMAL_DIALOG_DEFAULT, -1, -1, GOLD, 1000,
                             -1, 0, -1, 0, -1, 0);
            }
            currentHero->GiveResource(GOLD, 1000);
        }
        cell->SetSkeleton(cell->GetItemId(), 0, -1);
    } else {
        if (humanPlayer)
            NormalDialog((*g_adventureEventText)[ADV_EVENT_TEXT_SKELETON_EMPTY],
                         NORMAL_DIALOG_DEFAULT, -1, -1, -1, 0, -1, 0, -1, 0,
                         -1, 0);
    }

    g_currentPlayer->DeadGuyFlags |= 1 << cell->GetItemId();
}

VA(0x004a5610, 0x346)
DC_ADDRESS(0x0957fc, 0x236)
MAC_ADDRESS(0x0b1f74, 0x3fc)  // DC identity + unique call/CFG stream
void advManager::DoEventShrine(hero* current_hero, NewmapCell* cell,
                               const char* prompt, GlobalInfoFlags type,
                               bool human_player)
{
    ESpellId spell = cell->GetShrineSpell();
    std::string result;

    if (human_player)
        result = format_string("%s'%s'.", prompt,
                               akSpellTraits[spell].m_name);

    game* g = gpGame;
    g->SetInfoFlag(type, g_netLocalGamePos);
    cell->SetCellVisited(current_hero->playerOwner);
    result.c_str();

    if (current_hero->is_in_spellbook(spell)) {
        if (!human_player)
            return;
        result += (*g_adventureEventText)[ADV_EVENT_TEXT_SHRINE_SPELL_KNOWN_SUFFIX];
        NormalDialog(result.c_str(), NORMAL_DIALOG_DEFAULT, -1, -1,
                     -1, 0, -1, 0, -1, 0, -1, 0);
        return;
    }

    if (!current_hero->IsWieldingArtifact(eArtifactSpellbook)) {
        if (human_player) {
            result += (*g_adventureEventText)[ADV_EVENT_TEXT_SHRINE_NO_SPELLBOOK_SUFFIX];
            NormalDialog(result.c_str(), NORMAL_DIALOG_DEFAULT, -1, -1,
                         -1, 0, -1, 0, -1, 0, -1, 0);
        }
        return;
    }

    if (akSpellTraits[spell].m_level
        > current_hero->get_secondary_skill(eSecSkillWisdom) + 2) {
        if (human_player) {
            result += (*g_adventureEventText)[ADV_EVENT_TEXT_SHRINE_NO_WISDOM_SUFFIX];
            NormalDialog(result.c_str(), NORMAL_DIALOG_DEFAULT, -1, -1,
                         -1, 0, -1, 0, -1, 0, -1, 0);
        }
        return;
    }

    if (human_player)
        NormalDialog(result.c_str(), NORMAL_DIALOG_DEFAULT, -1, -1,
                     RES_SPELL, spell, -1, 0, -1, 0, -1, 0);
    current_hero->AddSpell(spell);
}

int AI_VisitSirens(const hero* current_hero, armyGroup& army);

VA(0x004a5980, 0x100)
DC_ADDRESS(0x095a34, 0x11e)
MAC_ADDRESS(0x0b2370, 0x18c)
void advManager::DoEventSiren(hero* current_hero, NewmapCell* cell,
                              bool human_player)
{
    if (current_hero->flags & hero::HERO_FLAG_VISITED_SIRENS) {
        if (human_player)
            NormalDialog((*g_adventureEventText)[ADV_EVENT_TEXT_SIRENS_VISITED],
                         NORMAL_DIALOG_DEFAULT, -1, -1, -1, 0, -1, 0, -1, 0,
                         -1, 0);
        return;
    }

    int experience = AI_VisitSirens(current_hero, current_hero->heroArmy);
    if (experience) {
        if (human_player) {
            sprintf(gText,
                    (*g_adventureEventText)[ADV_EVENT_TEXT_SIRENS_EXPERIENCE_FORMAT],
                    experience);
            NormalDialog(gText, NORMAL_DIALOG_DEFAULT, -1, -1, -1, 0, -1, 0,
                         -1, 0, -1, 0);
        }
        current_hero->GiveExperience(experience, 1, true);
    } else {
        if (human_player)
            NormalDialog((*g_adventureEventText)[ADV_EVENT_TEXT_SIRENS_NO_LOSS],
                         NORMAL_DIALOG_DEFAULT, -1, -1, -1, 0, -1, 0, -1, 0,
                         -1, 0);
    }
    current_hero->flags |= hero::HERO_FLAG_VISITED_SIRENS;
}

// E:\gamedcs\events.cpp:3133
VA(0x004a5a80, 0x41E)
DC_ADDRESS(0x095b54, 0x2c0)
MAC_ADDRESS(0x0b24fc, 0x328)  // dc-bracket forced, ret 0x10=p5
void advManager::DoCustomSpellScroll(hero* current_hero, NewmapCell* cell,
                                     type_point point, bool human_player)
{
    TreasureData* treasure = get_treasure_data(cell);
    int spell = cell->m_extraInfo & 0xff;
    // DC events.cpp:3136-3137 calls type_artifact(SpellID) for this scroll.
    type_artifact artifact(spell);

    if (treasure->HasCustomGuardians && treasure->Guardians.GetNumArmies()) {
        if (human_player) {
            if (treasure->Message.length() > 0) {
                NormalDialog(treasure->Message.c_str(), NORMAL_DIALOG_YESNO,
                             -1, -1, -1, 0, -1, 0, -1, 0, -1, 0);
                if (gpWindowManager->dialogReturn != DIALOG_RETURN_ACCEPT)
                    return;
            }
        } else if (AI_value_of_event(current_hero, point) <= 0) {
            return;
        }

        if (DoCombat(point, current_hero, &current_hero->heroArmy, -1, NULL, NULL,
                     &treasure->Guardians, -1, true, false))
            return;
        current_hero->CheckLevel();
        if (human_player) {
            sprintf(gText,
                    (*g_adventureEventText)[ADV_EVENT_TEXT_CUSTOM_GUARDED_REWARD_FORMAT],
                    akSpellTraits[spell].m_name);
            NormalDialog(gText, NORMAL_DIALOG_DEFAULT, -1, -1,
                         RES_SPELL, spell, -1, 0, -1, 0, -1, 0);
        }
        current_hero->GiveArtifact(artifact, 1, 1);
        if (!human_player)
            AI_equip_artifacts(current_hero);
        EraseAndFizzle(cell, point, FIZZLE_SOUND_PICKUP);
        return;
    }

    if (human_player) {
        if (treasure->Message.length() > 0) {
            NormalDialog(treasure->Message.c_str(),
                         NORMAL_DIALOG_DEFAULT, -1, -1,
                         RES_SPELL, spell, -1, 0, -1, 0, -1, 0);
        } else {
            std::string text;
            text = format_string((*g_adventureEventText)[ADV_EVENT_TEXT_SPELL_SCROLL_FORMAT],
                                 akSpellTraits[spell].m_name);
            NormalDialog(text.c_str(),
                         NORMAL_DIALOG_DEFAULT, -1, -1,
                         RES_SPELL, spell, -1, 0, -1, 0, -1, 0);
        }
    }
    current_hero->GiveArtifact(artifact, 1, 1);
    if (!human_player)
        AI_equip_artifacts(current_hero);
    EraseAndFizzle(cell, point, FIZZLE_SOUND_PICKUP);
}

VA(0x004a5ea0, 0x1F9)
DC_ADDRESS(0x095e14, 0x102)
MAC_ADDRESS(0x0b2824, 0x190)
void advManager::DoEventSpellScroll(hero* current_hero, NewmapCell* cell,
                                    type_point point, bool human_player)
{
    if (current_hero->get_number_in_backpack(true) >= HERO_BACKPACK_CAPACITY) {
        if (human_player)
            NormalDialog((*g_adventureEventText)[ADV_EVENT_TEXT_BACKPACK_FULL],
                         NORMAL_DIALOG_DEFAULT, -1, -1, -1, 0, -1, 0, -1, 0,
                         -1, 0);
        return;
    }

    if (cell->IsCustomized()) {
        DoCustomSpellScroll(current_hero, cell, point, human_player);
        return;
    }

    SpellID spell = cell->m_extraInfo;
    // DC events.cpp calls the same scroll constructor in the ordinary arm.
    type_artifact scroll(spell);
    if (human_player) {
        sprintf(gText,
                (*g_adventureEventText)[ADV_EVENT_TEXT_SPELL_SCROLL_FORMAT],
                akSpellTraits[spell].m_name);
        NormalDialog(gText, NORMAL_DIALOG_DEFAULT, -1, -1, RES_SPELL, spell,
                     -1, 0, -1, 0, -1, 0);
    }
    current_hero->GiveArtifact(scroll, 1, 1);
    if (!human_player)
        AI_equip_artifacts(current_hero);

    EraseAndFizzle(cell, point, FIZZLE_SOUND_PICKUP);
}

VA(0x004a60a0, 0x160)
DC_ADDRESS(0x095f18, 0x194)
MAC_ADDRESS(0x0b29b4, 0x23c)
void advManager::DoEventStables(hero* current_hero, NewmapCell* cell,
                                bool human_player)
{
    char granted = STABLES_NOTHING;

    if (!(current_hero->flags & hero::HERO_FLAG_VISITED_STABLES)) {
        current_hero->flags |= hero::HERO_FLAG_VISITED_STABLES;
        current_hero->maxMobility += g_stablesMovementBonus;
        current_hero->currMobility += g_stablesMovementBonus;
        if (human_player)
            advWindow->UpdateHeroLocators(-1, true, true);
        granted = STABLES_MOVEMENT;
    }
    // The reward dialogs below show the Champion as their picture.
    if (current_hero->CreatureTypeCount(eCreatureCavalier)) {
        current_hero->UpgradeCreatures(eCreatureCavalier, eCreatureChampion);
        granted |= STABLES_UPGRADE;
    }

    if (!human_player)
        return;

    switch (granted) {
    case STABLES_NOTHING:
        NormalDialog((*g_adventureEventText)[ADV_EVENT_TEXT_STABLES_NOTHING],
                     NORMAL_DIALOG_DEFAULT, -1, -1, -1, 0, -1, 0, -1, 0, -1, 0);
        break;
    case STABLES_MOVEMENT:
        NormalDialog((*g_adventureEventText)[ADV_EVENT_TEXT_STABLES_MOVEMENT],
                     NORMAL_DIALOG_DEFAULT, -1, -1, -1, 0, -1, 0, -1, 0, -1, 0);
        break;
    case STABLES_UPGRADE:
        NormalDialog((*g_adventureEventText)[ADV_EVENT_TEXT_STABLES_UPGRADE],
                     NORMAL_DIALOG_DEFAULT, -1, -1,
                     RES_MONSTER, eCreatureChampion, -1, 0, -1, 0, -1, 0);
        break;
    case STABLES_MOVEMENT_AND_UPGRADE:
        NormalDialog((*g_adventureEventText)[ADV_EVENT_TEXT_STABLES_BOTH],
                     NORMAL_DIALOG_DEFAULT, -1, -1,
                     RES_MONSTER, eCreatureChampion, -1, 0, -1, 0, -1, 0);
        break;
    }
}

VA(0x004a6200, 0x12C)
DC_ADDRESS(0x0960ac, 0x12e)
MAC_ADDRESS(0x0b2bf0, 0x280)
void advManager::DoEventTemple(hero* current_hero, NewmapCell* cell,
                               bool human_player)
{
    if (!(current_hero->flags
          & (hero::HERO_FLAG_VISITED_TEMPLE | hero::HERO_FLAG_TEMPLE_SUNDAY))) {
        game* g = gpGame;
        g->SetInfoFlag(TempleInfo, g_netLocalGamePos);
        if (gpGame->day == DAY_OF_WEEK_SUNDAY) {
            current_hero->flags |= hero::HERO_FLAG_TEMPLE_SUNDAY;
            current_hero->moraleBonus += 2;
            if (human_player)
                NormalDialog(
                    (*g_adventureEventText)[ADV_EVENT_TEXT_TEMPLE],
                    NORMAL_DIALOG_DEFAULT, -1, -1,
                    RES_GOOD_MORALE, 0, RES_GOOD_MORALE, 0, -1, 0, -1, 0);
        } else {
            current_hero->flags |= hero::HERO_FLAG_VISITED_TEMPLE;
            current_hero->moraleBonus++;
            if (human_player)
                NormalDialog(
                    (*g_adventureEventText)[ADV_EVENT_TEXT_TEMPLE],
                    NORMAL_DIALOG_DEFAULT, -1, -1,
                    RES_GOOD_MORALE, 0, -1, 0, -1, 0, -1, 0);
        }
    } else if (human_player) {
        NormalDialog((*g_adventureEventText)[ADV_EVENT_TEXT_TEMPLE_VISITED],
                     NORMAL_DIALOG_DEFAULT, -1, -1, -1, 0, -1, 0, -1, 0, -1, 0);
    }
}

VA(0x004a6330, 0x106)
DC_ADDRESS(0x0961dc, 0x100)
MAC_ADDRESS(0x0b2e70, 0x274)
void advManager::DoEventTrainingGrounds(hero* current_hero, NewmapCell* cell,
                                        bool human_player)
{
    if (current_hero->TrainingGroundFlags & (1 << cell->m_extraInfo)) {
        if (human_player)
            NormalDialog(
                (*g_adventureEventText)[ADV_EVENT_TEXT_TRAINING_GROUNDS_VISITED],
                NORMAL_DIALOG_DEFAULT, -1, -1, -1, 0, -1, 0, -1, 0, -1, 0);
        return;
    }

    int amount = static_cast<int>(current_hero->GetExperienceBonusFactor()
                                  * 1000.0f);
    if (human_player)
        NormalDialog((*g_adventureEventText)[ADV_EVENT_TEXT_TRAINING_GROUNDS],
                     NORMAL_DIALOG_DEFAULT, -1, -1,
                     RES_EXPERIENCE, amount, -1, 0, -1, 0, -1, 0);
    current_hero->GiveExperience(amount, 0, true);
    current_hero->TrainingGroundFlags |= 1 << cell->m_extraInfo;
    // The `game* g` spelling, as in do_event_watering_hole.
    game* g = gpGame;
    g->SetInfoFlag(TrainingGroundsInfo, g_netLocalGamePos);
    current_hero->CheckLevel();
}

// The AI arm of DoTreasureDialog reaches this philai helper before the
// declaration accompanying its later tree-of-knowledge callers.
unsigned char AI_choose_resource_or_experience(const hero* current_hero,
                                           EGameResource resource,
                                           int cost, int value);

// E:\gamedcs\events.cpp:3377. The gold-or-experience offer shared by the
// treasure chest and the campfire-style pickups.
VA(0x004a6440, 0xD8)
DC_ADDRESS(0x0962dc, 0xfc)
MAC_ADDRESS(0x0b30e4, 0x174)  // dc-bracket forced, ret 0xc=p4
void advManager::DoTreasureDialog(hero* current_hero, int amount,
                                  bool human_player)
{
    unsigned char takeGold;
    int experience = static_cast<int>(current_hero->GetExperienceBonusFactor()
                                      * (amount - 500));

    if (human_player) {
        OverrideBottomView(BVTYPE_NONE, -1);
        UpdBottomView(0, 1, 1);
        NormalDialog(
            (*g_adventureEventText)[ADV_EVENT_TEXT_TREASURE_GOLD_OR_EXPERIENCE],
            NORMAL_DIALOG_CHOOSE, -1, -1, GOLD, amount, RES_EXPERIENCE,
            experience, 1, 0, -1, 0);
        takeGold = gpWindowManager->dialogReturn == DIALOG_RETURN_ACCEPT
            || gpWindowManager->dialogReturn == DIALOG_RETURN_CHOICE_1;
    } else {
        takeGold = AI_choose_resource_or_experience(current_hero, GOLD, amount,
                                                experience);
    }

    if (takeGold)
        current_hero->GiveResource(GOLD, amount);
    else
        current_hero->GiveExperience(experience, 0, true);
}

// The chest is the only object in this file that ends with CheckLevel -
// DoTreasureDialog can pay experience instead of gold, so the hero may
// have levelled by the time the fizzle is over.
VA(0x004a6520, 0x1ED)
DC_ADDRESS(0x0963d8, 0xea)
MAC_ADDRESS(0x0b3258, 0x164)
void advManager::DoEventTreasure(hero* current_hero, NewmapCell* cell,
                                 type_point point, bool human_player)
{
    if (cell->TreasureIsArtifact()) {
        if (current_hero->get_number_in_backpack(true) < HERO_BACKPACK_CAPACITY) {
            type_artifact artifact(cell->GetTreasureArtifact());
            if (human_player) {
                sprintf(gText,
                        (*g_adventureEventText)[ADV_EVENT_TEXT_TREASURE_ARTIFACT_FORMAT],
                        akArtifactTraits[artifact.type].m_name);
                NormalDialog(gText, NORMAL_DIALOG_DEFAULT, -1, -1,
                             RES_ARTIFACT, artifact.type, -1, 0, -1, 0,
                             -1, 0);
            }
            current_hero->GiveArtifact(artifact, 1, 1);
            if (!human_player)
                AI_equip_artifacts(current_hero);
        } else {
            DoTreasureDialog(current_hero, 1000, human_player);
        }
    } else {
        DoTreasureDialog(current_hero, cell->GetTreasureSize(), human_player);
    }

    EraseAndFizzle(cell, point, FIZZLE_SOUND_PICKUP);
    current_hero->CheckLevel();
}

// The visit mask `1 << GetItemId()` is one named local, read back for the
// write-back after the award.
VA(0x004a6710, 0x29D)
DC_ADDRESS(0x0964c4, 0x2be)
MAC_ADDRESS(0x0b33bc, 0x480)
void advManager::DoEventTreeOfKnowledge(hero* currentHero,
                                        ExtraInfoUnion* cell,
                                        bool humanPlayer)
{
    unsigned long visited = 1 << cell->GetItemId();
    if (currentHero->TreeOfKnowledgeFlags & visited) {
        if (humanPlayer)
            NormalDialog(
                (*g_adventureEventText)[ADV_EVENT_TEXT_TREE_OF_KNOWLEDGE_VISITED],
                NORMAL_DIALOG_DEFAULT, -1, -1, -1, 0, -1, 0, -1, 0, -1, 0);
        return;
    }

    cell->SetCellVisited(currentHero->playerOwner);
    game* g = gpGame;
    g->SetInfoFlag(TreeOfKnowledgeInfo, g_netLocalGamePos);
    int experience = currentHero->GetExperienceIncrement();

    switch (cell->GetTreePrice()) {
    case const_tree_wants_nothing:
        if (humanPlayer)
            NormalDialog(
                (*g_adventureEventText)[ADV_EVENT_TEXT_TREE_OF_KNOWLEDGE_FREE],
                NORMAL_DIALOG_DEFAULT, -1, -1, RES_EXPERIENCE, -1, -1, 0, -1, 0,
                -1, 0);
        break;
    case const_tree_wants_gold:
        if (g_currentPlayer->resources[GOLD] < 2000) {
            if (humanPlayer)
                NormalDialog(
                    (*g_adventureEventText)[ADV_EVENT_TEXT_TREE_OF_KNOWLEDGE_NO_GOLD],
                    NORMAL_DIALOG_DEFAULT, -1, -1, -1, 0, -1, 0, -1, 0, -1, 0);
            return;
        }
        if (humanPlayer) {
            NormalDialog(
                (*g_adventureEventText)[ADV_EVENT_TEXT_TREE_OF_KNOWLEDGE_GOLD_PROMPT],
                NORMAL_DIALOG_YESNO, -1, -1, RES_EXPERIENCE, -1, -1, 0, -1, 0,
                -1, 0);
            if (gpWindowManager->dialogReturn == DIALOG_RETURN_DECLINE)
                return;
        } else if (AI_choose_resource_or_experience(currentHero, GOLD, 2000,
                                                    experience)) {
            return;
        }
        g_currentPlayer->resources[GOLD] -= 2000;
        break;
    case const_tree_wants_gems:
        if (g_currentPlayer->resources[GEMS] < 10) {
            if (humanPlayer)
                NormalDialog(
                    (*g_adventureEventText)[ADV_EVENT_TEXT_TREE_OF_KNOWLEDGE_NO_GEMS],
                    NORMAL_DIALOG_DEFAULT, -1, -1, -1, 0, -1, 0, -1, 0, -1, 0);
            return;
        }
        if (humanPlayer) {
            NormalDialog(
                (*g_adventureEventText)[ADV_EVENT_TEXT_TREE_OF_KNOWLEDGE_GEMS_PROMPT],
                NORMAL_DIALOG_YESNO, -1, -1, RES_EXPERIENCE, -1, -1, 0, -1, 0,
                -1, 0);
            if (gpWindowManager->dialogReturn == DIALOG_RETURN_DECLINE)
                return;
        } else if (AI_choose_resource_or_experience(currentHero, GEMS, 10,
                                                    experience)) {
            return;
        }
        g_currentPlayer->resources[GEMS] -= 10;
        break;
    }

    currentHero->GiveExperience(experience, 0, 1);
    currentHero->TreeOfKnowledgeFlags |= visited;
    currentHero->CheckLevel();
}

VA(0x004a69b0, 0x178)
DC_ADDRESS(0x096784, 0x210)
MAC_ADDRESS(0x0b383c, 0x204)
void advManager::DoEventWagon(hero* currentHero, ExtraInfoUnion* cell,
                              bool humanPlayer)
{
    cell->SetCellVisited(currentHero->playerOwner);
    if (!cell->WagonIsFull()) {
        if (humanPlayer)
            NormalDialog((*g_adventureEventText)[ADV_EVENT_TEXT_WAGON_EMPTY],
                         NORMAL_DIALOG_DEFAULT, -1, -1, -1, 0, -1, 0, -1, 0,
                         -1, 0);
        return;
    }

    if (cell->WagonHasArtifact()
        && currentHero->get_number_in_backpack(true) < HERO_BACKPACK_CAPACITY) {
        type_artifact artifact(cell->GetWagonArtifact());
        if (humanPlayer) {
            sprintf(gText,
                    (*g_adventureEventText)[ADV_EVENT_TEXT_WAGON_ARTIFACT_FORMAT],
                    akArtifactTraits[artifact.type].m_name);
            NormalDialog(gText, NORMAL_DIALOG_DEFAULT, -1, -1, RES_ARTIFACT,
                         artifact.type, -1, 0, -1, 0, -1, 0);
        }
        currentHero->GiveArtifact(artifact, 1, 1);
        if (!humanPlayer)
            AI_equip_artifacts(currentHero);
    } else {
        EGameResource resource = cell->GetWagonResource();
        short amount = cell->GetWagonAmount();
        if (humanPlayer)
            NormalDialog((*g_adventureEventText)[ADV_EVENT_TEXT_WAGON_RESOURCE],
                         NORMAL_DIALOG_DEFAULT, -1, -1, resource, amount, -1, 0,
                         -1, 0, -1, 0);
        currentHero->GiveResource(resource, amount);
    }
    cell->EmptyWagon();
}

TCreatureType UpgradedCreatureType(TCreatureType type);
TCreatureType downgradedCreatureType(TCreatureType type);
int IsBaseCreature(TCreatureType monType);

VA(0x004a6b30, 0x12A)
DC_ADDRESS(0x096994, 0x180)
MAC_ADDRESS(0x0b3a40, 0x1d8)
void advManager::monsters_give_reward(hero* current_hero, NewmapCell* cell,
                                    bool human_player)
{
    if (!cell->IsCustomized())
        return;

    MonsterData* reward = &map->CustomMonsterList[cell->get_custom_index()];
    if (reward->Artifact != eArtifactNone) {
        if (current_hero->get_number_in_backpack(true) >= HERO_BACKPACK_CAPACITY) {
            if (human_player)
                NormalDialog(
                    (*g_adventureEventText)[ADV_EVENT_TEXT_BACKPACK_FULL],
                    NORMAL_DIALOG_DEFAULT, -1, -1, -1, 0, -1, 0, -1, 0, -1, 0);
        } else {
            if (human_player)
                NormalDialog("", NORMAL_DIALOG_DEFAULT, -1, -1, RES_ARTIFACT,
                             reward->Artifact, -1, 0, -1, 0, -1, 0);
            type_artifact artifact(reward->Artifact);
            current_hero->GiveArtifact(artifact, 1, 1);
            if (!human_player)
                AI_equip_artifacts(current_hero);
        }
    }

    int resource = 0;
    const int* qty = reward->ResQty;
    int remaining = NUM_RESOURCES;
    do {
        if (*qty) {
            if (human_player)
                NormalDialog("", NORMAL_DIALOG_DEFAULT, -1, -1, resource,
                             *qty, -1, 0, -1, 0, -1, 0);
            current_hero->GiveResource(resource, *qty);
        }
        ++resource;
        ++qty;
        --remaining;
    } while (remaining);
}

// EraseAndFizzle is inlined here, and FizzleCenter inside it in turn: the
// save/force/restore bracket and the 224x224 kill fade appear in this
// function, with the fizzle's gCompleteDrawEnabled gate as an `if` around
// the block.
VA(0x004a6c60, 0x188)
DC_ADDRESS(0x096b14, 0x104)
MAC_ADDRESS(0x0b3c18, 0x10c)
void advManager::monsters_fight(hero* current_hero, NewmapCell* cell,
                               type_point point, bool human_player)
{
    TCreatureType monType;
    monType = TCreatureType(cell->objectIndex);
    int numMons = cell->m_monsterInfo.qty;
    int survived = CombatMonsterEvent(current_hero, monType, &numMons,
                                      cell, point,
                                      eCreatureNone, 0, 0,
                                      eCreatureNone, 0, 0);
    cell->m_monsterInfo.qty = numMons;

    if (!survived) {
        monsters_give_reward(current_hero, cell, human_player);
        if (gpGame->sMapHeader.m_victoryCondition.CheckForDefeatedMonsterWin(
                current_hero, point))
            CheckEndGame(0);
    }

    if (numMons == 0)
        EraseAndFizzle(cell, point, FIZZLE_SOUND_KILL_FADE);
}

void AI_join_decision(hero* current_hero, TCreatureType creature, short amount);
unsigned char AI_bribe_monsters(const hero* current_hero, NewmapCell* cell,
                              TCreatureType type, short amount,
                              long gold_cost);
void do_monster_join_dialog(hero* inHero, TCreatureType type, int amount);

// EraseAndFizzle is inlined here exactly as in monsters_fight.

// The two monsters_fight calls are separate sites: the human arm forwards
// `human_player` and the AI arm the literal false.
VA(0x004a6df0, 0x20B)
DC_ADDRESS(0x096c18, 0x13c)
MAC_ADDRESS(0x0b3d24, 0x18c)
void advManager::monsters_flee(hero* current_hero, NewmapCell* cell,
                              type_point point, bool human_player)
{
    TCreatureType type;
    type = TCreatureType(cell->objectIndex);

    if (human_player) {
        sprintf(gText,
                (*g_adventureEventText)[ADV_EVENT_TEXT_MONSTERS_FLEE_FORMAT],
                GetArmyName(type, 2));
        NormalDialog(gText, NORMAL_DIALOG_YESNO, -1, -1, -1, 0, -1, 0, -1, 0,
                     -1, 0);
        if (gpWindowManager->dialogReturn == DIALOG_RETURN_ACCEPT) {
            monsters_fight(current_hero, cell, point, human_player);
            return;
        }
    } else if (AI_value_of_event(current_hero, point) > 0) {
        monsters_fight(current_hero, cell, point, false);
        return;
    }

    gpGame->worldMap.notifyMonsterDefeated(point, current_hero->playerOwner);
    EraseAndFizzle(cell, point, FIZZLE_SOUND_KILL_FADE);
    if (gpGame->sMapHeader.m_victoryCondition.CheckForDefeatedMonsterWin(
            current_hero, point))
        CheckEndGame(0);
}

// Joining is the same three steps in both surviving-army handlers: tell
// the map's object records the tile changed hands, put the creatures in
// the hero's army, and report the overflow when they do not fit - the
// human through townmgr's dialog, the AI through its own appraisal.
// monsters_give_reward then runs whatever happened to the army.
VA(0x004a7000, 0x248)
DC_ADDRESS(0x096d54, 0x198)
MAC_ADDRESS(0x0b3eb0, 0x1fc)
bool advManager::monsters_join(hero* current_hero, NewmapCell* cell,
                              type_point point, bool want_to_fight,
                              bool human_player)
{
    TCreatureType monType;
    monType = TCreatureType(cell->objectIndex);
    int numMons = cell->m_monsterInfo.qty;

    if (human_player) {
        sprintf(gText,
                (*g_adventureEventText)[ADV_EVENT_TEXT_MONSTERS_JOIN_FORMAT],
                GetArmyName(monType, 2));
        NormalDialog(gText, NORMAL_DIALOG_YESNO, -1, -1, -1, 0, -1, 0, -1, 0,
                     -1, 0);
        if (gpWindowManager->dialogReturn == DIALOG_RETURN_DECLINE) {
            if (want_to_fight)
                NormalDialog(
                    (*g_adventureEventText)[ADV_EVENT_TEXT_MONSTERS_INSULTED],
                    NORMAL_DIALOG_DEFAULT, -1, -1, -1, 0, -1, 0, -1, 0, -1, 0);
            return false;
        }
    }

    gpGame->worldMap.notifyMonsterDefeated(point, current_hero->playerOwner);
    if (!current_hero->heroArmy.Add(monType, numMons, -1)) {
        if (human_player)
            do_monster_join_dialog(current_hero, monType, numMons);
        else
            AI_join_decision(current_hero, monType, numMons);
    }

    monsters_give_reward(current_hero, cell, human_player);
    if (human_player)
        UpdBottomView(1, 1, 1);

    EraseAndFizzle(cell, point, FIZZLE_SOUND_KILL_FADE);
    return true;
}

// The prompt is split by count, and the plural form is built in two
// pieces: the lead-in is copied whole into gText and the (count, name,
// gold) tail is formatted into a 300-byte local and appended. Both forms
// carry the price as an iResType1 GOLD picture on the dialog.
VA(0x004a7250, 0x36F)
DC_ADDRESS(0x096eec, 0x258)
MAC_ADDRESS(0x0b40ac, 0x330)
bool advManager::monsters_sell_out(hero* current_hero, NewmapCell* cell,
                                 type_point point, bool want_to_fight,
                                 bool human_player)
{
    TCreatureType monType;
    monType = TCreatureType(cell->objectIndex);
    int numMons = cell->m_monsterInfo.qty;
    int cost = akCreatureTypeTraits[monType].cost[GOLD] * numMons;

    if (cost > gpGame->player[current_hero->playerOwner].resources[GOLD])
        return false;

    if (!human_player) {
        if (!AI_bribe_monsters(current_hero, cell, monType, numMons, cost))
            return false;
    } else {
        if (numMons == 1) {
            sprintf(gText,
                    (*g_adventureEventText)[ADV_EVENT_TEXT_MONSTERS_SELL_OUT_ONE_FORMAT],
                    GetArmyName(monType, 1), cost);
        } else {
            char text[300];
            strcpy(gText, (*g_adventureEventText)[ADV_EVENT_TEXT_MONSTERS_SELL_OUT_PREFIX]);
            sprintf(text,
                    (*g_adventureEventText)[ADV_EVENT_TEXT_MONSTERS_SELL_OUT_MANY_FORMAT],
                    numMons, GetArmyName(monType, 2), cost);
            strcat(gText, text);
        }
        NormalDialog(gText, NORMAL_DIALOG_YESNO, -1, -1, GOLD, cost, -1, 0,
                     -1, 0, -1, 0);
        if (gpWindowManager->dialogReturn == DIALOG_RETURN_DECLINE) {
            if (want_to_fight)
                NormalDialog(
                    (*g_adventureEventText)[ADV_EVENT_TEXT_MONSTERS_INSULTED],
                    NORMAL_DIALOG_DEFAULT, -1, -1, -1, 0, -1, 0, -1, 0, -1, 0);
            return false;
        }
    }

    gpGame->worldMap.notifyMonsterDefeated(point, current_hero->playerOwner);
    gpGame->player[current_hero->playerOwner].resources[GOLD] -= cost;
    if (!current_hero->heroArmy.Add(monType, numMons, -1)) {
        if (human_player)
            do_monster_join_dialog(current_hero, monType, numMons);
        else
            AI_join_decision(current_hero, monType, numMons);
    }

    monsters_give_reward(current_hero, cell, human_player);
    if (human_player) {
        advWindow->UpdateResourceDisplay(true, true);
        UpdBottomView(1, 1, 1);
    }

    EraseAndFizzle(cell, point, FIZZLE_SOUND_KILL_FADE);
    return true;
}

// The Armageddon's Blade content switch is shared with getCreatureAlignment. The
// upgrade path below still tests base elementals separately because the four
// base elementals have no upgrade in the older game version.
VA(0x004a75c0, 0xFD)
DC_ADDRESS(0x097144, 0xe4)
MAC_ADDRESS(0x0b43dc, 0x154)
int advManager::get_like_modifier(hero* current_hero, TCreatureType creature)
{
    int kinCount = 0;
    int armyCount = 0;
    TCreatureType like;

    if (gpGame->getAlignment(creature) == -1) {
        like = eCreatureNone;
    } else {
        like = gpGame->upgradedCreatureType(creature);
        if (like == eCreatureNone)
            like = gpGame->downgradedCreatureType(creature);
    }

    for (int i = 0; i < armyGroup::ARMY_GROUP_SLOT_COUNT; i++) {
        if (current_hero->heroArmy.numTroops[i] > 0) {
            armyCount += current_hero->heroArmy.numTroops[i];
            int type = current_hero->heroArmy.m_armies[i];
            if (type == creature || type == like)
                kinCount += current_hero->heroArmy.numTroops[i] * 2;
        }
    }

    if (kinCount == 0)
        return 0;
    return kinCount > armyCount ? 2 : 1;
}

VA(0x004a76c0, 0x75)
DC_ADDRESS(0x097228, 0x13c)
MAC_ADDRESS(0x0b4530, 0x70)
int advManager::get_force_modifier(float strength_ratio)
{
    if (strength_ratio >= 7.0)
        return 11;
    if (strength_ratio >= 1.0)
        return static_cast<int>(strength_ratio * 2 - 2);
    if (strength_ratio > 0.5)
        return -1;
    if (strength_ratio > 0.333)
        return -2;
    return -3;
}

// `?AI_approximate_strength@@YIJPBVhero@@@Z`.
long AI_approximate_strength(const hero* current_hero);

// The Easy-difficulty bonus is the reason `setup.difficulty` is read at
// all: on difficulty 0 a HUMAN player's diplomacy counts one grade
// higher, capped at expert.
VA(0x004a7740, 0x27E)
DC_ADDRESS(0x097364, 0x23c)
MAC_ADDRESS(0x0b45a0, 0x2e4)
void advManager::DoWanderingMonsterResult(NewmapCell* cell,
                                          hero* current_hero, type_point point,
                                          bool human_player)
{
    TCreatureType monType;
    monType = TCreatureType(cell->objectIndex);
    int numTroops = cell->m_monsterInfo.qty;
    int disposition = cell->m_monsterInfo.disposition;

    if (cell->IsCustomized()) {
        MonsterData* customMonster =
            &map->CustomMonsterList[cell->get_custom_index()];
        if (human_player && customMonster->Message.size() > 0)
            NormalDialog(customMonster->Message.c_str(),
                         NORMAL_DIALOG_DEFAULT, -1, -1, -1, 0, -1, 0, -1, 0,
                         -1, 0);
    }

    float strengthRatio =
        static_cast<float>(AI_approximate_strength(current_hero))
        / static_cast<float>(akCreatureTypeTraits[monType].AI_value
                             * numTroops);
    short likeModifier = get_like_modifier(current_hero, monType);
    short diplomacy = current_hero->get_secondary_skill(eSecSkillDiplomacy);
    short forceModifier = get_force_modifier(strengthRatio);

    if (!gpGame->sSetup.difficulty && human_player) {
        // DC 0x97466 retains min(int,int).
        int cappedDiplomacy = min(diplomacy + 1, 3);
        diplomacy = cappedDiplomacy;
    }

    if (disposition > likeModifier + forceModifier + diplomacy) {
        monsters_fight(current_hero, cell, point, human_player);
        return;
    }

    bool wantToFight =
        disposition == likeModifier + forceModifier + diplomacy;
    if (disposition <= likeModifier + diplomacy + 1) {
        if (monsters_join(current_hero, cell, point, wantToFight,
                          human_player)) {
            if (gpGame->sMapHeader.m_victoryCondition.CheckForDefeatedMonsterWin(
                    current_hero, point))
                CheckEndGame(0);
            return;
        }
    } else if (disposition <= likeModifier + diplomacy * 2 + 1) {
        if (monsters_sell_out(current_hero, cell, point, wantToFight,
                              human_player)) {
            if (gpGame->sMapHeader.m_victoryCondition.CheckForDefeatedMonsterWin(
                    current_hero, point))
                CheckEndGame(0);
            return;
        }
    }

    if (wantToFight || cell->m_monsterInfo.never_flee)
        monsters_fight(current_hero, cell, point, human_player);
    else
        monsters_flee(current_hero, cell, point, human_player);
}

VA(0x004a79c0, 0x79)
DC_ADDRESS(0x0975a0, 0x88)
MAC_ADDRESS(0x0b4884, 0xd0)
void advManager::DoEventWanderingMonster(NewmapCell* cell, hero* current_hero,
                                         type_point point, bool human_player)
{
    monAttackObjIndex = cell->object_type_index;
    monAttackSpriteIndex = cell->objectIndex;
    monAttackFlip = current_hero->mapX < point.x;
    CompleteDraw(false);
    UpdateScreen(0, 0);
    DoWanderingMonsterResult(cell, current_hero, point, human_player);
    monAttackObjIndex = -1;
    monAttackSpriteIndex = -1;
}

// A human picks from a two-picture dialog (iMBType 10, the primary-skill
// pictures 0x1f and 0x20 with +1 each) and the reply is SWITCHED over
// three values with the decrement idiom; a cancel leaves the school
// untouched and unpaid. The AI instead asks whether 1000 gold is worth
// one level's experience increment, and then trains whichever of its two
// clamped skills is lower - ties go to Attack.
VA(0x004a7a40, 0x1EA)
DC_ADDRESS(0x097628, 0x224)
MAC_ADDRESS(0x0b4954, 0x39c)
void advManager::DoEventWarSchool(hero* currentHero, ExtraInfoUnion* cell,
                                  bool humanPlayer)
{
    if (currentHero->WarSchoolFlags & (1 << cell->m_value)) {
        if (humanPlayer)
            NormalDialog(
                (*g_adventureEventText)[ADV_EVENT_TEXT_WAR_SCHOOL_VISITED],
                NORMAL_DIALOG_DEFAULT, -1, -1, -1, 0, -1, 0, -1, 0, -1, 0);
        return;
    }

    game* g = gpGame;
    g->SetInfoFlag(WarSchoolInfo, g_netLocalGamePos);
    if (g_currentPlayer->resources[GOLD] < 1000) {
        if (humanPlayer)
            NormalDialog(
                (*g_adventureEventText)[ADV_EVENT_TEXT_WAR_SCHOOL_NO_GOLD],
                NORMAL_DIALOG_DEFAULT, -1, -1, -1, 0, -1, 0, -1, 0, -1, 0);
        return;
    }

    int whichStat = 0;
    if (humanPlayer) {
        OverrideBottomView(BVTYPE_NONE, -1);
        UpdBottomView(0, 1, 1);
        NormalDialog((*g_adventureEventText)[ADV_EVENT_TEXT_WAR_SCHOOL_CHOOSE],
                     NORMAL_DIALOG_CHOOSE_OPTIONAL, -1, -1,
                     RES_PRIMARY_SKILL_ATTACK, 1, RES_PRIMARY_SKILL_DEFENSE, 1,
                     -1, 0, -1, 0);
        switch (gpWindowManager->dialogReturn) {
        case DIALOG_RETURN_CANCEL:
            return;
        case DIALOG_RETURN_CHOICE_1:
            whichStat = 0;
            break;
        case DIALOG_RETURN_CHOICE_2:
            whichStat = 1;
            break;
        }
    } else {
        if (AI_choose_resource_or_experience(currentHero, GOLD, 1000,
                              currentHero->GetExperienceIncrement()))
            return;
        if (currentHero->GetPrimarySkill(ePriSkillAttack)
            > currentHero->GetPrimarySkill(ePriSkillDefense))
            whichStat = 1;
    }

    currentHero->AdjustPrimarySkill(whichStat, 1);
    currentHero->WarSchoolFlags |= 1 << cell->m_value;
    g_currentPlayer->resources[GOLD] -= 1000;
}

// The two guards on the AI arm are what the prompt replaces: it declines
// tombs its own team has already opened (the inlined PlayerKnowsCell over
// the eight-bit visited lane) and tombs it could not carry the artifact
// out of (a full 64-slot backpack). The human arm asks instead, and reads
// the answer back out of heroWindowManager::dialogReturn.
VA(0x004a7c30, 0x1A1)
DC_ADDRESS(0x09784c, 0x250)
MAC_ADDRESS(0x0b4cf0, 0x274)
void advManager::do_event_warrior_tomb(hero* currentHero, ExtraInfoUnion* cell,
                                    bool humanPlayer)
{
    if (humanPlayer) {
        NormalDialog(
            (*g_adventureEventText)[ADV_EVENT_TEXT_WARRIOR_TOMB_PROMPT],
            NORMAL_DIALOG_YESNO, -1, -1, -1, 0, -1, 0, -1, 0, -1, 0);
        if (gpWindowManager->dialogReturn != DIALOG_RETURN_ACCEPT)
            return;
    } else {
        if (cell->PlayerKnowsCell(g_netLocalGamePos))
            return;
        if (currentHero->get_number_in_backpack(true) >= HERO_BACKPACK_CAPACITY)
            return;
    }

    if (cell->tomb_is_full() && currentHero->get_number_in_backpack(true) < HERO_BACKPACK_CAPACITY) {
        type_artifact artifact(cell->get_tomb_artifact());
        if (humanPlayer) {
            sprintf(gText,
                    (*g_adventureEventText)[ADV_EVENT_TEXT_WARRIOR_TOMB_ARTIFACT_FORMAT],
                    akArtifactTraits[artifact.type].m_name);
            NormalDialog(gText, NORMAL_DIALOG_DEFAULT, -1, -1, RES_ARTIFACT,
                         artifact.type, -1, 0, -1, 0, -1, 0);
        }
        currentHero->GiveArtifact(artifact, 1, 1);
        if (!humanPlayer)
            AI_equip_artifacts(currentHero);
        cell->empty_tomb();
    } else {
        if (humanPlayer)
            NormalDialog(
                (*g_adventureEventText)[ADV_EVENT_TEXT_WARRIOR_TOMB_EMPTY],
                NORMAL_DIALOG_DEFAULT, -1, -1, RES_BAD_MORALE, 0,
                RES_BAD_MORALE, 0, -1, 0, RES_BAD_MORALE, 0);
    }

    cell->SetCellVisited(currentHero->playerOwner);
    if (!(currentHero->flags & hero::HERO_FLAG_VISITED_WARRIOR_TOMB)) {
        currentHero->flags |= hero::HERO_FLAG_VISITED_WARRIOR_TOMB;
        currentHero->moraleBonus -= 3;
    }
}

VA(0x004a7de0, 0xB1)
DC_ADDRESS(0x097a9c, 0xde)
MAC_ADDRESS(0x0b4f64, 0x128)
void advManager::do_event_water_wheel(hero* currentHero, ExtraInfoUnion* cell,
                                   bool humanPlayer)
{
    int gold = cell->get_wheel_gold();

    cell->SetCellVisited(currentHero->playerOwner);
    if (gold == 0) {
        if (humanPlayer)
            NormalDialog(
                (*g_adventureEventText)[ADV_EVENT_TEXT_WATER_WHEEL_EMPTY],
                NORMAL_DIALOG_DEFAULT, -1, -1, -1, 0, -1, 0, -1, 0, -1, 0);
    } else {
        if (humanPlayer)
            NormalDialog(
                (*g_adventureEventText)[ADV_EVENT_TEXT_WATER_WHEEL_GOLD],
                NORMAL_DIALOG_DEFAULT, -1, -1, GOLD, gold, -1, 0, -1, 0, -1, 0);
        currentHero->GiveResource(GOLD, gold);
        cell->set_wheel_gold(0);
    }
}

// The eight-iteration teamInfo scan in the middle is game::SetInfoFlag
// (Game.h:917) inlined; flag index 27 is WateringHoleInfo
// (globalInfoFlags[27]).
VA(0x004a7ea0, 0x111)
DC_ADDRESS(0x097b7c, 0x130)
MAC_ADDRESS(0x0b508c, 0x24c)
void advManager::do_event_watering_hole(hero* current_hero, NewmapCell* cell,
                                     bool human_player)
{
    if (current_hero->flags & hero::HERO_FLAG_VISITED_WATERING_HOLE) {
        if (human_player)
            NormalDialog(
                (*g_adventureEventText)[ADV_EVENT_TEXT_WATERING_HOLE_VISITED],
                NORMAL_DIALOG_DEFAULT, -1, -1, -1, 0, -1, 0, -1, 0, -1, 0);
        return;
    }
    if (human_player)
        NormalDialog((*g_adventureEventText)[ADV_EVENT_TEXT_WATERING_HOLE],
                     NORMAL_DIALOG_DEFAULT, -1, -1,
                     RES_GOOD_MORALE, 0, -1, 0, -1, 0, -1, 0);
    game* g = gpGame;
    g->SetInfoFlag(WateringHoleInfo, g_netLocalGamePos);
    current_hero->flags |= hero::HERO_FLAG_VISITED_WATERING_HOLE;
    current_hero->moraleBonus++;
    current_hero->maxMobility += 400;
    current_hero->currMobility += 400;
    if (human_player)
        advWindow->UpdateHeroLocators(-1, true, true);
}

VA(0x004a7fc0, 0xBD)
DC_ADDRESS(0x097cac, 0x11a)
MAC_ADDRESS(0x0b52d8, 0x140)
void advManager::do_event_windmill(hero* currentHero, ExtraInfoUnion* cell,
                                 bool humanPlayer)
{
    short amount = cell->get_windmill_amount();
    EGameResource resource = cell->get_windmill_resource();

    cell->SetCellVisited(currentHero->playerOwner);
    if (amount == 0) {
        if (humanPlayer)
            NormalDialog((*g_adventureEventText)[ADV_EVENT_TEXT_WINDMILL_EMPTY],
                         NORMAL_DIALOG_DEFAULT, -1, -1, -1, 0, -1, 0, -1, 0,
                         -1, 0);
    } else {
        if (humanPlayer)
            NormalDialog(
                (*g_adventureEventText)[ADV_EVENT_TEXT_WINDMILL_RESOURCE],
                NORMAL_DIALOG_DEFAULT, -1, -1, resource, amount, -1, 0, -1, 0,
                -1, 0);
        currentHero->GiveResource(resource, amount);
        cell->set_windmill(resource, 0);
    }
}

VA(0x004a8080, 0x1A5)
DC_ADDRESS(0x097dc8, 0x1da)
MAC_ADDRESS(0x0b5418, 0x334)
void advManager::do_event_witch_hut(hero* currentHero, ExtraInfoUnion* cell,
                                 bool humanPlayer)
{
    // Guard clauses keep all four dialogs, with getSecondarySkill and getText
    // retained.
    int skill = cell->get_witch_skill();

    cell->SetCellVisited(currentHero->playerOwner);
    gpGame->SetInfoFlag(WitchHutInfo, g_netLocalGamePos);
    if (skill == -1) {
        if (humanPlayer)
            NormalDialog(
                g_adventureEventText->GetText(ADV_EVENT_TEXT_WITCH_HUT_NO_SKILL),
                NORMAL_DIALOG_DEFAULT, -1, -1, -1, 0, -1, 0, -1, 0, -1, 0);
        return;
    }
    if (currentHero->get_secondary_skill(TSecondarySkill(skill))) {
        if (humanPlayer) {
            sprintf(gText,
                    g_adventureEventText->GetText(
                        ADV_EVENT_TEXT_WITCH_HUT_KNOWN_FORMAT),
                    akSSkillTraits[skill].m_name);
            NormalDialog(gText, NORMAL_DIALOG_DEFAULT, -1, -1, -1, 0,
                         -1, 0, -1, 0, -1, 0);
        }
        return;
    }
    if (currentHero->numSSs >= kNumSecSkillsPerHero) {
        if (humanPlayer) {
            sprintf(gText,
                    g_adventureEventText->GetText(
                        ADV_EVENT_TEXT_WITCH_HUT_FULL_FORMAT),
                    akSSkillTraits[skill].m_name);
            NormalDialog(gText, NORMAL_DIALOG_DEFAULT, -1, -1, -1, 0,
                         -1, 0, -1, 0, -1, 0);
        }
        return;
    }
    if (humanPlayer) {
        sprintf(gText,
                g_adventureEventText->GetText(
                    ADV_EVENT_TEXT_WITCH_HUT_LEARN_FORMAT),
                akSSkillTraits[skill].m_name);
        // The picture extra is the icon slot: three mastery frames per
        // skill, the basic one being 3*skill + 3.
        NormalDialog(gText, NORMAL_DIALOG_DEFAULT, -1, -1,
                     RES_SECONDARY_SKILL, skill * 3 + 3, -1, 0, -1, 0, -1, 0);
    }
    currentHero->GiveSS(skill, 1);
    return;
}

VA(0x004a8230, 0x154)
DC_ADDRESS(0x097fa4, 0x142)
MAC_ADDRESS(0x0b574c, 0x1a8)
void advManager::do_event_lith_one_way(hero* current_hero, NewmapCell* cell,
                                   bool human_player)
{
    type_point point;
    if (!gpGame->get_random_lith_exit(cell->objectIndex, point))
        return;

    NewmapCell* exitCell = gpGame->get_cell(point);
    if (exitCell->type == HERO) {
        if (gbRemoteOn) {
            CSetVisibilityMsg message(point, g_netLocalGamePos, 1);
            TransmitRemoteData(&message, NET_MESSAGE_RECIPIENT_ALL,
                               false, true);
        }
        gpGame->SetVisibility(point.x, point.y, point.z,
                              g_netLocalGamePos, 1, 0);
        do_event_hero(current_hero, exitCell, point, human_player);
        if (current_hero->playerOwner < 0)
            return;
    }

    StopCursor(true);
    TeleportTo(current_hero, point,
               DATA_COMPGEN(0x0067775c, teleportOutSampleName,
                            "telptout.wav"),
               false, true, false);
}

VA(0x004a8390, 0x155)
DC_ADDRESS(0x0980e8, 0x102)
MAC_ADDRESS(0x0b58f4, 0x1b0)
void advManager::do_event_lith_two_way(hero* current_hero, NewmapCell* cell,
                                   bool human_player)
{
    type_point point;
    if (!gpGame->get_random_lith(cell->objectIndex, cell->m_extraInfo, point))
        return;

    NewmapCell* exitCell = gpGame->get_cell(point);
    if (exitCell->type == HERO) {
        if (gbRemoteOn) {
            CSetVisibilityMsg message(point, g_netLocalGamePos, 1);
            TransmitRemoteData(&message, NET_MESSAGE_RECIPIENT_ALL,
                               false, true);
        }
        gpGame->SetVisibility(point.x, point.y, point.z,
                              g_netLocalGamePos, 1, 0);
        do_event_hero(current_hero, exitCell, point, human_player);
        if (current_hero->playerOwner < 0)
            return;
    }

    StopCursor(true);
    gpAdvManager->TeleportTo(current_hero, point, "telptout.wav", false, true, false);
}

// NewmapCell has its CodeView-proven ExtraInfoUnion base; event handlers
// take that base directly.
DC_ADDRESS(0x093d34, 0x7a)
MAC_ADDRESS(0x0af094, 0x114)
inline void advManager::DoEventLighthouse(NewmapCell* cell,
                                          unsigned char human_player)
{
    if (!gpGame->OnSameTeam(gpGame->GetMine(cell->m_extraInfo)->playerOwner,
                            g_netLocalGamePos)) {
        if (human_player)
            NormalDialog(
                g_adventureEventText->GetText(ADV_EVENT_TEXT_LIGHTHOUSE),
                NORMAL_DIALOG_DEFAULT, -1, -1, -1, 0, -1, 0, -1, 0, -1, 0);
        gpGame->ClaimMine(cell->m_extraInfo, g_netLocalGamePos,
                          const_normal_action);
    }
}

DC_ADDRESS(0x094274, 0x9e)
MAC_ADDRESS(0x0afd30, 0x200)
inline void advManager::DoEventMermaid(hero* current_hero, NewmapCell* cell,
                                       unsigned char human_player)
{
    if (current_hero->flags & hero::HERO_FLAG_VISITED_MERMAID) {
        if (human_player)
            NormalDialog(
                g_adventureEventText->GetText(ADV_EVENT_TEXT_MERMAID_VISITED),
                NORMAL_DIALOG_DEFAULT, -1, -1, -1, 0, -1, 0, -1, 0, -1, 0);
    } else {
        if (human_player)
            NormalDialog(g_adventureEventText->GetText(
                             ADV_EVENT_TEXT_MERMAID),
                         NORMAL_DIALOG_DEFAULT, -1, -1,
                         RES_GOOD_LUCK, 0, -1, 0, -1, 0, -1, 0);
        current_hero->flags |= hero::HERO_FLAG_VISITED_MERMAID;
        gpGame->SetInfoFlag(MermaidInfo, g_netLocalGamePos);
        current_hero->luckBonus += 1;
    }
}

DC_ADDRESS(0x0981ec, 0x60)
MAC_ADDRESS(0x0b5aa4, 0x80)
inline void advManager::do_event_whirlpool(hero* current_hero,
                                         NewmapCell* cell,
                                         unsigned char human_player)
{
    type_point exit_point;
    if (gpGame->get_random_whirlpool(cell->m_extraInfo, exit_point)) {
        StopCursor(true);
        gpAdvManager->TeleportTo(current_hero, exit_point, NULL, false, true, false);
    }
}

// E:\gamedcs\events.cpp:4302.  The adventure map's object dispatcher: a
// 94-arm jump-table switch over cell->type, biased by 2 and indexed
// through a 214-entry byte table.  Fifty-six arms are a single call to a
// handler this file already carries; the rest are the handlers the retail
// branch folded into the dispatcher itself.  Case order IS layout order - the 0xd4/0xd5/
// 0xd7 retail additions sit between DRAGON_CITY and EYE_OF_MAGI, and the
// whirlpool between the two monolith arms - and the five EH states run
// 0..4 in exactly that order: sacrifice window, hill fort window, thieves
// guild new, university window, war factory new.
// The thirteen Dreamcast event-handler and game-accessor calls,
// NewfullMap::cell in the eye sweep and the AI-first university statement
// order are source facts: the inline definitions above and the Game.h views
// keep those boundaries while VC6 folds them into this row. SetInfoFlag keeps
// its attested GetTeam call; GetTeam keeps only its attested inline
// declaration (forcing it inline changes its own exact COMDAT). The
// whirlpool arm names gpAdvManager as its receiver, and the obelisk arm makes
// the dossier's single direct update.
// Retail calls the five ordinary handlers with retained bodies (Campfire,
// DefenseTower, Garden, MercenaryCamp, PowerSchool) because C1XX does not save
// their bodies for /Ob2: the save cliff lies between cost 174 (saved) and 176
// (flags 0x2a, never a candidate). The Dreamcast scopes give the four
// primary-skill visitors an else branch and a braced else-dialog (two
// coincident scopes; 176). Campfire braces only its closing call (DC 1369);
// ExtraInfoUnion::GetCampfireResource's DC EGameResource return supplies the
// rest.
VA(0x004a84f0, 0x2542)
DC_ADDRESS(0x09824c, 0x1870)
MAC_ADDRESS(0x0b5b24, 0x1f6c)  // anchor-callee cell->type jump table + ret 0x10=p5 (note above)
void advManager::DispatchEvent(hero* current_hero, NewmapCell* cell, type_point point, bool human_player)
{
    int eventType = cell->type;
    MobilizeCurrHero(1, 0, 0);

    switch (eventType) {
    case ALTAR_OF_SACRIFICE:
        if (human_player) {
            gpMouseManager->SetPointer(0, mouseManager::ADVENTURE_SET);
            gpMouseManager->ShowPointer(1);
            {
                type_sacrifice_window sacrificeWindow(
                    current_hero, gpGame->GetLocalPlayerGamePos());
                sacrificeWindow.CenterWindow(-1, -1);
                sacrificeWindow.DoModal(0);
                Reseed(0, 0);
            }
            gpGame->SetInfoFlag(const_sacrifice_info, g_netLocalGamePos);
        }
        break;
    case ANCHOR_POINT:
        DoEventAnchor(current_hero, human_player);
        break;
    case ARENA:
        DoEventArena(current_hero, cell, human_player);
        break;
    case ARTIFACT:
        DoEventArtifact(current_hero, cell, point, human_player);
        break;
    case BLACK_BOX:
        DoEventBlackBox(current_hero, cell, point, human_player);
        break;
    case BLACK_MARKET:
        if (!human_player)
            AI_visit_black_market(current_hero,
                                  &gpGame->BlackMarkets[cell->m_extraInfo]);
        else
            DoBlackMarket(current_hero,
                          gpGame->BlackMarkets[cell->m_extraInfo].artifacts);
        break;
    case BOAT:
        DoEventBoat(current_hero, cell);
        break;
    case BORDER_GUARD:
        DoEventBorderGuard(point, cell, human_player);
        break;
    case BORDER_TENT:
        DoEventBorderTent(cell, human_player);
        break;
    case BUOY:
        DoEventBouy(current_hero, cell, human_player);
        break;
    case CAMPFIRE:
        DoEventCampfire(current_hero, cell, point, human_player);
        break;
    case CARTOGRAPHER:
        if (human_player) {
            if (gpGame->cartographerFlags[cell->objectIndex]
                & g_curPlayerBit) {
                NormalDialog((*g_adventureEventText)[
                                 ADV_EVENT_TEXT_CARTOGRAPHER_VISITED],
                             1, -1, -1, -1, 0, -1, 0, -1, 0, -1, 0);
                break;
            }
            if (g_currentPlayer->resources[GOLD] < 1000) {
                NormalDialog((*g_adventureEventText)[
                                 ADV_EVENT_TEXT_CARTOGRAPHER_NO_GOLD],
                             1, -1, -1, -1, 0, -1, 0, -1, 0, -1, 0);
                break;
            }
            switch (cell->objectIndex) {
            case CARTOGRAPHER_WATER:
                NormalDialog((*g_adventureEventText)[
                                 ADV_EVENT_TEXT_CARTOGRAPHER_WATER],
                             2, -1, -1, -1, 0, -1, 0, -1, 0, -1, 0);
                break;
            case CARTOGRAPHER_LAND:
                NormalDialog((*g_adventureEventText)[
                                 ADV_EVENT_TEXT_CARTOGRAPHER_LAND],
                             2, -1, -1, -1, 0, -1, 0, -1, 0, -1, 0);
                break;
            case CARTOGRAPHER_UNDERGROUND:
                NormalDialog((*g_adventureEventText)[
                                 ADV_EVENT_TEXT_CARTOGRAPHER_UNDERGROUND],
                             2, -1, -1, -1, 0, -1, 0, -1, 0, -1, 0);
                break;
            }
            if (gpWindowManager->dialogReturn != DIALOG_RETURN_ACCEPT)
                break;
            g_currentPlayer->resources[GOLD] += -1000;
            gpGame->MakeTerrainVisible(
                g_netLocalGamePos,
                gpGame->cartographerMask[cell->objectIndex]);
            gpGame->cartographerFlags[cell->objectIndex]
                |= g_curPlayerBit;
            CompleteDraw(false);
            UpdateScreen(0, 0);
        }
        break;
    case CLOVER_FIELD:
        DoEventCloverField(current_hero, cell, human_player);
        break;
    case COVER_OF_DARKNESS:
        DoEventCoverOfDarkness(cell, point, human_player);
        break;
    case CREATURE_BANK:
        DoEventCreatureBank(current_hero, cell, point, human_player);
        break;
    case CREATURE_GENERATOR_1:
    case CREATURE_GENERATOR_4:
        DoEventCreatureGenerator(current_hero, cell, point, human_player);
        break;
    case DEAD_GUY:
        DoEventSkeleton(current_hero, cell, human_player);
        break;
    case DEFENSE_TOWER:
        DoEventDefenseTower(current_hero, cell, human_player);
        break;
    case DERELICT_SHIP:
        do_event_undead_lair(current_hero, cell,
                             (*g_adventureEventText)[
                                 ADV_EVENT_TEXT_DERELICT_SHIP_PROMPT],
                             (*g_adventureEventText)[
                                 ADV_EVENT_TEXT_DERELICT_SHIP_EMPTY],
                             (*g_adventureEventText)[
                                 ADV_EVENT_TEXT_DERELICT_SHIP_TREASURE],
                             0x800, point);
        break;
    case DRAGON_CITY:
        do_event_dragon_city(current_hero, cell, point, human_player);
        break;
    case BORDER_GATE:
        doEventBorderGate(point, cell, human_player);
        break;
    case FREELANCERS_GUILD:
        if (human_player)
            doFreelancersGuild(current_hero);
        break;
    case QUEST_GUARD:
        map->m_questGuardList[cell->m_extraInfo].doEvent(
            current_hero, human_player, cell, point);
        break;
    case EYE_OF_MAGI:
        if (human_player)
            NormalDialog((*g_adventureEventText)[
                             ADV_EVENT_TEXT_EYE_OF_MAGI],
                         1, -1, -1, -1, 0, -1, 0, -1, 0, -1, 0);
        break;
    case FAERIE_RING:
        DoEventFaerieRing(current_hero, cell, human_player);
        break;
    case FLOTSAM:
        DoEventFlotsam(current_hero, cell, point, human_player);
        break;
    case FOUNTAIN_OF_FORTUNE:
        DoEventFountain(current_hero, cell, human_player);
        break;
    case FOUNTAIN_OF_YOUTH:
        DoEventFountainOfYouth(current_hero, cell, human_player);
        break;
    case GARDEN_OF_REVELATION:
        DoEventGarden(current_hero, cell, human_player);
        break;
    case GARRISON: {
        gpMouseManager->SetPointer(0, mouseManager::ADVENTURE_SET);
        gpMouseManager->ShowPointer(1);
        garrison* thisGarrison = gpGame->GetGarrison(cell->m_extraInfo);
        if (!gpGame->OnSameTeam(thisGarrison->playerOwner,
                                g_netLocalGamePos)) {
            if (thisGarrison->garrisonArmy.HasCreatures()) {
                if (DoCombat(point, current_hero, &current_hero->heroArmy,
                             thisGarrison->playerOwner, 0, 0,
                             &thisGarrison->garrisonArmy, -1, 1, 0))
                    break;
            }
            gpGame->ClaimGarrison(cell->m_extraInfo, g_netLocalGamePos);
            current_hero->CheckLevel();
        }
        if (!human_player)
            AI_enter_garrison(current_hero, thisGarrison);
        else
            DoEventGarrison(current_hero, thisGarrison);
        break;
    }
    case HERO:
        do_event_hero(current_hero, cell, point, human_player);
        break;
    case HILL_FORT:
        if (!human_player) {
            AI_visit_hill_fort(current_hero);
        } else {
            gpMouseManager->SetPointer(0, mouseManager::ADVENTURE_SET);
            gpMouseManager->ShowPointer(1);
            THillFortWindow hillFortWindow;
            hillFortWindow.CenterWindow(-1, -1);
            hillFortWindow.DoModal();
        }
        gpGame->SetInfoFlag(HillFortInfo, g_netLocalGamePos);
        break;
    case HUT_OF_MAGI: {
        if (human_player)
            NormalDialog((*g_adventureEventText)[
                             ADV_EVENT_TEXT_HUT_OF_MAGI],
                         1, -1, -1, -1, 0, -1, 0, -1, 0, -1, 0);
        if (gbRemoteOn && g_dPlay
            && g_netLocalGamePos == gpGame->GetLocalPlayerGamePos()) {
            CNetMsgHandler* handler = g_dPlay->GetNetMsgHandler();
            if (handler)
                handler->SetInPopup(0);
        }
        type_point savedOrigin = map_origin;
        DemobilizeCurrHero(0, 1);
        for (int z = 0; z < gpGame->GetNumMapLevels(); z++) {
            for (int x = 0; x < MAP_WIDTH; x++) {
                for (int y = 0; y < MAP_HEIGHT; y++) {
                    NewmapCell* eyeCell =
                        gpGame->worldMap.cell(x, y, z);
                    if (eyeCell->type == EYE_OF_MAGI
                        && eyeCell->is_trigger) {
                        gpGame->SetVisibility(x, y, z, g_netLocalGamePos,
                                              10, 0);
                        if (human_player) {
                            map_origin.x = x - 9;
                            map_origin.y = y - 8;
                            map_origin.z = z;
                            CompleteDraw(false);
                            UpdateRadar(1, 1, 0, 0, 0);
                            UpdateScreen(0, 0);
                            GameTime::DelayTil(GameTime::Get() + 2000);
                        }
                    }
                }
            }
        }
        map_origin = savedOrigin;
        if (human_player) {
            CompleteDraw(false);
            UpdateScreen(0, 0);
        }
        break;
    }
    case IDOL_OF_FORTUNE:
        DoEventIdol(current_hero, cell, human_player);
        break;
    case LEAN_TO:
        DoEventLeanTo(current_hero, cell, human_player);
        break;
    case LIBRARY:
        DoEventLibrary(current_hero, cell, human_player);
        break;
    case LIGHTHOUSE:
        DoEventLighthouse(cell, human_player);
        break;
    case LITH_ONEWAY_ENTRANCE:
        do_event_lith_one_way(current_hero, cell, human_player);
        break;
    case LITH_ONEWAY_EXIT:
        if (human_player)
            NormalDialog((*g_adventureEventText)[
                             ADV_EVENT_TEXT_LITH_ONEWAY_EXIT_BLOCKED],
                         1, -1, -1, -1, 0, -1, 0, -1, 0, -1, 0);
        break;
    case LITH_TWOWAY:
        do_event_lith_two_way(current_hero, cell, human_player);
        break;
    case WHIRLPOOL:
        DoWhirlpool(current_hero);
        do_event_whirlpool(current_hero, cell, human_player);
        break;
    case MAGIC_SCHOOL:
        DoEventMagicSchool(current_hero, cell, point, human_player);
        break;
    case MAGIC_SPRING:
        DoEventMagicSpring(current_hero, cell, human_player);
        break;
    case MAGIC_WELL:
        DoEventMagicWell(current_hero, cell, human_player);
        break;
    case MERC_CAMP:
        DoEventMercenaryCamp(current_hero, cell, human_player);
        break;
    case MERMAID:
        DoEventMermaid(current_hero, cell, human_player);
        break;
    case MINE:
        DoEventMine(cell, current_hero, point, human_player);
        break;
    case MONSTER:
        DoEventWanderingMonster(cell, current_hero, point, human_player);
        break;
    case MYSTICAL_GARDEN:
        DoEventMysticalGarden(current_hero, cell, human_player);
        break;
    case OASIS:
        DoEventOasis(current_hero, cell, human_player);
        break;
    case OBELISK:
        if (!(gpGame->obeliskPool[cell->m_extraInfo] & g_curPlayerBit)) {
            gpGame->obeliskPool[cell->m_extraInfo]
                |= gpGame->GetTeamMask(g_netLocalGamePos);
            if (human_player) {
                NormalDialog((*g_adventureEventText)[
                                 ADV_EVENT_TEXT_OBELISK],
                             1, -1, -1, -1, 0, -1, 0, -1, 0, -1, 0);
                ViewPuzzle();
            } else {
                ComputeUALoc(current_hero->playerOwner);
            }
        } else if (human_player) {
            NormalDialog((*g_adventureEventText)[
                             ADV_EVENT_TEXT_OBELISK_VISITED],
                         1, -1, -1, -1, 0, -1, 0, -1, 0, -1, 0);
        }
        break;
    case OBSERVATORY:
        if (human_player)
            NormalDialog((*g_adventureEventText)[
                             ADV_EVENT_TEXT_OBSERVATORY],
                         1, -1, -1, -1, 0, -1, 0, -1, 0, -1, 0);
        if (gbRemoteOn) {
            CSetVisibilityMsg message(point, g_netLocalGamePos, 20);
            TransmitRemoteData(&message, 0x7f, 0, 1);
        }
        gpGame->SetVisibility(point.x, point.y, point.z,
                              g_netLocalGamePos, 20, 0);
        if (human_player) {
            CompleteDraw(false);
            UpdateScreen(0, 0);
        }
        break;
    case PILLAR_OF_FIRE:
        if (human_player)
            NormalDialog((*g_adventureEventText)[
                             ADV_EVENT_TEXT_PILLAR_OF_FIRE],
                         1, -1, -1, -1, 0, -1, 0, -1, 0, -1, 0);
        if (gbRemoteOn) {
            CSetVisibilityMsg message(point, g_netLocalGamePos, 20);
            TransmitRemoteData(&message, 0x7f, 0, 1);
        }
        gpGame->SetVisibility(point.x, point.y, point.z,
                              g_netLocalGamePos, 20, 0);
        if (human_player) {
            CompleteDraw(false);
            UpdateScreen(0, 0);
        }
        break;
    case OCEAN_BOTTLE: {
        if (!human_player)
            break;
        int signIndex = cell->m_extraInfo;
        if (signIndex == -1)
            break;
        if (gpGame->signPool[signIndex].hasText) {
            NormalDialog(gpGame->signPool[signIndex].signText.c_str(),
                         1, -1, -1, -1, 0, -1, 0, -1, 0, -1, 0);
        } else {
            NormalDialog(g_randomSignText[point.x % 25],
                         1, -1, -1, -1, 0, -1, 0, -1, 0, -1, 0);
        }
        EraseAndFizzle(cell, point, FIZZLE_SOUND_PICKUP);
        break;
    }
    case POWER_SCHOOL:
        DoEventPowerSchool(current_hero, cell, human_player);
        break;
    case PRISON:
        DoEventPrison(current_hero, cell, point, human_player);
        break;
    case PYRAMID:
        do_event_pyramid(current_hero, cell, point, human_player);
        break;
    case RALLY_FLAG:
        DoEventRallyFlag(current_hero, cell, human_player);
        break;
    case REFUGEE_CAMP:
        DoEventRefugeeCamp(current_hero, cell, human_player);
        break;
    case RESOURCE:
        DoEventResource(cell, current_hero, point, human_player);
        break;
    case SANCTUARY:
        if (human_player)
            NormalDialog((*g_adventureEventText)[
                             ADV_EVENT_TEXT_SANCTUARY],
                         1, -1, -1, -1, 0, -1, 0, -1, 0, -1, 0);
        break;
    case SCHOLAR:
        DoEventScholar(current_hero, cell, point, human_player);
        break;
    case SEA_CHEST:
        DoEventSeaChest(current_hero, cell, point, human_player);
        break;
    case SEER:
        map->SeerHutList[cell->m_extraInfo].DoSeerEvent(current_hero,
                                                          human_player);
        break;
    case SEPULCHER:
        do_event_undead_lair(current_hero, cell,
                             (*g_adventureEventText)[
                                 ADV_EVENT_TEXT_SEPULCHER_PROMPT],
                             (*g_adventureEventText)[
                                 ADV_EVENT_TEXT_SEPULCHER_EMPTY],
                             (*g_adventureEventText)[
                                 ADV_EVENT_TEXT_SEPULCHER_TREASURE],
                             0x400, point);
        break;
    case SHIPWRECK:
        do_event_undead_lair(current_hero, cell,
                             (*g_adventureEventText)[
                                 ADV_EVENT_TEXT_SHIPWRECK_PROMPT],
                             (*g_adventureEventText)[
                                 ADV_EVENT_TEXT_SHIPWRECK_EMPTY],
                             (*g_adventureEventText)[
                                 ADV_EVENT_TEXT_SHIPWRECK_TREASURE],
                             0x200, point);
        break;
    case SHIPWRECK_SURVIVOR:
        DoEventSurvivor(current_hero, cell, point, human_player);
        break;
    case SHIPYARD:
        gpMouseManager->SetPointer(0, mouseManager::ADVENTURE_SET);
        gpMouseManager->ShowPointer(1);
        DoEventShipyard(cell, point, human_player);
        break;
    case SHRINE1:
        DoEventShrine(current_hero, cell,
                      (*g_adventureEventText)[ADV_EVENT_TEXT_SHRINE1_PREFIX],
                      Shrine1Info, human_player);
        break;
    case SHRINE2:
        DoEventShrine(current_hero, cell,
                      (*g_adventureEventText)[ADV_EVENT_TEXT_SHRINE2_PREFIX],
                      Shrine2Info, human_player);
        break;
    case SHRINE3:
        DoEventShrine(current_hero, cell,
                      (*g_adventureEventText)[ADV_EVENT_TEXT_SHRINE3_PREFIX],
                      Shrine3Info, human_player);
        break;
    case SIGN: {
        if (!human_player)
            break;
        int signIndex = cell->m_extraInfo;
        if (signIndex == -1)
            break;
        if (gpGame->signPool[signIndex].hasText) {
            NormalDialog(gpGame->signPool[signIndex].signText.c_str(),
                         1, -1, -1, -1, 0, -1, 0, -1, 0, -1, 0);
        } else {
            NormalDialog(g_randomSignText[point.x % 25],
                         1, -1, -1, -1, 0, -1, 0, -1, 0, -1, 0);
        }
        break;
    }
    case SIREN:
        DoEventSiren(current_hero, cell, human_player);
        break;
    case SPELL_SCROLL:
        DoEventSpellScroll(current_hero, cell, point, human_player);
        break;
    case STABLES:
        DoEventStables(current_hero, cell, human_player);
        break;
    case TAVERN: {
        if (!human_player)
            break;
        type_point heroPos = current_hero->get_location();
        if (heroPos != point) {
            gpMouseManager->SetPointer(0, mouseManager::ADVENTURE_SET);
            gpMouseManager->ShowPointer(1);
            DoMapTavern(point);
            advWindow->UpdateHeroLocators(-1, 1, 1);
        }
        break;
    }
    case TEMPLE:
        DoEventTemple(current_hero, cell, human_player);
        break;
    case THIEVES_DEN: {
        if (!human_player)
            break;
        gpMouseManager->SetPointer(0, mouseManager::ADVENTURE_SET);
        gpMouseManager->ShowPointer(1);
        NormalDialog((*g_adventureEventText)[
                         ADV_EVENT_TEXT_THIEVES_DEN],
                     1, -1, -1, -1, 0, -1, 0, -1, 0, -1, 0);
        TThievesGuildWindow* guildWindow =
            new TThievesGuildWindow(99);
        if (!guildWindow)
            MemError();
        guildWindow->DoModal(0);
        if (guildWindow)
            delete guildWindow;
        RedrawAdvScreen(1, 0);
        break;
    }
    case TOWN:
        gpMouseManager->SetPointer(0, mouseManager::ADVENTURE_SET);
        gpMouseManager->ShowPointer(1);
        TownEvent(cell, point, human_player);
        break;
    case TRADING_POST:
        if (human_player)
            DoTradingPost();
        break;
    case TRAINING_GROUNDS:
        DoEventTrainingGrounds(current_hero, cell, human_player);
        break;
    case TREASURE_CHEST:
        DoEventTreasure(current_hero, cell, point, human_player);
        break;
    case TREE_OF_KNOWLEDGE:
        DoEventTreeOfKnowledge(current_hero, cell,
                               human_player);
        break;
    case UNDERGROUND_GATE: {
        type_point exitPoint = gpGame->get_underground_gate_exit(cell);
        const int noGateExit = 0xff;
        if (exitPoint.x == noGateExit) {
            NormalDialog((*g_adventureEventText)[
                             ADV_EVENT_TEXT_SUBTERRANEAN_BLOCKED],
                         1, -1, -1, -1, 0, -1, 0, -1, 0, -1, 0);
            break;
        }
        NewmapCell* exitCell = gpGame->get_cell(exitPoint);
        if (exitCell->type == HERO) {
            if (gbRemoteOn) {
                CSetVisibilityMsg message(exitPoint, g_netLocalGamePos, 1);
                TransmitRemoteData(&message, 0x7f, 0, 1);
            }
            gpGame->SetVisibility(exitPoint.x, exitPoint.y, exitPoint.z,
                                  g_netLocalGamePos, 1, 0);
            do_event_hero(current_hero, exitCell, exitPoint, human_player);
            if (current_hero->playerOwner < 0)
                break;
        }
        if (exitCell->type == UNDERGROUND_GATE)
            gpAdvManager->TeleportTo(current_hero, exitPoint, 0, 0, 1, 0);
        break;
    }
    case UNIVERSITY:
        if (!human_player || g_goSolo) {
            AI_visit_university(current_hero,
                                cell->get_university());
        } else {
            gpMouseManager->SetPointer(0, mouseManager::ADVENTURE_SET);
            gpMouseManager->ShowPointer(1);
            {
                type_university_window universityWindow(
                    current_hero, cell->get_university(), 0);
                universityWindow.CenterWindow(-1, -1);
                universityWindow.DoModal(0);
            }
            gpGame->SetInfoFlag(UniversityInfo, g_netLocalGamePos);
        }
        break;
    case WAGON:
        DoEventWagon(current_hero, cell, human_player);
        break;
    case WAR_MACHINE_FACTORY:
        if (!human_player) {
            AI_visit_war_factory(current_hero);
        } else {
            NormalDialog((*g_adventureEventText)[
                             ADV_EVENT_TEXT_WAR_MACHINE_FACTORY_PROMPT],
                         2, -1, -1, -1, 0, -1, 0, -1, 0, -1, 0);
            if (gpWindowManager->dialogReturn != DIALOG_RETURN_ACCEPT)
                break;
            short quantity = 4000;
            recruitUnit* unitRecruiter = new recruitUnit(
                current_hero, eCreatureBallista, &quantity,
                eCreatureFirstAidTent, &quantity,
                eCreatureAmmoCart, &quantity, eCreatureNone, 0);
            if (!unitRecruiter)
                MemError();
            gpExec->DoDialog(unitRecruiter);
            delete unitRecruiter;
        }
        break;
    case WAR_SCHOOL:
        DoEventWarSchool(current_hero, cell, human_player);
        break;
    case WARRIOR_TOMB:
        do_event_warrior_tomb(current_hero, cell, human_player);
        break;
    case WATER_WHEEL:
        do_event_water_wheel(current_hero, cell, human_player);
        break;
    case WATERING_HOLE:
        do_event_watering_hole(current_hero, cell, human_player);
        break;
    case WINDMILL:
        do_event_windmill(current_hero, cell, human_player);
        break;
    case WITCH_HUT:
        do_event_witch_hut(current_hero, cell, human_player);
        break;
    }
}

VA_COMPGEN(0x004aaa40, 0x5C, IMPLICIT_DTOR, type_university_window)
MAC_COMPGEN_ADDRESS(0x0b7a90, 0x98, IMPLICIT_DTOR, type_university_window)  // dc 0x9ce08

VA(0x004aaaa0, 0x110)
DC_ADDRESS(0x099abc, 0xf0)
MAC_ADDRESS(0x0b7b28, 0x194)
void advManager::DoEvent(NewmapCell* eventCell, type_point point)
{
    hero* thisHero = gpGame->GetCurrHero();

    Reseed(0, 0);
    EventSound(eventCell);
    DispatchEvent(thisHero, eventCell, point, true);

    UpdateRadar(true, true, false, false, false);
    advWindow->UpdateHeroLocators(-1, true, false);
    advWindow->UpdateTownLocators(-1, true, false);
    advWindow->UpdateQuestLogButton(true);
    advWindow->UpdateSpellButton(thisHero);
    advWindow->UpdateSleepButton(thisHero);
    UpdBottomView(1, 1, 1);
    advWindow->UpdateResourceDisplay(true, true);

    if (!gpSoundManager->MP3Playing)
        gpSoundManager->ResumeStream();
    if (gpGame->sMapHeader.m_victoryCondition.CheckForTotalCreatures())
        CheckEndGame(0);
    if (gpGame->sMapHeader.m_victoryCondition.CheckForTotalResources())
        CheckEndGame(0);
}

// The double loop walks the object's bounding box from its anchor
// BACKWARDS (the anchor is the bottom-right cell), and every cell that
// falls off the map is skipped rather than clamped. Inside, the cell's
// own four-byte object list is searched for this object's index and the
// hit is spliced out with vector::erase.

// The 0x18-byte CMCEraseObject goes out through SendMapChange, and the
// final SetEnvironmentOrigin re-centres on the radar origin offset by the
// adventure viewport's own (9, 8) - advManager::HERO_VIEW_TILE_X/Y, the
// pair type_cell_adjuster::get_trigger_cell tests its view cell against.
VA(0x004aabb0, 0x239)
DC_ADDRESS(0x099bac, 0x1ea)
MAC_ADDRESS(0x0b7cbc, 0x230)
void advManager::EraseObj(NewmapCell* thisCell, type_point point,
                          bool record)
{
    int objectIndex = thisCell->object_type_index;
    if (objectIndex == -1)
        return;
    if (objectIndex < 0)
        return;
    if (objectIndex >= map->Objects.size())
        return;

    CObject* object = &map->Objects[objectIndex];
    CObjectType* objectType = &map->ObjectTypes[object->TypeID];

    if (record)
        gpGame->record_erase_object(thisCell, point);

    for (int iy = 0; iy < objectType->Height; iy++) {
        if (object->y - iy < 0 || object->y - iy >= MAP_HEIGHT)
            continue;
        for (int ix = 0; ix < objectType->Width; ix++) {
            if (object->x - ix < 0 || object->x - ix >= MAP_WIDTH)
                continue;
            NewmapCell* cell = map->cell(object->x - ix,
                                             object->y - iy, object->z);
            for (NewmapCell::TObjectCell* entry = cell->ObjectCellList.begin();
                 entry != cell->ObjectCellList.end(); entry++) {
                if (entry->m_objectIndex == objectIndex) {
                    cell->ObjectCellList.erase(entry);
                    break;
                }
            }
            map->CalculateCellExtra(cell, 0);
        }
    }

    thisCell->m_extraInfo = -1;
    gpGame->SetupAdjacentMons();

    CMCEraseObject message(point);
    SendMapChange(&message);

    SetEnvironmentOrigin(get_map_center(), 1);
}

VA(0x004aadf0, 0x1DC)
DC_ADDRESS(0x099d98, 0x118)
MAC_ADDRESS(0x0b7eec, 0x164)
void advManager::HeroSwap(hero* leftHero, hero* rightHero)
{
    swapManager* manager = new swapManager(leftHero, rightHero);
    if (!manager)
        MemError();

    if (gbRemoteOn
        && g_currentPlayer->IsLocalHuman()
        && gpGame->IsHuman(rightHero->playerOwner)
        && rightHero->playerOwner != leftHero->playerOwner)
    {
        CTradeRequestMsg message(leftHero, rightHero);
        TransmitRemoteData(&message, rightHero->playerOwner, true, true);
    }

    gpExec->DoDialog(manager);
    delete manager;
    RedrawAdvScreen(1, 0);
}

VA(0x004aafd0, 0x431)
DC_ADDRESS(0x099eb0, 0x3d8)
MAC_ADDRESS(0x0b80c4, 0x4e4)
void advManager::TownEvent(NewmapCell* cell, type_point point,
                           unsigned char human_player)
{
    town* thisTown = gpGame->GetTown(
        gpGame->GetTownId(point.x, point.y, point.z));
    hero* currentHero = gpGame->GetCurrHero();
    int oldOwner = thisTown->playerOwner;

    DemobilizeCurrHero(false, true);

    if (gpGame->OnSameTeam(thisTown->playerOwner, g_netLocalGamePos)) {
        if (thisTown->playerOwner == g_netLocalGamePos
                && gpGame->sMapHeader.m_victoryCondition
                       .CheckForArtifactTransportWin(currentHero, point))
        {
            CheckEndGame(0);
            return;
        }
        if (human_player)
            thisTown->View(0);
        else
            AI_enter_town(currentHero, thisTown);
    } else if (!thisTown->get_army().HasCreatures()
               && (thisTown->occupyingHero < 0
                   || thisTown->occupyingHero == currentHero->id)) {
        if (thisTown->garrisonHero > -1) {
            HeroLoses(gpGame->GetHero(thisTown->garrisonHero), -1);
            thisTown->garrisonHero = -1;
        }
        gpGame->ClaimTown(thisTown->id, g_netLocalGamePos, false, true);
        thisTown->destroy_extra_capitol();
        gpGame->sMapHeader.m_lossCondition.CheckForDefeatedTownLoss(oldOwner,
                                                                 thisTown);
        CheckEndGame(0);
        if (gbGameOver)
            return;
        UpdateRadar(true, true, false, false, false);
        advWindow->UpdateHeroLocators(-1, true, true);
        advWindow->UpdateTownLocators(-1, true, true);
        if (gpGame->sMapHeader.m_victoryCondition
                .CheckForArtifactTransportWin(currentHero, point))
        {
            CheckEndGame(0);
            return;
        }
        if (human_player)
            thisTown->View(0);
        else
            AI_enter_town(currentHero, thisTown);
    } else {
        hero* defender;
        armyGroup* defendingArmy;

        if (thisTown->occupyingHero >= 0) {
            defender = gpGame->GetHero(thisTown->occupyingHero);
            if (thisTown->garrisonHero >= 0) {
                DoCombat(point, currentHero, &currentHero->heroArmy,
                         defender->playerOwner, NULL, defender, &defender->heroArmy,
                         -1, true, false);
                currentHero->CheckLevel();
                CheckEndGame(0);
                return;
            }
            defender->heroArmy.merge_armies(thisTown->get_army());
            defendingArmy = &defender->heroArmy;
        } else {
            if (thisTown->garrisonHero < 0)
                defender = NULL;
            else
                defender = gpGame->GetHero(thisTown->garrisonHero);
            defendingArmy = &thisTown->get_army();
        }

        if (DoCombat(point, currentHero, &currentHero->heroArmy,
                     thisTown->playerOwner, thisTown, defender, defendingArmy,
                     -1, true, false) == 0) {
            thisTown->garrisonHero = -1;
            gpGame->ClaimTown(thisTown->id, g_netLocalGamePos, false, true);
            thisTown->destroy_extra_capitol();
            if (gpGame->sMapHeader.m_lossCondition.CheckForDefeatedTownLoss(
                    oldOwner, thisTown))
                CheckEndGame(0);
            if (gbGameOver)
                return;
            UpdateRadar(true, true, false, false, false);
            advWindow->UpdateHeroLocators(-1, true, true);
            advWindow->UpdateTownLocators(-1, true, true);
        }
    }

    thisTown->GiveSpells(NULL);
    currentHero->CheckLevel();
    gpGame->sMapHeader.m_victoryCondition.CheckForTotalCreatures();
    gpGame->sMapHeader.m_victoryCondition.CheckForTotalResources();
    CheckEndGame(0);
}

// DC events.cpp:5397 retains game::GetMine; its result is named in the mine
// arm.
VA(0x004ab410, 0x632)
DC_ADDRESS(0x09a288, 0x2a0)
MAC_ADDRESS(0x0b85a8, 0x36c)
void advManager::EventSound(int eventID, int extraInfo)
{
    std::string sampleName;

    switch (eventID) {
    case MINE: {
        mine* currentMine = gpGame->GetMine(extraInfo);
        if (currentMine->m_guards.HasCreatures())
            sampleName = DATA_COMPGEN(0x00677898, mineGuardSampleName,
                                      "mystery.wav");
        else
            sampleName = DATA_COMPGEN(0x00677888, flagMineSampleName,
                                      "flagmine.wav");
        break;
    }
    case FLOTSAM:
    case LEAN_TO:
    case WAGON:
    case WATER_WHEEL:
    case WINDMILL:
        sampleName = DATA_COMPGEN(0x0067787c, genieSampleName, "Genie.wav");
        break;
    case SEPULCHER:
    case WARRIOR_TOMB:
        sampleName = DATA_COMPGEN(0x0067786c, graveyardSampleName, "Graveyard.wav");
        break;
    case ALTAR_OF_SACRIFICE:
    case BLACK_BOX:
    case BLACK_MARKET:
    case DEAD_GUY:
    case OBELISK:
    case PYRAMID:
    case THIEVES_DEN:
        sampleName = DATA_COMPGEN(0x00677860, mysterySampleName, "Mystery.wav");
        break;
    case CREATURE_BANK:
    case DERELICT_SHIP:
    case PRISON:
    case SHIPWRECK:
        sampleName = DATA_COMPGEN(0x00677854, rogueSampleName, "Rogue.wav");
        break;
    case BORDER_GUARD:
    case BORDER_TENT:
    case UNDERGROUND_GATE:
    case BORDER_GATE:
    case QUEST_GUARD:
        sampleName = DATA_COMPGEN(0x00677844, caveHeadSampleName, "Cavehead.wav");
        break;
    case CARTOGRAPHER:
    case COVER_OF_DARKNESS:
    case EYE_OF_MAGI:
    case HUT_OF_MAGI:
    case LIGHTHOUSE:
    case OBSERVATORY:
    case PILLAR_OF_FIRE:
        sampleName = DATA_COMPGEN(0x00677834, lighthouseSampleName, "Lighthouse.wav");
        break;
    case SEA_CHEST:
    case TREASURE_CHEST:
        sampleName = DATA_COMPGEN(0x00677828, chestSampleName, "Chest.wav");
        break;
    case CAMPFIRE:
    case IDOL_OF_FORTUNE:
    case MYSTICAL_GARDEN:
        sampleName = DATA_COMPGEN(0x00677818, experienceSampleName, "Expernce.wav");
        break;
    case CREATURE_GENERATOR_1:
    case CREATURE_GENERATOR_4:
    case GARRISON:
    case HILL_FORT:
    case REFUGEE_CAMP:
    case WAR_SCHOOL:
        sampleName = DATA_COMPGEN(0x00677808, militarySampleName, "Military.wav");
        break;
    case ARENA:
    case DEFENSE_TOWER:
    case MERC_CAMP:
        sampleName = DATA_COMPGEN(0x006777fc, nomadSampleName, "Nomad.wav");
        break;
    case ARTIFACT:
    case SHIPWRECK_SURVIVOR:
        sampleName = DATA_COMPGEN(0x006777ec, treasureSampleName, "Treasure.wav");
        break;
    case MAGIC_SCHOOL:
    case MAGIC_SPRING:
    case MAGIC_WELL:
        sampleName = DATA_COMPGEN(0x006777e0, faerieSampleName, "Faerie.wav");
        break;
    case LIBRARY:
    case POWER_SCHOOL:
    case SCHOLAR:
    case TRAINING_GROUNDS:
    case TREE_OF_KNOWLEDGE:
    case UNIVERSITY:
    case WITCH_HUT:
        sampleName = DATA_COMPGEN(0x006777d4, gazeboSampleName, "Gazebo.wav");
        break;
    case BUOY:
    case FOUNTAIN_OF_YOUTH:
    case OASIS:
    case RALLY_FLAG:
    case WATERING_HOLE:
        sampleName = DATA_COMPGEN(0x006777c8, moraleSampleName, "Morale.wav");
        break;
    case CLOVER_FIELD:
    case FAERIE_RING:
    case FOUNTAIN_OF_FORTUNE:
    case MERMAID:
        sampleName = DATA_COMPGEN(0x006777bc, luckSampleName, "Luck.wav");
        break;
    case GARDEN_OF_REVELATION:
    case SANCTUARY:
        sampleName = DATA_COMPGEN(0x006777a8, getProtectionSampleName, "GetProtection.wav");
        break;
    case SHRINE1:
    case SHRINE2:
    case SHRINE3:
    case TEMPLE:
        sampleName = DATA_COMPGEN(0x0067779c, templeSampleName, "Temple.wav");
        break;
    case OCEAN_BOTTLE:
    case SHIPYARD:
    case SIGN:
    case STABLES:
    case TAVERN:
    case TRADING_POST:
    case WAR_MACHINE_FACTORY:
        sampleName = DATA_COMPGEN(0x00677790, storeSampleName, "Store.wav");
        break;
    case DRAGON_CITY:
        sampleName = DATA_COMPGEN(0x00677784, dragonSampleName, "Dragon.wav");
        break;
    case SEER:
        sampleName = DATA_COMPGEN(0x00677778, questSampleName, "Quest.wav");
        break;
    case SIREN:
    case WHIRLPOOL:
        sampleName = DATA_COMPGEN(0x0067776c, dangerSampleName, "Danger.wav");
        break;
    }

    if (sampleName.size())
        // Mac uses channel 2 here; Windows retail passes 3.
        launch_sample(sampleName.c_str(), -1, 3);
}

// Original: advManager::RecruitEvent; events.cpp:5568
// Inlined into Complete's refugee-camp handler.
DC_ADDRESS(0x09a528, 0x86)
MAC_ADDRESS(0x0b8914, 0xa8)
short advManager::RecruitEvent(hero* who, TCreatureType creature, short available)
{
    if (who->belongs_to_human()) {
        recruitUnit dialog(&who->heroArmy, 0, creature, &available,
                           eCreatureNone, NULL, eCreatureNone, NULL,
                           eCreatureNone, NULL);
        gpExec->DoDialog(&dialog);
    } else {
        AI_RecruitRefugees(who, creature, &available);
    }
    return available;
}

VA(0x004aba50, 0x361)
DC_ADDRESS(0x09a5b0, 0x2e6)
MAC_ADDRESS(0x0b89bc, 0x2ec)
void advManager::GeneratorEvent(hero* who, NewmapCell* eventCell, type_point point)
{
    int id = gpGame->GetGeneratorId(point.x, point.y, point.z);
    generator& currentGenerator = gpGame->generatorPool[id];

    if (currentGenerator.get_owner() == g_netLocalGamePos) {
        bool canRecruit = false;
        std::string result;

        for (int i = 0; i < 4; i++) {
            TCreatureType creature = currentGenerator.type[i];
            if (creature == eCreatureNone)
                continue;

            if (akCreatureTypeTraits[creature].level != 0) {
                canRecruit = true;
                continue;
            }

            if (currentGenerator.population[i] == 0) {
                result += format_string((*g_generalText)[GENERAL_TEXT_NO_CREATURES_TO_RECRUIT_FORMAT],
                    akCreatureTypeTraits[creature].m_plural_name);
            } else if (!who->heroArmy.Add(creature,
                                      currentGenerator.population[i], -1)) {
                result += format_string((*g_generalText)[GENERAL_TEXT_RECRUIT_INSUFFICIENT_PROVISIONS_FORMAT],
                    GetArmyName(creature, currentGenerator.population[i]));
            } else {
                currentGenerator.population[i] = 0;
            }
        }

        if (result.length() > 0) {
            NormalDialog(result.c_str(), NORMAL_DIALOG_DEFAULT, -1, -1, -1, 0,
                         -1, 0, -1, 0, -1, 0);
        }

        if (!canRecruit)
            return;
    }

    recruitUnit* manager = new recruitUnit(&who->heroArmy, 0,
        currentGenerator.type[0], &currentGenerator.population[0],
        currentGenerator.type[1], &currentGenerator.population[1],
        currentGenerator.type[2], &currentGenerator.population[2],
        currentGenerator.type[3], &currentGenerator.population[3]);
    if (!manager)
        MemError();

    manager->view_only = currentGenerator.get_owner() != g_netLocalGamePos
                         && currentGenerator.get_owner() >= 0;
    gpExec->DoDialog(manager);
    delete manager;
}

// townmgr.obj's creature-type join report (0x5d11d0, reconstructed there),
// repeated for the creature-bank joiner arm; monsters_join and
// monsters_sell_out use the declaration above.
void do_monster_join_dialog(hero* inHero, TCreatureType type, int amount);

// E:\gamedcs\events.cpp:5661
// DC proves the original cText parameter is char*, even though this version
// never reads it. All three active source callers supply an empty literal.
// Native reward-list review: Mac 0xb906c..0xb90b0 retains two separate
// character append sites, supporting the existing if/else operators below.
// Retail expands the comma arm's append (_Xlen/_Grow/_Eos chain). A
// four-state family of resource declaration order and independent
// artifact/list counters reproduced two distinct objects without score
// movement; keep this form.
// The gold-after-artifacts test uses size() > 0 (retail keeps the sar; != 0
// folds to a mask test, 98.71 -> 98.81). DC 5737/5742 store the resource
// count into resource.m_qualifier and format that member, as retail's
// [ebp-0x20] reload does. Alone it starves the ", " append expansion
// (89.69%: one budget unit short); reading the guard slot directly in the
// leader scan, without the unevidenced `type` copy, restores it (100%).
VA(0x004abdc0, 0x6D0)
DC_ADDRESS(0x09a898, 0x532)
MAC_ADDRESS(0x0b8ca8, 0x618)  // anchor-callee ExtraInfoUnion::get_creature_bank, ret 0x14=p6
int advManager::CreatureBankEvent(hero* who, NewmapCell* cell, char* cText, type_point point, unsigned char human_player)
{
    type_creature_bank& bank = cell->get_creature_bank();
    TCreatureType leaderMonster = eCreatureNone;
    long creatureCount = bank.guards.get_creature_total();
    if (human_player) {
        int best = 0;
        for (int i = 0; i < armyGroup::ARMY_GROUP_SLOT_COUNT; i++) {
            if (bank.guards.m_armies[i] != eCreatureNone
                && akCreatureTypeTraits[bank.guards.m_armies[i]].AI_value > best) {
                best = akCreatureTypeTraits[bank.guards.m_armies[i]].AI_value;
                leaderMonster = TCreatureType(bank.guards.m_armies[i]);
            }
        }
    }

    DemobilizeCurrHero(false, true);
    int seed = point.y * 0x36814 + point.z * 0x3d0b5 + point.x * 0x29875
               + 0x14075;
    SRand(seed);
    int winner = DoCombat(point, who, &who->heroArmy, -1, NULL, NULL, &bank.guards,
                          seed, true, true);
    MobilizeCurrHero(0, false, true);
    if (winner)
        return 0;

    if (human_player) {
        std::vector<type_dialog_resource> resources;
        std::vector<std::string> rewardStrings;
        std::string result;
        type_dialog_resource resource;

        if (bank.reward_creatures > 0) {
            resource.resource = RES_MONSTER;
            resource.qualifier = bank.reward_creature;
            resources.push_back(resource);
            result = format_string(
                DATA_COMPGEN(0x006778a4, resourceQuantityFormat, "%d %s"),
                bank.reward_creatures,
                GetArmyName(bank.reward_creature, bank.reward_creatures));
            rewardStrings.push_back(result);
        }

        unsigned int i;
        for (i = 0; i < bank.artifacts.size(); i++) {
            resource.resource = RES_ARTIFACT;
            resource.qualifier = bank.artifacts[i];
            resources.push_back(resource);
            result = format_string(
                (*g_adventureEventText)[ADV_EVENT_TEXT_ARTIFACT_NAME_WITH_ARTICLE_FORMAT],
                akArtifactTraits[bank.artifacts[i]].m_name);
            rewardStrings.push_back(result);
        }

        for (int j = 0; j <= 6; j++) {
            if (bank.resources[j] > 0) {
                resource.resource = j;
                resource.qualifier = bank.resources[j];
                if (j == GOLD && bank.artifacts.size() > 0)
                    resource.resource = RES_SMALL_GOLD;
                resources.push_back(resource);
                result = format_string(
                    DATA_COMPGEN(0x006778a4, resourceQuantityFormat,
                                 "%d %s"),
                    resource.qualifier, gResourceNames[j]);
                rewardStrings.push_back(result);
            }
        }

        result = rewardStrings[0];
        for (i = 1; i < rewardStrings.size(); i++) {
            if (i == rewardStrings.size() - 1)
                result += (*g_generalText)[GENERAL_TEXT_LIST_AND];
            else
                result += ", ";
            result += rewardStrings[i];
        }

        // Retail FuncInfo 0x64c8e0 has eight states: rewardText (ebp-0x64,
        // state 6) is alive before the formatted temporary (ebp-0x74, state
        // 7, nested in 6) that is assigned into it, so the line is default
        // constructed and then assigned (85.35 -> 89.48%). The initializer
        // form yields seven states.
        std::string rewardText;
        rewardText = format_string(
            (*g_adventureEventText)[ADV_EVENT_TEXT_CREATURE_BANK_REWARD_FORMAT],
            GetArmyName(leaderMonster, creatureCount), result.c_str());
        extended_dialog(rewardText.c_str(), resources, -1, -1, 0);
    }

    if (bank.reward_creatures > 0) {
        if (!who->heroArmy.Add(bank.reward_creature, bank.reward_creatures,
                           -1)) {
            if (human_player)
                do_monster_join_dialog(
                    who, bank.reward_creature,
                    bank.reward_creatures);
            else
                AI_join_decision(who,
                                 bank.reward_creature,
                                 bank.reward_creatures);
        }
    }

    unsigned int k;
    for (k = 0; k < bank.artifacts.size(); k++) {
        type_artifact artifact(bank.artifacts[k]);
        who->GiveArtifact(artifact, 1, 1);
    }

    for (int m = 0; m <= 6; m++)
        who->GiveResource(m, bank.resources[m]);

    // Windows and Mac retail both store the bit in place; no setter call.
    cell->m_creatureBankInfo.empty = 1;
    who->CheckLevel();
    return 1;
}

VA(0x004ac490, 0xEE)
DC_ADDRESS(0x09adcc, 0x166)
MAC_ADDRESS(0x0b9324, 0x15c)
void advManager::do_event_undead_lair(hero* current_hero, NewmapCell* cell, const char* question_text, const char* empty_text, const char* reward_text, unsigned long visited_flag, type_point point)
{
    unsigned char human_player = current_hero->belongs_to_human();
    if (human_player) {
        NormalDialog(question_text, NORMAL_DIALOG_YESNO, -1, -1,
                     -1, 0, -1, 0, -1, 0, -1, 0);
        if (gpWindowManager->dialogReturn == DIALOG_RETURN_DECLINE)
            return;
    } else if (AI_value_of_event(current_hero, point) <= 0) {
        return;
    }

    cell->SetCellVisited(current_hero->playerOwner);
    if (cell->m_extraInfo & 0x2000000) {
        if (human_player)
            NormalDialog(empty_text, NORMAL_DIALOG_DEFAULT, -1, -1,
                         RES_BAD_MORALE, 0, -1, 0, -1, 0, -1, 0);
        if (current_hero->flags & visited_flag)
            return;
        current_hero->flags |= visited_flag;
        current_hero->moraleBonus--;
        return;
    }

    CreatureBankEvent(current_hero, cell, "", point,
                      human_player);
}

// E:\gamedcs\events.cpp:5851.
VA(0x004ac580, 0x3A7)
DC_ADDRESS(0x09af34, 0x480)
MAC_ADDRESS(0x0b9480, 0xb98)  // dc-bracket forced, ret 0x2c=p12 (unique)
int advManager::CombatMonsterEvent(hero* who, TCreatureType monType, int* numMons,
                                   NewmapCell* eventCell, type_point point,
                                   TCreatureType monType2, int numMons2,
                                   int numGroups2, TCreatureType monType3,
                                   int numMons3, int numGroups3)
{
    DATA(0x006776e0) static double threshold[6] = { 3.0, 2.0, 1.5, 1.0, 0.67, 0.5 };
    DATA(0x0063df94) static const int reorderMap[armyGroup::ARMY_GROUP_SLOT_COUNT][armyGroup::ARMY_GROUP_SLOT_COUNT][armyGroup::ARMY_GROUP_SLOT_COUNT] = {
        {
            { 0, 0, 0, 0, 0, 0, 0 },
            { 0, 0, 0, 0, 0, 0, 0 },
            { 0, 0, 0, 0, 0, 0, 0 },
            { 0, 0, 0, 0, 0, 0, 0 },
            { 0, 0, 0, 0, 0, 0, 0 },
            { 0, 0, 0, 0, 0, 0, 0 },
            { 0, 0, 0, 0, 0, 0, 0 }
        },
        {
            { 1, 2, 3, 0, 4, 5, 6 },
            { 1, 2, 0, 3, 6, 4, 5 },
            { 1, 5, 2, 0, 3, 6, 4 },
            { 1, 4, 2, 0, 5, 3, 6 },
            { 3, 1, 4, 0, 5, 2, 6 },
            { 2, 3, 0, 4, 1, 5, 6 },
            { 1, 2, 3, 0, 4, 5, 6 }
        },
        {
            { 2, 3, 0, 4, 1, 5, 6 },
            { 2, 0, 3, 6, 4, 1, 5 },
            { 2, 0, 5, 3, 6, 1, 4 },
            { 4, 0, 2, 5, 3, 1, 6 },
            { 3, 0, 4, 2, 5, 1, 6 },
            { 2, 3, 0, 4, 1, 5, 6 },
            { 0, 0, 0, 0, 0, 0, 0 }
        },
        {
            { 3, 0, 4, 1, 5, 2, 6 },
            { 0, 3, 1, 6, 4, 2, 5 },
            { 0, 3, 5, 1, 6, 4, 2 },
            { 0, 4, 1, 3, 5, 2, 6 },
            { 3, 0, 4, 1, 5, 2, 6 },
            { 0, 0, 0, 0, 0, 0, 0 },
            { 0, 0, 0, 0, 0, 0, 0 }
        },
        {
            { 0, 4, 1, 5, 2, 6, 3 },
            { 0, 4, 1, 6, 2, 5, 3 },
            { 0, 5, 1, 4, 2, 6, 3 },
            { 0, 4, 1, 5, 2, 6, 3 },
            { 0, 0, 0, 0, 0, 0, 0 },
            { 0, 0, 0, 0, 0, 0, 0 },
            { 0, 0, 0, 0, 0, 0, 0 }
        },
        {
            { 0, 1, 5, 2, 6, 3, 4 },
            { 0, 1, 5, 2, 6, 3, 4 },
            { 0, 1, 5, 2, 6, 3, 4 },
            { 0, 0, 0, 0, 0, 0, 0 },
            { 0, 0, 0, 0, 0, 0, 0 },
            { 0, 0, 0, 0, 0, 0, 0 },
            { 0, 0, 0, 0, 0, 0, 0 }
        },
        {
            { 0, 1, 2, 6, 3, 4, 5 },
            { 0, 1, 2, 6, 3, 4, 5 },
            { 0, 0, 0, 0, 0, 0, 0 },
            { 0, 0, 0, 0, 0, 0, 0 },
            { 0, 0, 0, 0, 0, 0, 0 },
            { 0, 0, 0, 0, 0, 0, 0 },
            { 0, 0, 0, 0, 0, 0, 0 }
        }
    };

    DemobilizeCurrHero(false, true);

    const int eventSeed = point.x * 0x3c907 + point.z * 0x4bb5f
                     + point.y * 0x4386d + 0x25ea7;
    SRand(eventSeed);

    int combatValue = akCreatureTypeTraits[monType].AI_value * *numMons;
    if (monType2 != eCreatureNone)
        combatValue += akCreatureTypeTraits[monType2].AI_value * numMons2;
    if (monType3 != eCreatureNone)
        combatValue += akCreatureTypeTraits[monType3].AI_value * numMons3;

    // DC events.cpp:5883 computes AI value * (primary skills + 40) / 40;
    // 5884 overwrites ratio with the unweighted double quotient. Mac
    // 0xb9590/0xb9598/0xb95a0 retains the three calls but drops the dead
    // integer arithmetic. Keep both meaningful expressions and one ratio.
    // Retail reuses one qword slot for the numerator, denominator and result;
    // the embedded assignment is the only source form that reproduces that
    // x87 reload order; split statements and explicit casts keep a second slot.
    double ratio = who->heroArmy.get_AI_value()
        * (who->get_primary_skill_total() + 40) / 40;
    ratio = (ratio = static_cast<double>(who->heroArmy.get_AI_value())) / combatValue;

    int numGroups = 7;
    for (int thresholdIndex = 5;
         thresholdIndex > 0 && ratio >= threshold[thresholdIndex];
         --thresholdIndex)
        --numGroups;

    int chance = Random(1, 100);
    if (chance <= 20)
        --numGroups;
    if (chance >= 80 && numGroups < armyGroup::ARMY_GROUP_SLOT_COUNT)
        ++numGroups;

    if (monType2 != eCreatureNone)
        numGroups -= numGroups2;
    if (monType3 != eCreatureNone)
        numGroups -= numGroups3;
    if (numGroups < 1)
        numGroups = 1;
    if (numGroups > *numMons)
        numGroups = *numMons;

    // Before normalization: army_group.
    armyGroup armyGroupForCombat;
    for (int i = 0; i < numGroups; ++i) {
        armyGroupForCombat.armies[i] = monType;
        armyGroupForCombat.numTroops[i] = *numMons / numGroups
                                  + (*numMons % numGroups > i);
    }

    // Mac 0xb9990 and DC events.cpp:5923 call SRandom. Windows folds
    // Random/SRandom at 0x50b230, so its relocation label cannot choose
    // between them. Both creature helpers retain their version-aware
    // game wrappers, which contain the DC-named global helper calls.
    if (gpGame->isBaseCreature(monType)
        && numGroups > 1
        && monType2 == eCreatureNone
        && monType3 == eCreatureNone
        && SRandom(1, 100) <= 50) {
        TCreatureType upgraded = gpGame->upgradedCreatureType(monType);
        armyGroupForCombat.armies[numGroups / 2] = upgraded;
    }

    int totalGroups = numGroups;
    if (monType2 != eCreatureNone) {
        for (int i = 0; i < numGroups2; ++i) {
            armyGroupForCombat.armies[numGroups + i] = monType2;
            armyGroupForCombat.numTroops[numGroups + i] =
                numMons2 / numGroups2 + (numMons2 % numGroups2 > i);
        }
        totalGroups += numGroups2;
    }

    if (monType3 != eCreatureNone) {
        for (int i = 0; i < numGroups3; ++i) {
            armyGroupForCombat.armies[totalGroups + i] = monType3;
            armyGroupForCombat.numTroops[totalGroups + i] =
                numMons3 / numGroups3 + (numMons3 % numGroups3 > i);
        }
    }

    if (monType2 != eCreatureNone || monType3 != eCreatureNone) {
        int tempNumTroops[armyGroup::ARMY_GROUP_SLOT_COUNT];
        TCreatureType tempArmies[armyGroup::ARMY_GROUP_SLOT_COUNT];
        // DC names both arrays; Mac copies their slots without memcpy calls.
        for (int slot = 0; slot < armyGroup::ARMY_GROUP_SLOT_COUNT; ++slot) {
            tempArmies[slot] = armyGroupForCombat.armies[slot];
            tempNumTroops[slot] = armyGroupForCombat.numTroops[slot];
        }
        for (int i = 0; i < armyGroup::ARMY_GROUP_SLOT_COUNT; ++i) {
            armyGroupForCombat.armies[i] =
                tempArmies[reorderMap[numGroups][numGroups3][i]];
            armyGroupForCombat.numTroops[i] =
                tempNumTroops[reorderMap[numGroups][numGroups3][i]];
        }
    }

    int result = DoCombat(point, who, &who->heroArmy, -1, NULL, NULL,
                          &armyGroupForCombat, eventSeed, true, false);
    *numMons = armyGroupForCombat.get_creature_total(monType);
    MobilizeCurrHero(0, false, true);
    return result;
}

// The owner byte is read into a local before Deallocate runs and only spent
// afterwards, because the hero record does not survive the call.
// The whole fizzle is FizzleCenter inlined at its only call site.
VA(0x004ac930, 0x163)
DC_ADDRESS(0x09b3b4, 0x94)
MAC_ADDRESS(0x0ba018, 0xd8)
void advManager::HeroLoses(hero* who, int vanish_sound)
{
    if (!who)
        return;

    CompleteDraw(false);
    UpdateScreen(0, 0);

    int owner = who->playerOwner;
    who->Deallocate(true, false);
    FizzleCenter(vanish_sound);

    UpdateRadar(true, true, false, false, false);
    advWindow->UpdateHeroLocators(-1, true, true);
    if (gpGame->sMapHeader.m_lossCondition.heroKilled(who)) {
        gpGame->sMapHeader.m_lossCondition.playerLoser = owner;
        CheckEndGame(0);
    }
}

VA(0x004acaa0, 0x106)
DC_ADDRESS(0x09b448, 0x11a)
MAC_ADDRESS(0x0ba0f0, 0x16c)
void advManager::DoWhirlpool(hero* who)
{
    if (!gpGame->IsHuman(who->playerOwner))
        return;
    if (who->IsWieldingArtifact(eArtifactSeaCaptainsHat))
        return;

    int weakestValue = 99999999;
    int weakestArmy = -1;
    for (int i = 0; i < armyGroup::ARMY_GROUP_SLOT_COUNT; ++i) {
        if (who->heroArmy.numTroops[i] > 0) {
            int value = who->heroArmy.numTroops[i]
                * akCreatureTypeTraits[who->heroArmy.m_armies[i]].baseFightValue;
            if (value < weakestValue) {
                weakestArmy = i;
                weakestValue = value;
            }
        }
    }

    if (who->heroArmy.GetNumArmies() > 1) {
        who->heroArmy.numTroops[weakestArmy] >>= 1;
        if (!who->heroArmy.numTroops[weakestArmy])
            who->heroArmy.m_armies[weakestArmy] = eCreatureNone;
    } else if (who->heroArmy.numTroops[weakestArmy] > 1) {
        who->heroArmy.numTroops[weakestArmy] >>= 1;
    }

    NormalDialog((*g_adventureEventText)[ADV_EVENT_TEXT_WHIRLPOOL],
                 NORMAL_DIALOG_DEFAULT, -1, -1, -1, 0, -1, 0, -1, 0, -1, 0);
}

VA(0x004acbb0, 0xE4)
DC_ADDRESS(0x09b564, 0x10c)
MAC_ADDRESS(0x0ba25c, 0x10c)
void advManager::FizzleCenter(int whichSound)
{
    if (!bShowIt)
        return;
    switch (whichSound) {
    case FIZZLE_SOUND_KILL_FADE:
        strcpy(gText, DATA_COMPGEN(0x00677740, killFadeSampleName, "killfade.82M"));
        break;
    case FIZZLE_SOUND_PICKUP:
        sprintf(gText,
                DATA_COMPGEN(0x00670268, pickupSampleFormat, "pickup%02d.82M"),
                Random(1, 7));
        break;
    default:
        return;
    }
    // Mac uses channel 2 here; Windows retail passes 3.
    launch_sample(gText, -1, 3);
    gpMouseManager->HidePointer();
    gpWindowManager->SaveFizzleSourceX(0xc0, 0xa0, 0xe0, 0xe0);
    CompleteDraw(false);
    gpWindowManager->FizzleForwardX(0xc0, 0xa0, 0xe0, 0xe0, 0x41);
    gpMouseManager->ShowPointer(false);
}

VA(0x004acca0, 0xC3)
DC_ADDRESS(0x09b670, 0x118)
MAC_ADDRESS(0x0ba368, 0x134)
void advManager::DoAIEvent(NewmapCell* cell, hero* current_hero, type_point point)
{
    if (point.x == current_hero->targetX
        && point.y == current_hero->targetY
        && point.z == current_hero->targetZ)
        current_hero->targetX = current_hero->targetY = -1;

    current_hero->currMobility = max(--current_hero->currMobility, 0);
    DispatchEvent(current_hero, cell, point, false);

    if (current_hero->playerOwner != -1)
        current_hero->CheckLevel();
    if (gpGame->sMapHeader.m_victoryCondition.CheckForTotalCreatures())
        CheckEndGame(0);
    if (gpGame->sMapHeader.m_victoryCondition.CheckForTotalResources())
        CheckEndGame(0);
}

VA(0x004acd70, 0x365)
DC_ADDRESS(0x09b788, 0x1e8)
MAC_ADDRESS(0x0ba49c, 0x330)
int advManager::DoNetCombat(CNetMsg* netMsg)
{
    hero* leftHero = NULL;
    armyGroup* leftArmyGroup = NULL;
    town* rightTown = NULL;
    hero* rightHero = NULL;
    armyGroup* rightArmyGroup = NULL;
    int rightPlayer = -1;

    CCombatInitMsg combatInitMsg;
    combatInitMsg.readMessage(netMsg);

    if (IsIconic(hwndApp))
        ShowWindow(hwndApp, SW_RESTORE);
    SetForegroundWindow(hwndApp);

    int fromWho;
    type_point point;
    int seed;
    signed char winner;
    ReceiveHeroTownData(&combatInitMsg, &fromWho, point,
                        &leftHero, &leftArmyGroup, &rightPlayer,
                        &rightTown, &rightHero, &rightArmyGroup,
                        &seed, &winner,
                        &gbRetreatWin, &gbSurrenderWin);

    int leftPlayer = leftHero->playerOwner;
    if (gbRemoteOn && !gbThisNetGotAdventureControl) {
        if (rightHero)
            SetHeroContext(rightHero->id, 0, true, true);
        else if (rightTown)
            SetTownContext(rightTown->id, true, true);
    }

    winner = DoCombat(point, leftHero, leftArmyGroup, rightPlayer,
                      rightTown, rightHero, rightArmyGroup, seed, false, false);

    if (!gpGame->IsHuman(leftPlayer))
        SendHeroTownData(point, leftHero, leftArmyGroup, rightPlayer,
                         rightTown, rightHero, rightArmyGroup, seed,
                         fromWho, winner,
                         gbRetreatWin, gbSurrenderWin);

    if (leftArmyGroup)
        delete leftArmyGroup;
    if (rightArmyGroup)
        delete rightArmyGroup;
    if (rightTown)
        delete rightTown;
    if (rightHero)
        delete rightHero;
    if (leftHero)
        delete leftHero;

    gbRetreatWin = 0;
    gbSurrenderWin = 0;
    return 1;
}

// The combat-init payload's two serializers, slots 0 and 1 of vtable
// 0x63e508. Their scalar prefix is written by SendHeroTownData and read
// back by ReceiveHeroTownData; the tail hands the five sub-objects to the
// serializers they own - armyGroup's, town's and hero's - with the
// CURRENT save version baked in, because a net packet is never a
// back-level file.
const int g_netCombatSaveVersion = 42;

VA(0x004ad1f0, 0x148)
MAC_ADDRESS(0x0ba8b4, 0x290)  // anchor-vtable 0x63e508 slot 0; anchor-callee town::load + hero::load, retail-only
unsigned char CCombatInitMsg::read(TAbstractFile* infile)
{
    infile->read(&m_point, sizeof(m_point));
    m_leftHero = readValue<char>(infile) != 0;
    m_rightTown = readValue<char>(infile) != 0;
    m_rightHero = readValue<char>(infile) != 0;
    m_seed = readValue<int>(infile);
    m_winner = readValue<char>(infile);
    m_retreatWin = readValue<char>(infile) != 0;
    m_combatSurrender = readValue<char>(infile) != 0;
    m_leftOwner = readValue<char>(infile);
    m_leftGold = readValue<int>(infile);
    m_rightOwner = readValue<char>(infile);
    m_rightGold = readValue<int>(infile);

    m_leftArmyGroup.load(infile);
    m_rightArmyGroup.load(infile);
    m_town.load(infile, g_netCombatSaveVersion);
    m_leftHeroData.load(infile, g_netCombatSaveVersion);
    m_rightHeroData.load(infile, g_netCombatSaveVersion);
    return 1;
}

// The mirror. `write` is const across this whole message family - it is
// the base class's virtual - while every sub-object's own save() is not,
// so the five member calls share one mutable alias.
VA(0x004ad340, 0x126)
MAC_ADDRESS(0x0bab44, 0x228)  // anchor-vtable 0x63e508 slot 1; anchor-callee town::save + hero::save, retail-only
unsigned char CCombatInitMsg::write(TAbstractFile* outfile) const
{
    CCombatInitMsg* record = const_cast<CCombatInitMsg*>(this);

    outfile->write(&m_point, sizeof(m_point));
    writeValue<char>(outfile, m_leftHero);
    writeValue<char>(outfile, m_rightTown);
    writeValue<char>(outfile, m_rightHero);
    writeValue<int>(outfile, m_seed);
    writeValue<char>(outfile, m_winner);
    writeValue<char>(outfile, m_retreatWin);
    writeValue<char>(outfile, m_combatSurrender);
    writeValue<char>(outfile, m_leftOwner);
    writeValue<int>(outfile, m_leftGold);
    writeValue<char>(outfile, m_rightOwner);
    writeValue<int>(outfile, m_rightGold);

    record->m_leftArmyGroup.save(outfile);
    record->m_rightArmyGroup.save(outfile);
    record->m_town.save(outfile);
    record->m_leftHeroData.save(outfile);
    record->m_rightHeroData.save(outfile);
    return 1;
}

// E:\gamedcs\events.cpp:6248/6261 - the RAII pause DoCombat holds across a
// whole battle; the class shape lives in events.h. Inlined at DoCombat's
// entry and at each of its two returns: Pause() plus the solo-seat marking
// on the way in; Resume() plus the seat clearing - gated on this machine
// still being the solo seat - on the way out.
// E:\gamedcs\events.cpp:6248
DC_ADDRESS(0x09ce40, 0x70)
inline CTurnDurationPause::CTurnDurationPause()
{
    g_turnDuration.Pause();
    if (g_goSolo) {
        gpGame->player[g_soloPos].isLocal = 1;
        gpGame->player[g_soloPos].isHuman = 1;
    }
}

// E:\gamedcs\events.cpp:6261
// This is a written destructor.
VA(0x004ae9b0, 0x50)
DC_ADDRESS(0x09ceb0, 0x74)
MAC_ADDRESS(0x0bc600, 0xc0)
inline CTurnDurationPause::~CTurnDurationPause()
{
    g_turnDuration.Resume();
    if (g_goSolo && g_netLocalGamePos == g_soloPos) {
        gpGame->player[g_soloPos].isLocal = 0;
        gpGame->player[g_soloPos].isHuman = 0;
    }
}

// cText/alternate_layout ride to SetupCombat; bFinishHeroes gates the
// level-pick wait.  All callees are already declared (cmbtmgr.h,
// remotedlg.h, exec.h, game.h).
// Spell-array consolidation: removing army's duplicate spellInfluence
// overlay makes its copy constructor exact, but moves this body's current
// score 98.5379 -> 98.1758 without changing its source. Disposable Gruntz
// forest search (seed 20260906, baseline + 16 variants per placement):
// before this function all variants retain 98.1758; before TU includes,
// two islands appear and 10 variants recover 98.5379. No probe declarations
// are retained. The later retail-proven TPalette16 consolidation recovers
// 98.5379 in production without noise; preserve both canonical types.
// Goto audit: DC line 6482 destroys CWaitForRemoteBattleDlg before branching
// to the common aftermath (dc 0x9bd66 -> 0x9c012). A bool/byte remote-battle
// result guarding local setup scores 92.5247%; a breakable for scope scores
// 92.5181%, and do/while with break scores 71.2640%, versus 98.5379%.
// The direct forward exit to combatFinished preserves the dialog's destruction
// before the common aftermath. With canonical finish helpers it is byte-flat
// against the former do/while(0)+continue model (95.6234), without an artificial
// one-iteration loop or an outer scope around the aftermath.
// DC 6654..6670 restores HeroLoses calls and left/right/neither case order,
// replacing three pasted helper expansions and all four inline-depth pins.
// This recovers retail's three retained FizzleCenter calls followed by three
// retained HeroLoses calls. GetArmyName(1/2), Game::get_cell and text operator[]
// raise that unpinned model from 93.9236 to 95.6386; DC's sText[256] and SRandom
// give 95.6234. The old pinned implementation was 97.9862, not an unpinned peak.
// Remaining calls: town cleanup uses _Tidy instead of delete; CNetMsg's ctor
// remains out of line; the final CTurnDurationPause destructor also remains
// a call. CCombatInitMsg's destructor now correctly stays out of line.
// DC uses DestroyMsg for its pointer payload; Complete's independently proven
// CWaitForRemoteBattleDlg owns the payload by value, so no DestroyMsg is added.
// Mac 0xbb1a0 passes the embedded payload at dialog+0x78. After setting the
// winner, 0xbbcb8..0xbbd08 destroys the pause handler, payload members and
// dialog base on both received/not-received exits, matching its implicit dtor.
// Logical bool/byte replay spellings are byte-flat. A direct stats argument
// does not compile: the DC member records independently prove stats private.
// Pause-guard source tests (header declaration versus CPP-owned in-class or
// ordinary out-of-class bodies) are flat at 95.6234 and keep its dtor exact.
// DC netmsg.h:488..494 confirms CHeroLevelUpdateMsg's two memcpy calls, not
// counted loops; Mac's numSSs store ahead of its first BlockMoveData puts
// both scalar stores before the copies (netmsg.h), as retail schedules them.
// Quick combat keeps DC 6326..6356's if/else winner and its winner == 0 /
// winner == 1 selection (loser first, as DC and Mac 0xbafc0 store it); VC6
// threads the known winner, which puts retail's winner = 1 arm after the
// epilogue. Windows retail has no draw arm there (Mac 0xbaf6c's draw check
// is not folded: 90.81%).
// Original DC public ?DoCombat@advManager@@QAAHUtype_point@@PAVhero@@
// PAVarmyGroup@@JPAVtown@@12H_N4@Z proves both trailing flags bool.
// Retail calls SRandom for the default seed. The replay flag is cleared and
// then set under both solo conditions (retail `xor al,al` ahead of the
// tests), not selected by a ternary: 95.53 -> 96.99%. DC 6255/6256 write the
// pause's solo-seat marking as two statements in events.cpp, isLocal first,
// and retail re-indexes the player row for the second byte store; that
// costs the constructor 69 inline units, which leaves the final pause
// destructor 68 of its 72 (96.22%, against 96.99% for a shared-row helper).
// Single-statement bodies are unbraced, as DC's consecutive line records
// show (6308/6309, 6326..6329, 6538..6541, 6683/6684, against 6696/6697's
// own brace line). With the threaded quick-combat selection that keeps the
// final CTurnDurationPause destructor and the HeroLoses expansions as retail
// (97.82 -> 97.85%); DC's gbInCombat-before-saves order and loser-first
// combatFinished arms give 97.88%. Braced bodies push the fourth HeroLoses
// site over its budget (93.38%).
// MAKELONG packs the necromancy dialog's count/type qualifier (97.88 ->
// 97.90%).
// Retail expands the town delete's string _Tidy and keeps both hero
// deletes' calls; see the draw-arm note below for the budget that does it.
// The default seed is Random, not SRandom: DC line 6309 and Mac's bl to
// random (0x130cf4) agree; the pickup sample keeps SRandom (DC 6628).
// DC 6336..6362 and Mac 0xbaf6c also keep a draw arm in the quick-combat
// path (both CheckForHeroDefeatWin calls, then the winner/loser arm), with
// its own loser/winning_player pair (DC sp+0x5c/0x58, against the
// aftermath's sp+0x54/0x50). DC 6535 compares both heroes' tactics bytes
// directly; this DC body keeps every header inline out of line and has no
// hero.h residue, so no getSecondarySkill call. VC6 folds the draw arm, but
// its front-end size gives the town delete's nested _Tidy the budget retail
// spends on it while the fourth HeroLoses site still stays a call
// (98.27 -> 99.62%). Alone, the draw arm expands that fourth site (94.66%).
VA(0x004ad470, 0x1531)
DC_ADDRESS(0x09b970, 0x9ec)
MAC_ADDRESS(0x0bad6c, 0x1770)  // anchor-callee CTurnDuration::Pause, ret 0x28=p11 (unique)
int advManager::DoCombat(type_point point, hero* leftHero, armyGroup* leftArmyGroup, long iRightPlayer, town* rightTown, hero* rightHero, armyGroup* rightArmyGroup, int iSeed, bool bFinishHeroes, bool alternate_layout)
{
    int leftPlayer = leftHero ? leftHero->playerOwner : -1;
    hero* loser;
    int winningPlayer;  // DC winning_player
    CTurnDurationPause turnDurationPause;

    unsigned char rightHuman =
        iRightPlayer >= 0 && gpGame->IsHuman(iRightPlayer);
    unsigned char leftHuman = leftPlayer >= 0 && gpGame->IsHuman(leftPlayer);
    if (iSeed == -1)
        iSeed = Random(1, 1000);
    DemobilizeCurrHero(false, true);
    Reseed(0, 0);

    unsigned char replay = 0;
    if (g_goSolo && g_goSoloTest)
        replay = 1;
    if (!rightHuman && !leftHuman && !replay) {
        hero* loser;
        int winningPlayer;
        int winner;
        NewmapCell* target = gpGame->get_cell(point);
        if (AI_quick_combat(leftHero, rightHero, *rightArmyGroup, rightTown,
                            target))
            winner = 0;
        else
            winner = 1;
        if (winner == -1) {
            if (gpGame->sMapHeader.m_victoryCondition.CheckForHeroDefeatWin(
                    leftPlayer, rightHero)
                || gpGame->sMapHeader.m_victoryCondition.CheckForHeroDefeatWin(
                       iRightPlayer, leftHero))
                CheckEndGame(0);
        } else {
            if (winner == 0) {
                loser = rightHero;
                winningPlayer = leftPlayer;
            } else if (winner == 1) {
                loser = leftHero;
                winningPlayer = iRightPlayer;
            }
            if (gpGame->sMapHeader.m_victoryCondition.CheckForHeroDefeatWin(
                    winningPlayer, loser))
                CheckEndGame(0);
        }
        MobilizeCurrHero(0, false, true);
        return winner;
    }

    gpMouseManager->SetPointer(2, mouseManager::DEFAULT_SET);
    gpMouseManager->ShowPointer(true);
    gbInCombat = 1;
    int savePlayer = g_netLocalGamePos;
    int saveShowIt = bShowIt;

    if (leftPlayer >= 0 && iRightPlayer >= 0
        && gpGame->IsHuman(iRightPlayer)) {
        if (!gpGame->IsLocalHuman(iRightPlayer)) {
            iCombatControlNetPos[0] = gpGame->GetLocalPlayerGamePos();
            iCombatControlNetPos[1] = iRightPlayer;
            SendHeroTownData(point, leftHero, leftArmyGroup, iRightPlayer,
                             rightTown, rightHero, rightArmyGroup, iSeed,
                             iRightPlayer, 0, 0, 0);
            if (!gpGame->IsHuman(leftPlayer)) {
                CWaitForRemoteBattleDlg dlg;
                dlg.Wait(iRightPlayer);
                if (dlg.m_combatInitMsgReceived) {
                    int fromWho;
                    hero* tleftHero;
                    armyGroup* tleftArmyGroup;
                    int tempRightPlayer;
                    town* trightTown;
                    hero* trightHero;
                    armyGroup* trightArmyGroup;
                    signed char winnerId;
                    ReceiveHeroTownData(&dlg.m_combatInitMsg, &fromWho,
                                        point, &tleftHero, &tleftArmyGroup,
                                        &tempRightPlayer, &trightTown,
                                        &trightHero, &trightArmyGroup, &iSeed,
                                        &winnerId, &gbRetreatWin,
                                        &gbSurrenderWin);
                    if (trightTown) {
                        *rightTown = *trightTown;
                        delete trightTown;
                    }
                    if (trightHero) {
                        *rightHero = *trightHero;
                        delete trightHero;
                    }
                    if (tleftHero) {
                        *leftHero = *tleftHero;
                        delete tleftHero;
                    }
                    if (tleftArmyGroup) {
                        *leftArmyGroup = *tleftArmyGroup;
                        delete tleftArmyGroup;
                    }
                    if (trightArmyGroup) {
                        *rightArmyGroup = *trightArmyGroup;
                        delete trightArmyGroup;
                    }
                    gpCombatManager->winner = winnerId;
                } else {
                    gpCombatManager->winner = 0;
                }
                goto combatFinished;
            }
        } else if (!gpGame->IsLocalHuman(leftPlayer)) {
            bShowIt = 1;
            gpGame->TurnOffAIMusic();
            char text[256];  // DC sText[256]
            const char* target;
            if (rightTown)
                target = g_generalText->GetText(GENERAL_TEXT_ATTACK_TARGET_TOWN);
            else if (rightHero)
                target = g_generalText->GetText(GENERAL_TEXT_ATTACK_TARGET_HERO);
            else
                target = g_generalText->GetText(GENERAL_TEXT_ATTACK_TARGET_GARRISON);
            sprintf(text, g_generalText->GetText(GENERAL_TEXT_TOWN_UNDER_ATTACK_FORMAT),
                    gpGame->GetPlayerName(iRightPlayer), target);
            gpGame->WaitForPlayer(text, iRightPlayer);
        }
    }

    bShowIt = 1;
    gpCombatManager->SetupCombat(point, leftHero, leftArmyGroup, iRightPlayer,
                                 rightTown, rightHero, rightArmyGroup,
                                 point.x, point.y, iSeed, alternate_layout);
    if (!leftHuman)
        AI_arrange_army_for_combat(leftHero, rightHero, *rightArmyGroup);
    if (!rightHuman && rightHero
        && rightHero->SSLevel[eSecSkillBattleTactics]
               > leftHero->SSLevel[eSecSkillBattleTactics])
        AI_arrange_army_for_combat(rightHero, leftHero, *leftArmyGroup);
    if (giHighMemBuffer > 2900)
        gAdvDisposeLevel = 2;
    else if (giHighMemBuffer > 900)
        gAdvDisposeLevel = 1;
    gpExec->CallManager(gpCombatManager);
    gpMouseManager->SetPointer(ADV_ARROW_POINTER, mouseManager::ADVENTURE_SET);
    gpMouseManager->ShowPointer(true);
    gAdvDisposeLevel = 0;
    if (leftHero)
        leftHero->CheckLevel();
    if (rightHero) {
        if (gbRemoteOn && rightHuman && leftHuman
            && gpCombatManager->winner == 1) {
            if (gpGame->IsLocalHuman(rightHero->playerOwner)) {
                rightHero->CheckLevel();
                CHeroLevelUpdateMsg msg(rightHero->id, rightHero->numSSs,
                                        rightHero->SSLevel, rightHero->stats);
                TransmitRemoteData(&msg, g_netLocalGamePos, false, true);
            } else {
                CLevelPickWaitDlg dlg2;
                dlg2.WaitForLevels(rightHero->playerOwner);
                if (dlg2.m_playerDropped)
                    rightHero->CheckLevel();
            }
        } else {
            rightHero->CheckLevel();
        }
    }


combatFinished:
    int winner = gpCombatManager->winner;
    if (winner != 0)
        gpGame->worldMap.notifyHeroDefeated(leftHero->id, iRightPlayer);
    if (winner != 1) {
        if (rightHero)
            gpGame->worldMap.notifyHeroDefeated(rightHero->id, leftPlayer);
        else
            gpGame->worldMap.notifyMonsterDefeated(point, leftPlayer);
    }
    if (winner == -1) {
        if (gpGame->sMapHeader.m_victoryCondition.CheckForHeroDefeatWin(
                leftPlayer, rightHero)
            || gpGame->sMapHeader.m_victoryCondition.CheckForHeroDefeatWin(
                   iRightPlayer, leftHero))
            CheckEndGame(0);
    } else {
        if (winner == 0) {
            loser = rightHero;
            winningPlayer = leftPlayer;
        } else if (winner == 1) {
            loser = leftHero;
            winningPlayer = iRightPlayer;
        }
        gpGame->sMapHeader.m_victoryCondition.CheckForHeroDefeatWin(
            winningPlayer, loser);
    }

    if (gpCombatManager->SkeletonsCreated > 0 && winner == 0
        && gpGame->IsLocalHuman(leftPlayer)) {
        sprintf(gText, "pickup%02d.82M", SRandom(1, 7));
        SAMPLE2 sample = LoadPlaySample(gText);
        if (gpCombatManager->SkeletonsCreated == 1) {
            sprintf(gText, g_generalText->GetText(GENERAL_TEXT_NECROMANCY_RAISE_ONE_FORMAT),
                    GetArmyName(gpCombatManager->skeleton_type, 1));
        } else {
            sprintf(gText, g_generalText->GetText(GENERAL_TEXT_NECROMANCY_RAISE_MANY_FORMAT),
                    gpCombatManager->SkeletonsCreated,
                    GetArmyName(gpCombatManager->skeleton_type, 2));
        }
        NormalDialog(
            gText, NORMAL_DIALOG_DEFAULT, -1, -1, RES_MONSTER,
            MAKELONG(gpCombatManager->skeleton_type,
                     gpCombatManager->SkeletonsCreated),
            -1, 0, -1, 15000, -1, 0);
        gpGame->sMapHeader.m_victoryCondition.CheckForTotalCreatures();
        ClearMemSample(sample);
    }

    if (bFinishHeroes) {
        switch (gpCombatManager->winner) {
        case COMBAT_WINNER_LEFT:
            if (rightTown && rightHero
                && rightTown->garrisonHero == rightHero->id)
                HeroLoses(rightHero, -1);
            else
                HeroLoses(rightHero, 0);
            break;
        case COMBAT_WINNER_RIGHT:
            HeroLoses(leftHero, 0);
            break;
        case COMBAT_WINNER_NONE:
            HeroLoses(leftHero, 0);
            if (rightTown && rightHero
                && rightTown->garrisonHero == rightHero->id)
                HeroLoses(rightHero, -1);
            else
                HeroLoses(rightHero, 0);
            break;
        }
    }

    bShowIt = saveShowIt;
    g_netLocalGamePos = savePlayer;
    if (!g_currentPlayer->IsHuman()) {
        if (!gbRemoteOn)
            gpGame->ShowComputerScreen();
        gpGame->TurnOnAIMusic();
        SetNoDialogMenus(0);
    } else {
        SetNoDialogMenus(1);
    }
    MobilizeCurrHero(0, false, true);
    if (bFinishHeroes) {
        gbRetreatWin = 0;
        gbSurrenderWin = 0;
    }
    gbInCombat = 0;
    gpMouseManager->ShowPointer(true);
    CheckEndGame(0);
    return gpCombatManager->winner;
}

VA(0x004aeb50, 0x390)
DC_ADDRESS(0x09c35c, 0x1f8)
MAC_ADDRESS(0x0bc6c0, 0xc54)
void advManager::SendHeroTownData(type_point point, hero* leftHero, armyGroup* leftArmyGroup, long right_player, town* rightTown, hero* rightHero, armyGroup* rightArmyGroup, int iSeed, int toWhoNetPos, int iWinner, unsigned char bRetreatWin, unsigned char bCombatSurrender)
{
    CCombatInitMsg combatInitMsg;
    combatInitMsg.m_point = point;
    combatInitMsg.m_leftHero = leftHero != NULL;
    combatInitMsg.m_rightHero = rightHero != NULL;
    combatInitMsg.m_rightTown = rightTown != NULL;
    combatInitMsg.m_seed = iSeed;
    combatInitMsg.m_winner = iWinner;
    combatInitMsg.m_retreatWin = bRetreatWin;
    combatInitMsg.m_combatSurrender = bCombatSurrender;

    if (leftHero) {
        combatInitMsg.m_leftOwner = leftHero->playerOwner;
        combatInitMsg.m_leftGold =
            gpGame->player[leftHero->playerOwner].resources[GOLD];
    } else {
        combatInitMsg.m_leftOwner = -1;
        combatInitMsg.m_leftGold = 0;
    }
    combatInitMsg.m_rightOwner = right_player;
    if (rightHero)
        combatInitMsg.m_rightGold =
            gpGame->player[rightHero->playerOwner].resources[GOLD];
    else
        combatInitMsg.m_rightGold = 0;

    combatInitMsg.m_leftArmyGroup = *leftArmyGroup;
    combatInitMsg.m_rightArmyGroup = *rightArmyGroup;
    if (rightTown)
        combatInitMsg.m_town = *rightTown;
    if (leftHero)
        combatInitMsg.m_leftHeroData = *leftHero;
    if (rightHero)
        combatInitMsg.m_rightHeroData = *rightHero;

    int result = combatInitMsg.send(toWhoNetPos, false, true);
    if (!result)
        ShutDown(NULL);
}

VA(0x004aeee0, 0x3DF)
DC_ADDRESS(0x09c554, 0x224)
MAC_ADDRESS(0x0bd314, 0xbe4)
void advManager::ReceiveHeroTownData(CCombatInitMsg* pCombatInitMsg, int* iFromWho, type_point& point, hero** leftHero, armyGroup** leftArmyGroup, int* right_player, town** rightTown, hero** rightHero, armyGroup** rightArmyGroup, int* iSeed, signed char* iWinner, unsigned char* bRetreatWin, unsigned char* bCombatSurrender)
{
    *leftHero = 0;
    *leftArmyGroup = 0;
    *rightTown = 0;
    *rightHero = 0;
    *rightArmyGroup = 0;
    *right_player = -1;

    *iFromWho = pCombatInitMsg->m_netmsg.m_from;
    point = pCombatInitMsg->m_point;
    int hasLeftHero = pCombatInitMsg->m_leftHero;
    int hasRightTown = pCombatInitMsg->m_rightTown;
    int hasRightHero = pCombatInitMsg->m_rightHero;
    *iSeed = pCombatInitMsg->m_seed;
    *iWinner = pCombatInitMsg->m_winner;
    *bRetreatWin = pCombatInitMsg->m_retreatWin;
    *bCombatSurrender = pCombatInitMsg->m_combatSurrender;

    if (pCombatInitMsg->m_leftOwner > 0)
        gpGame->player[pCombatInitMsg->m_leftOwner].resources[GOLD] =
            pCombatInitMsg->m_leftGold;
    int rightOwner = pCombatInitMsg->m_rightOwner;
    *right_player = rightOwner;
    if (rightOwner > 0)
        gpGame->player[rightOwner].resources[GOLD] =
            pCombatInitMsg->m_rightGold;

    *leftArmyGroup = new armyGroup;
    **leftArmyGroup = pCombatInitMsg->m_leftArmyGroup;
    *rightArmyGroup = new armyGroup;
    **rightArmyGroup = pCombatInitMsg->m_rightArmyGroup;

    if (hasRightTown) {
        town* newTown = new town;
        *rightTown = newTown;
        *newTown = pCombatInitMsg->m_town;
    }

    iCombatControlNetPos[0] = *iFromWho;
    iCombatControlNetPos[1] = gpGame->GetLocalPlayerGamePos();

    if (hasLeftHero) {
        hero* newHero = new hero;
        *leftHero = newHero;
        *newHero = pCombatInitMsg->m_leftHeroData;
    }
    if (hasRightHero) {
        hero* newHero = new hero;
        *rightHero = newHero;
        *newHero = pCombatInitMsg->m_rightHeroData;
    }
}

// CWaitForRemoteBattleDlg has no user-declared destructor (the inherited
// CAnimatedDlg virtual destructor keeps it virtual).

// COMDAT pairing: std::_Sort<ESpellId, spell_level_order>.
VA_COMPGEN(0x004b00b0, 0x294, STD_SORT, ESpellId_spell_level_order)

// COMDAT pairing: std::_Sort_0<ESpellId, spell_level_order>.
VA_COMPGEN(0x004afcb0, 0x350, STD_SORT_0, ESpellId_spell_level_order)

// COMDAT pairing: std::_Unguarded_partition<ESpellId, spell_level_order>.
VA_COMPGEN(0x004b0400, 0x123, STD_UNGUARDED_PARTITION, ESpellId_spell_level_order)

// COMDAT pairing: std::_Unguarded_insert<ESpellId, spell_level_order>.
VA_COMPGEN(0x004b0350, 0xAB, STD_UNGUARDED_INSERT, ESpellId_spell_level_order)

// COMDAT pairing: ccombatinitmsg::1CCombatInitMsg.
VA_COMPGEN(0x004ad130, 0xB4, IMPLICIT_DTOR, ccombatinitmsg)
MAC_COMPGEN_ADDRESS(0x0ba7cc, 0x90, IMPLICIT_DTOR, ccombatinitmsg)

// COMDAT pairing: clevelpickwaitdlg::1CLevelPickWaitDlg.
VA_COMPGEN(0x004aeb00, 0x4B, IMPLICIT_DTOR, clevelpickwaitdlg)
MAC_COMPGEN_ADDRESS(0x0bc4dc, 0x6c, IMPLICIT_DTOR, clevelpickwaitdlg)

// COMDAT pairing: vector<std::string>::insert(pos, n, val); its
// single-element sibling and cleanup/copy/fill chain are claimed in seerhut.
VA_COMPGEN(0x004af550, 0x2A5, VECTOR_INSERT, string)

// COMDAT pairing: std::_Construct<std::string>.
VA_COMPGEN(0x004afb40, 0x167, STD_CONSTRUCT, string)

// COMDAT pairing: vector<std::string>::~vector.
VA_COMPGEN(0x004af2c0, 0x6B, VECTOR_DTOR, string)

VA_COMPGEN(0x004af330, 0x13, VECTOR_SIZE, type_dialog_resource)

VA_COMPGEN(0x0054cba0, 0x1C5, VECTOR_INSERT, type_dialog_resource)

// COMDAT pairing: town's implicit destructor.
VA_COMPGEN(0x004ad0e0, 0x4A, IMPLICIT_DTOR, town)
MAC_COMPGEN_ADDRESS(0x0ba85c, 0x58, IMPLICIT_DTOR, town)

VA_COMPGEN(0x004aea00, 0xFD, IMPLICIT_DTOR, CWaitForRemoteBattleDlg)
MAC_COMPGEN_ADDRESS(0x0bc548, 0xb8, IMPLICIT_DTOR, CWaitForRemoteBattleDlg)
