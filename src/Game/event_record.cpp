#include "va.h"
#include "includes.h"

#include <math.h>

#include "terrain.h"
#include "event_record.h"

#include "map_io.h"
#include "advmgr.h"
#include "cursor.h"
#include "game.h"
#include "netmsg.h"
#include "global.h"
#include "inputmgr.h"
#include "kb.h"
#include "kbwin.h"
#include "message.h"
#include "misc.h"
#include "prefs.h"
#include "systemoptionswindow.h"
#include "textresource.h"

// Suppress recording of newly uncovered tiles during replay.
DATA(0x00696a04) bool gbInReplay = false;

// Mac 0xbef5c preserves the base constructor at derived construction sites.
DC_ADDRESS(0x08c624, 0x34)
MAC_ADDRESS(0x0bef5c, 0x1c)
DC_LOC(36, 3)
type_event_record::type_event_record()
{
    m_playerId = giCurPlayer;
}

// Evidence: The base and trivial derived destructors share the code at 0x49abe0.
VA(0x0049abe0, 0x7)
DC_ADDRESS(0x08c658, 0x20)
MAC_ADDRESS(0x0bef78, 0x48)
OD_ADDRESS(0x50fd70, 0x1c)
DC_LOC(44, 2)
type_event_record::~type_event_record()
{
}

VA_COMPGEN(0x0049a5b0, 0x23, SCALAR_DELETING_DTOR, type_event_record)

// Each record begins with the acting player's ID. The derived loaders
// read it directly through the stream.
//
// SoD 0x51010d and 0x5109ed call the stream's read slot. The matching
// save calls at 0x510209 and 0x510a9d ignore the first write result.
VA(0x0049a5e0, 0x1D)
DC_ADDRESS(0x08c678, 0x1e)
MAC_ADDRESS(0x0befc0, 0x48)
OD_ADDRESS(0x50fda0, 0x31)
DC_LOC(51, 2)
bool type_event_record::load(TAbstractFile* infile, int version)
{
    return infile->read(&m_playerId, 1) == 1;
}

VA(0x0049a600, 0x1D)
DC_ADDRESS(0x08c698, 0x1e)
MAC_ADDRESS(0x0bf008, 0x48)
OD_ADDRESS(0x50fde0, 0x31)
DC_LOC(60, 2)
bool type_event_record::save(TAbstractFile* outfile)
{
    return outfile->write(&m_playerId, 1) == 1;
}

// Release the current town and hero before switching the acting player.
DC_ADDRESS(0x08c6b8, 0x50)
MAC_ADDRESS(0x0bf050, 0xa8)
DC_LOC(65, 11)
static void set_player(char new_player)
{
    if (giCurPlayer != new_player) {
        gpAdvManager->DeactivateCurrTown();
        gpAdvManager->DeactivateCurrHero();
    }
    giCurPlayer = new_player;
    gpCurPlayer = &gpGame->player[new_player];
    giCurPlayerBit = 1 << new_player;
}

DC_ADDRESS(0x08c708, 0x4)
MAC_ADDRESS(0x0bf0f8, 0x4)
DC_LOC(81, 2)  // DC stub
void type_event_record::replay(bool draw)
{
}

DC_ADDRESS(0x08c70c, 0x4)
MAC_ADDRESS(0x0bf0fc, 0x4)
DC_LOC(88, 2)  // DC stub
void type_event_record::undo()
{
}

// Dreamcast 0x8c710 obtains the source through get_location.
DC_ADDRESS(0x08c710, 0xae)
MAC_ADDRESS(0x0bf100, 0xa8)
DC_LOC(96, 7)
type_record_move_hero::type_record_move_hero(hero* _hero,
                                             char _direction,
                                             type_point _destination)
{
    m_currentHero = _hero;
    m_previousFacing = _hero->facing;
    m_direction = _direction;
    m_source = _hero->get_location();
    m_destination = _destination;
}

// Evidence: Ten record types share this deleting destructor. The shroud record
// has a vector to destroy and uses a separate one.
VA_COMPGEN(0x0049a620, 0x21, SCALAR_DELETING_DTOR, type_record_move_hero)
MAC_COMPGEN_ADDRESS(0x0bf660, 0x60, SCALAR_DELETING_DTOR, type_record_move_hero)

VA(0x0049a650, 0x27)
DC_ADDRESS(0x08c7c0, 0x26)
MAC_ADDRESS(0x0bf1a8, 0x48)
DC_LOC(108, 2)
type_event_record* type_record_move_hero::create()
{
    return new type_record_move_hero();
}

VA(0x0049a680, 0x6)
DC_ADDRESS(0x08c7e8, 0x4)
MAC_ADDRESS(0x0bf1f0, 0x8)
DC_LOC(116, 2)  // DC stub
type_event_record_type type_record_move_hero::get_type() const
{
    return const_record_move_hero;
}

// Retail bug: no saved field supplies m_previousFacing. Undo reads it
// after loading even though the factory constructor leaves it unset.
VA(0x0049a690, 0xB1)
DC_ADDRESS(0x08c7ec, 0xce)
MAC_ADDRESS(0x0bf1f8, 0x148)
OD_ADDRESS(0x5100f0, 0xbd)
DC_LOC(124, 14)
bool type_record_move_hero::load(TAbstractFile* infile, int version)
{
    if (infile->read(&m_playerId, 1) != 1)
        return false;
    THeroID id;
    if (infile->read(&id, sizeof(id)) != sizeof(id))
        return false;
    m_currentHero = gpGame->GetHero(id);
    if (infile->read(&m_direction, 1) != 1)
        return false;
    if (infile->read(&m_source, sizeof(m_source)) != sizeof(m_source))
        return false;
    if (infile->read(&m_destination, sizeof(m_destination)) != sizeof(m_destination))
        return false;
    return true;
}

VA(0x0049a750, 0x63)
DC_ADDRESS(0x08c8bc, 0x60)
MAC_ADDRESS(0x0bf340, 0xe4)
OD_ADDRESS(0x5101e0, 0x8d)
DC_LOC(145, 9)
bool type_record_move_hero::save(TAbstractFile* outfile)
{
    THeroID id = m_currentHero->id;
    outfile->write(&m_playerId, 1);
    outfile->write(&id, sizeof(id));
    outfile->write(&m_direction, 1);
    outfile->write(&m_source, sizeof(m_source));
    if (outfile->write(&m_destination, sizeof(m_destination)) != sizeof(m_destination))
        return false;
    return true;
}

VA(0x0049a7c0, 0x144)
DC_ADDRESS(0x08c91c, 0xce)
MAC_ADDRESS(0x0bf424, 0x15c)
OD_ADDRESS(0x510290, 0x15e)
DC_LOC(161, 20)
void type_record_move_hero::replay(bool draw)
{
    set_player(m_playerId);

    if (gpCurPlayer->currHero != m_currentHero->id
        || !gpAdvManager->bCurHeroMobile) {
        gpAdvManager->SetHeroContext(m_currentHero->id,
                                     DURING_HERO_MOVE, false, draw);
    }

    m_currentHero->facing = m_direction;
    bShowIt = draw && gpAdvManager->GetMoveShowIt(m_currentHero, m_direction);
    if (bShowIt)
        gpAdvManager->cursorVisible = true;

    if (gpAdvManager->cursorDirection != m_direction)
        gpAdvManager->TurnTo(m_direction);
    gpAdvManager->animate_move(m_currentHero, m_direction,
                               m_destination.x - m_source.x,
                               m_destination.y - m_source.y);
}

// restore_cell clears the flag that says the hero is on the map.
VA(0x0049a910, 0x65)
DC_ADDRESS(0x08c9ec, 0x66)
MAC_ADDRESS(0x0bf580, 0x9c)  // anchor-vtable
OD_ADDRESS(0x5104e0, 0x9c)
DC_LOC(186, 12)
void type_record_move_hero::undo()
{
    bool wasOnMap = m_currentHero->is_on_map();
    m_currentHero->restore_cell();
    m_currentHero->facing = m_previousFacing;
    m_currentHero->mapX = m_source.x;
    m_currentHero->mapY = m_source.y;
    m_currentHero->mapZ = m_source.z;
    if (wasOnMap)
        m_currentHero->obscure_cell();
}

// A teleport retains the hero's facing in place of a step direction.
DC_ADDRESS(0x08ca54, 0x70)
MAC_ADDRESS(0x0bf61c, 0x44)
DC_LOC(204, 2)
type_record_teleport::type_record_teleport(hero* _hero,
                                           type_point _destination)
    : type_record_move_hero(_hero, _hero->facing, _destination)
{
}

VA(0x0049a980, 0x27)
DC_ADDRESS(0x08cac4, 0x26)
MAC_ADDRESS(0x0bf6c0, 0x50)
DC_LOC(211, 2)
type_event_record* type_record_teleport::create()
{
    return new type_record_teleport();
}

MAC_COMPGEN_ADDRESS(0x0c347c, 0x6c, IMPLICIT_DTOR, type_record_teleport)

VA(0x0049a9b0, 0x6)
DC_ADDRESS(0x08caec, 0x4)
MAC_ADDRESS(0x0bf710, 0x8)
DC_LOC(219, 2)  // DC stub
type_event_record_type type_record_teleport::get_type() const
{
    return const_record_teleport;
}

VA(0x0049a9c0, 0x7B)
DC_ADDRESS(0x08caf0, 0x3c)
MAC_ADDRESS(0x0bf718, 0x60)
OD_ADDRESS(0x510760, 0x47)
DC_LOC(227, 5)
void type_record_teleport::replay(bool draw)
{
    set_player(m_playerId);

    gpAdvManager->TeleportTo(m_currentHero, m_destination, NULL, false, draw, true);
}

DC_ADDRESS(0x08cb2c, 0x5c)
MAC_ADDRESS(0x0bf778, 0x78)
DC_LOC(237, 5)
type_record_claim_mine::type_record_claim_mine(long _id,
                                               char _owner)
{
    m_id = _id;
    m_newOwner = _owner;
    m_oldOwner = gpGame->minePool[m_id].playerOwner;
}

MAC_COMPGEN_ADDRESS(0x0bfb54, 0x60, IMPLICIT_DTOR, type_record_claim_mine)

VA(0x0049aa40, 0x27)
DC_ADDRESS(0x08cb88, 0x26)
MAC_ADDRESS(0x0bf7f0, 0x48)
DC_LOC(247, 2)
type_event_record* type_record_claim_mine::create()
{
    return new type_record_claim_mine();
}

DC_ADDRESS(0x08cbb0, 0x4)
MAC_ADDRESS(0x0bf838, 0x8)
DC_LOC(255, 2)  // DC stub
type_event_record_type type_record_claim_mine::get_type() const
{
    return const_record_claim_mine;
}

VA(0x0049aa70, 0x71)
DC_ADDRESS(0x08cbb4, 0x66)
MAC_ADDRESS(0x0bf840, 0xec)
OD_ADDRESS(0x5109d0, 0x8b)
DC_LOC(263, 9)
bool type_record_claim_mine::load(TAbstractFile* infile, int version)
{
    if (infile->read(&m_playerId, 1) != 1)
        return false;
    if (infile->read(&m_id, sizeof(m_id)) != sizeof(m_id))
        return false;
    if (infile->read(&m_oldOwner, 1) != 1)
        return false;
    if (infile->read(&m_newOwner, 1) != 1)
        return false;
    return true;
}

VA(0x0049aaf0, 0x4A)
DC_ADDRESS(0x08cc1c, 0x4e)
MAC_ADDRESS(0x0bf92c, 0xbc)
OD_ADDRESS(0x510a80, 0x70)
DC_LOC(279, 6)
bool type_record_claim_mine::save(TAbstractFile* outfile)
{
    outfile->write(&m_playerId, 1);
    outfile->write(&m_id, sizeof(m_id));
    outfile->write(&m_oldOwner, 1);
    if (outfile->write(&m_newOwner, 1) != 1)
        return false;
    return true;
}

VA(0x0049ab40, 0x74)
DC_ADDRESS(0x08cc6c, 0x6c)
MAC_ADDRESS(0x0bf9e8, 0xc4)
OD_ADDRESS(0x510b10, 0xad)
DC_LOC(292, 15)
void type_record_claim_mine::replay(bool draw)
{
    gpGame->ClaimMine(m_id, m_newOwner, const_recorded_action);
    if (!draw)
        return;
    mine& claimed = gpGame->minePool[m_id];
    if (GetMapExtra(claimed.mapX, claimed.mapY, claimed.mapZ)
        & giCurWatchPlayerBit) {
        gpAdvManager->CompleteDraw(false);
        gpAdvManager->UpdateScreen();
    }
}

VA(0x0049abc0, 0x19)
DC_ADDRESS(0x08ccd8, 0x24)
MAC_ADDRESS(0x0bfaac, 0x24)
OD_ADDRESS(0x510bf0, 0x33)
DC_LOC(312, 4)
void type_record_claim_mine::undo()
{
    gpGame->minePool[m_id].playerOwner = m_oldOwner;
}

// The default base constructor skips the mine lookup. The old owner
// comes from the town instead.
DC_ADDRESS(0x08ccfc, 0x60)
MAC_ADDRESS(0x0bfad0, 0x84)
DC_LOC(321, 5)
type_record_claim_town::type_record_claim_town(long _id,
                                               char _new_owner)
    : type_record_claim_mine()
{
    m_id = _id;
    m_newOwner = _new_owner;
    m_oldOwner = gpGame->townPool[m_id].playerOwner;
}

MAC_COMPGEN_ADDRESS(0x0c3410, 0x6c, IMPLICIT_DTOR, type_record_claim_town)

VA(0x0049abf0, 0x27)
DC_ADDRESS(0x08cd5c, 0x26)
MAC_ADDRESS(0x0bfbb4, 0x50)
DC_LOC(331, 2)
type_event_record* type_record_claim_town::create()
{
    return new type_record_claim_town();
}

DC_ADDRESS(0x08cd84, 0x54)
MAC_ADDRESS(0x0bfc04, 0x8)
DC_LOC(339, 2)
type_event_record_type type_record_claim_town::get_type() const
{
    return const_record_claim_town;
}

VA(0x0049ac20, 0x7E)
DC_ADDRESS(0x08cdd8, 0x70)
MAC_ADDRESS(0x0bfc0c, 0xac)
OD_ADDRESS(0x510e40, 0xb2)
DC_LOC(347, 15)
void type_record_claim_town::replay(bool draw)
{
    gpGame->townPool[m_id].playerOwner = m_newOwner;
    if (!draw)
        return;
    town& claimed = gpGame->townPool[m_id];
    if (GetMapExtra(claimed.mapX, claimed.mapY, claimed.mapZ)
        & giCurWatchPlayerBit) {
        gpAdvManager->CompleteDraw(false);
        gpAdvManager->UpdateScreen();
    }
}

VA(0x0049aca0, 0x1D)
DC_ADDRESS(0x08ce48, 0x2a)
MAC_ADDRESS(0x0bfcb8, 0x28)
OD_ADDRESS(0x510f20, 0x34)
DC_LOC(367, 4)
void type_record_claim_town::undo()
{
    gpGame->townPool[m_id].playerOwner = m_oldOwner;
}

// Dreamcast 0x8ce74 takes only the boat pointer. The Windows and Mac
// records also preserve the old and new occupants.
MAC_ADDRESS(0x0bfce0, 0x80)
type_record_hide_boat::type_record_hide_boat(boat* _current_boat,
                                             bool occupied,
                                             THeroID occupyingHero)
{
    m_currentBoat = _current_boat;
    m_occupied = occupied;
    m_previousOccupied = m_currentBoat->occupied;
    m_occupyingHero = occupyingHero;
    m_previousOccupyingHero = m_currentBoat->occupying_hero;
}

VA(0x0049acc0, 0x27)
DC_ADDRESS(0x08ceb0, 0x26)
MAC_ADDRESS(0x0bfd60, 0x48)
DC_LOC(384, 2)
type_event_record* type_record_hide_boat::create()
{
    return new type_record_hide_boat();
}

MAC_COMPGEN_ADDRESS(0x0c01dc, 0x60, IMPLICIT_DTOR, type_record_hide_boat)

VA(0x0049acf0, 0x6)
DC_ADDRESS(0x08ced8, 0x4)
MAC_ADDRESS(0x0bfda8, 0x8)
DC_LOC(392, 2)  // DC stub
type_event_record_type type_record_hide_boat::get_type() const
{
    return const_record_hide_boat;
}

VA(0x0049ad00, 0xE7)
DC_ADDRESS(0x08cedc, 0x4e)
MAC_ADDRESS(0x0bfdb0, 0x1c0)  // MAC_ABSTRACTION_FROM(tokens1:9dd849be89a9,45.0893): the only change since this checkpoint is the bool return that retail's _N mangling proves (b7ae6bcb4, was unsigned char); CW normalizes and spills the bool result differently.
OD_ADDRESS(0x511150, 0x106)
DC_LOC(400, 9)
bool type_record_hide_boat::load(TAbstractFile* infile, int version)
{
    if (infile->read(&m_playerId, 1) != 1)
        return false;
    char id;
    if (infile->read(&id, 1) != 1)
        return false;
    // X marks saves that store both occupancy flags and both hero IDs.
    //
    //   save       16..17   18   25..27   28   29..30   31..34   35+
    //   occupants     .      X      X      .      X        .      X
    if (version < SAVE_FORMAT_LAST_ROE || version == SAVE_FORMAT_EXTENDED_AB
        || (version > SAVE_FORMAT_LAST_AB && version < SAVE_FORMAT_BOAT_FIELDS_RESTORED)) {
        m_previousOccupied = 0;
        m_occupied = 1;
        m_previousOccupyingHero = eHeroNone;
        m_occupyingHero = eHeroNone;
    } else {
        m_previousOccupied = read_char(infile) != 0;
        m_occupied = read_char(infile) != 0;
        m_previousOccupyingHero = static_cast<THeroID>(read_short(infile)) /* HOMM3_ENUM_CAST_REVISION_BOUNDARY */;
        m_occupyingHero = static_cast<THeroID>(read_short(infile)) /* HOMM3_ENUM_CAST_REVISION_BOUNDARY */;
    }
    m_currentBoat = gpGame->GetBoat(id);
    return true;
}

VA(0x0049adf0, 0x8A)
DC_ADDRESS(0x08cf2c, 0x36)
MAC_ADDRESS(0x0bff70, 0x11c)
OD_ADDRESS(0x5112a0, 0x99)
DC_LOC(415, 5)
bool type_record_hide_boat::save(TAbstractFile* outfile)
{
    outfile->write(&m_playerId, 1);
    if (outfile->write(&m_currentBoat->id, 1) != 1)
        return false;
    write_char(outfile, m_previousOccupied);
    write_char(outfile, m_occupied);
    write_short(outfile, m_previousOccupyingHero);
    write_short(outfile, m_occupyingHero);
    return true;
}

VA(0x0049ae80, 0x44)
DC_ADDRESS(0x08cf64, 0x2e)
MAC_ADDRESS(0x0c008c, 0x78)
OD_ADDRESS(0x511360, 0x66)
DC_LOC(427, 8)
void type_record_hide_boat::replay(bool draw)
{
    m_currentBoat->occupied = m_occupied;
    m_currentBoat->occupying_hero = m_occupyingHero;
    m_currentBoat->restore_cell();
    if (draw) {
        gpAdvManager->CompleteDraw(false);
        gpAdvManager->UpdateScreen();
    }
}

// The boat wrapper widens its unsigned byte ID for obscure_cell.
VA(0x0049aed0, 0x23)
DC_ADDRESS(0x08cf94, 0x12)
MAC_ADDRESS(0x0c0104, 0x44)
OD_ADDRESS(0x5113e0, 0x3c)
DC_LOC(440, 3)
void type_record_hide_boat::undo()
{
    m_currentBoat->occupied = m_previousOccupied;
    m_currentBoat->occupying_hero = m_previousOccupyingHero;
    m_currentBoat->obscure_cell();
}

DC_ADDRESS(0x08cfa8, 0x9a)
MAC_ADDRESS(0x0c0148, 0x94)
DC_LOC(449, 4)
type_record_show_boat::type_record_show_boat(boat* _current_boat,
                                             type_point _location)
    : type_record_hide_boat(_current_boat, false,
                            _current_boat->occupying_hero)
{
    m_previousLocation = _current_boat->get_location();
    m_location = _location;
}

MAC_COMPGEN_ADDRESS(0x0c33a4, 0x6c, IMPLICIT_DTOR, type_record_show_boat)

VA(0x0049af00, 0x27)
DC_ADDRESS(0x08d044, 0x26)
MAC_ADDRESS(0x0c023c, 0x50)
OD_ADDRESS(0x511570, 0x6d)
DC_LOC(458, 2)
type_event_record* type_record_show_boat::create()
{
    return new type_record_show_boat();
}

VA(0x0049af30, 0x6)
DC_ADDRESS(0x08d06c, 0x4)
MAC_ADDRESS(0x0c028c, 0x8)
DC_LOC(466, 2)  // DC stub
type_event_record_type type_record_show_boat::get_type() const
{
    return const_record_show_boat;
}

VA(0x0049af40, 0x51)
DC_ADDRESS(0x08d070, 0xa0)
MAC_ADDRESS(0x0c0294, 0xa8)
OD_ADDRESS(0x5116b0, 0x6e)
DC_LOC(474, 7)
bool type_record_show_boat::load(TAbstractFile* infile, int version)
{
    if (!type_record_hide_boat::load(infile, version))
        return false;
    if (infile->read(&m_location, sizeof(m_location)) != sizeof(m_location))
        return false;
    if (infile->read(&m_previousLocation, sizeof(m_previousLocation))
            != sizeof(m_previousLocation))
        return false;
    return true;
}

VA(0x0049afa0, 0x9F)
DC_ADDRESS(0x08d110, 0x3a)
MAC_ADDRESS(0x0c033c, 0x88)
OD_ADDRESS(0x511740, 0x54)
DC_LOC(488, 5)
bool type_record_show_boat::save(TAbstractFile* outfile)
{
    type_record_hide_boat::save(outfile);
    outfile->write(&m_location, sizeof(m_location));
    if (outfile->write(&m_previousLocation, sizeof(m_previousLocation))
            != sizeof(m_previousLocation))
        return false;
    return true;
}

VA(0x0049b040, 0xB5)
DC_ADDRESS(0x08d14c, 0x8a)
MAC_ADDRESS(0x0c03c4, 0xf8)
OD_ADDRESS(0x5117b0, 0xf6)
DC_LOC(500, 15)
void type_record_show_boat::replay(bool draw)
{
    m_currentBoat->occupied = m_occupied;
    m_currentBoat->mapX = m_location.x;
    m_currentBoat->mapY = m_location.y;
    m_currentBoat->mapZ = m_location.z;
    m_currentBoat->obscure_cell();
    // SoD 0x5117b0 calls the three-coordinate GetMapExtra.
    if (draw && (GetMapExtra(m_location.x, m_location.y, m_location.z)
                 & giCurWatchPlayerBit)) {
        gpAdvManager->CompleteDraw(false);
        gpAdvManager->UpdateScreen();
    }
}

VA(0x0049b100, 0x4E)
DC_ADDRESS(0x08d1d8, 0x46)
MAC_ADDRESS(0x0c04bc, 0x78)
OD_ADDRESS(0x5118f0, 0x77)
DC_LOC(520, 7)
void type_record_show_boat::undo()
{
    m_currentBoat->occupied = m_previousOccupied;
    m_currentBoat->restore_cell();
    m_currentBoat->mapX = m_previousLocation.x;
    m_currentBoat->mapY = m_previousLocation.y;
    m_currentBoat->mapZ = m_previousLocation.z;
}

DC_ADDRESS(0x08d220, 0x70)
MAC_ADDRESS(0x0c0534, 0x74)
DC_LOC(533, 6)
type_record_erase::type_record_erase(type_point _location,
                                            long _object_id,
                                            unsigned long _extra_info,
                                            long _object_index)
{
    m_location = _location;
    m_objectId = _object_id;
    m_extraInfo = _extra_info;
    m_objectIndex = _object_index;
}

VA(0x0049b150, 0x27)
DC_ADDRESS(0x08d290, 0x26)
MAC_ADDRESS(0x0c05a8, 0x48)
DC_LOC(544, 2)
type_event_record* type_record_erase::create()
{
    return new type_record_erase();
}

MAC_COMPGEN_ADDRESS(0x0c3344, 0x60, IMPLICIT_DTOR, type_record_erase)

VA(0x0049b180, 0x6)
DC_ADDRESS(0x08d2b8, 0x4)
MAC_ADDRESS(0x0c05f0, 0x8)
DC_LOC(552, 2)  // DC stub
type_event_record_type type_record_erase::get_type() const
{
    return const_record_erase;
}

VA(0x0049b190, 0x8B)
DC_ADDRESS(0x08d2bc, 0x7a)
MAC_ADDRESS(0x0c05f8, 0x118)
OD_ADDRESS(0x511bf0, 0xa8)
DC_LOC(560, 11)
bool type_record_erase::load(TAbstractFile* infile, int version)
{
    if (infile->read(&m_playerId, 1) != 1)
        return false;
    if (infile->read(&m_location, sizeof(m_location)) != sizeof(m_location))
        return false;
    if (infile->read(&m_objectId, sizeof(m_objectId)) != sizeof(m_objectId))
        return false;
    if (infile->read(&m_extraInfo, sizeof(m_extraInfo)) != sizeof(m_extraInfo))
        return false;
    if (infile->read(&m_objectIndex, sizeof(m_objectIndex)) != sizeof(m_objectIndex))
        return false;
    return true;
}

VA(0x0049b220, 0x57)
DC_ADDRESS(0x08d338, 0x90)
MAC_ADDRESS(0x0c0710, 0xd8)
OD_ADDRESS(0x511cd0, 0x84)
DC_LOC(578, 7)
bool type_record_erase::save(TAbstractFile* outfile)
{
    outfile->write(&m_playerId, 1);
    outfile->write(&m_location, sizeof(m_location));
    outfile->write(&m_objectId, sizeof(m_objectId));
    outfile->write(&m_extraInfo, sizeof(m_extraInfo));
    if (outfile->write(&m_objectIndex, sizeof(m_objectIndex)) != sizeof(m_objectIndex))
        return false;
    return true;
}

VA(0x0049b280, 0xEA)
DC_ADDRESS(0x08d3c8, 0xa4)
MAC_ADDRESS(0x0c07e8, 0x144)
OD_ADDRESS(0x511d80, 0xe2)
DC_LOC(592, 17)
void type_record_erase::replay(bool draw)
{
    NewmapCell* cell = gpGame->get_cell(m_location);
    gpAdvManager->MobilizeCurrHero(DURING_HERO_MOVE, false, draw);
    // Retail bug: this also tells the other players of a network game to
    // remove the object. It is long gone there, so another object on the
    // same tile can disappear from their map.
    gpAdvManager->EraseObj(cell, m_location, false);
    if (draw && (GetMapExtra(m_location.x, m_location.y, m_location.z)
                 & giCurWatchPlayerBit)) {
        gpAdvManager->CompleteDraw(false);
        gpAdvManager->UpdateScreen();
    }
    gpAdvManager->DemobilizeCurrHero(false, draw);
}

VA(0x0049b370, 0x83)
DC_ADDRESS(0x08d46c, 0x42)
MAC_ADDRESS(0x0c092c, 0xc0)
OD_ADDRESS(0x511ea0, 0x5b)
DC_LOC(614, 8)
void type_record_erase::undo()
{
    gpGame->worldMap.PlaceObject(m_objectId, false);
    NewmapCell* cell = gpGame->get_cell(m_location);
    cell->extraInfo = m_extraInfo;
    cell->objectIndex = m_objectIndex;
}

MAC_COMPGEN_ADDRESS(0x0c0f04, 0x60, IMPLICIT_DTOR, type_record_hide_hero)

MAC_ADDRESS(0x0c09ec, 0x70)
type_record_hide_hero::type_record_hide_hero(hero* _hero, char _owner,
                                             bool townGarrison)
{
    m_currentHero = _hero;
    m_prevOwner = _hero->playerOwner;
    m_newOwner = _owner;
    m_townGarrison = townGarrison;
}

VA(0x0049b400, 0x27)
DC_ADDRESS(0x08d500, 0x26)
MAC_ADDRESS(0x0c0a5c, 0x48)
DC_LOC(638, 2)
type_event_record* type_record_hide_hero::create()
{
    return new type_record_hide_hero();
}

DC_ADDRESS(0x08d528, 0x4)
MAC_ADDRESS(0x0c0aa4, 0x8)
DC_LOC(646, 2)  // DC stub
type_event_record_type type_record_hide_hero::get_type() const
{
    return const_record_hide_hero;
}

VA(0x0049b430, 0xC8)
DC_ADDRESS(0x08d52c, 0x72)
MAC_ADDRESS(0x0c0aac, 0x150)
OD_ADDRESS(0x5120f0, 0xdc)
DC_LOC(654, 12)
bool type_record_hide_hero::load(TAbstractFile* infile, int version)
{
    if (infile->read(&m_playerId, 1) != 1)
        return false;
    THeroID id;
    if (infile->read(&id, sizeof(id)) != sizeof(id))
        return false;
    m_currentHero = gpGame->GetHero(id);
    if (infile->read(&m_newOwner, 1) != 1)
        return false;
    if (infile->read(&m_prevOwner, 1) != 1)
        return false;
    // A negative owner stays negative. Otherwise bit 6 marks a garrison.
    //
    //    bit  7  6  5 4 3 2 1 0
    //         0  G  |  owner  |
    if (m_prevOwner < 0) {
        m_townGarrison = 0;
    } else {
        m_townGarrison = (m_prevOwner & 0x40) != 0;
        m_prevOwner &= 0x3f;
    }
    return true;
}

VA(0x0049b500, 0x61)
DC_ADDRESS(0x08d5a0, 0x4e)
MAC_ADDRESS(0x0c0bfc, 0xdc)
OD_ADDRESS(0x512210, 0x8e)
DC_LOC(673, 6)
bool type_record_hide_hero::save(TAbstractFile* outfile)
{
    outfile->write(&m_playerId, 1);
    outfile->write(&m_currentHero->id, sizeof(m_currentHero->id));
    outfile->write(&m_newOwner, 1);
    unsigned char packed = m_prevOwner;
    if (m_townGarrison)
        packed |= 0x40;
    if (outfile->write(&packed, 1) != 1)
        return false;
    return true;
}

VA(0x0049b570, 0x102)
DC_ADDRESS(0x08d5f0, 0x96)
MAC_ADDRESS(0x0c0cd8, 0x130)
OD_ADDRESS(0x5122d0, 0x104)
DC_LOC(687, 20)
void type_record_hide_hero::replay(bool draw)
{
    set_player(m_playerId);

    if (!m_townGarrison) {
        if (giCurPlayer == m_prevOwner) {
            if (gpCurPlayer->currHero != m_currentHero->id
                || !gpAdvManager->bCurHeroMobile) {
                gpAdvManager->SetHeroContext(m_currentHero->id,
                                             DURING_HERO_MOVE, false, draw);
            }
        }
        // Dead in retail (redundant; confirmed in Complete): restore_cell
        // is called again below. After this call it returns immediately.
        m_currentHero->restore_cell();
    }
    m_currentHero->restore_cell();

    m_currentHero->playerOwner = m_newOwner;
    // Retail bug: the dead hero stays the player's current hero. If another
    // hero of that player picks something up next, the replay puts the dead
    // hero back on the map without an owner, and the game can crash.
    if (giCurPlayer == m_prevOwner && !m_townGarrison) {
        gpAdvManager->cursorVisible = false;
        gpAdvManager->bCurHeroMobile = false;
    }
    if (draw) {
        gpAdvManager->CompleteDraw(false);
        gpAdvManager->UpdateScreen();
    }
}

VA(0x0049b680, 0x1F)
DC_ADDRESS(0x08d688, 0x80)
MAC_ADDRESS(0x0c0e08, 0x44)
OD_ADDRESS(0x512420, 0x39)
DC_LOC(712, 6)
void type_record_hide_hero::undo()
{
    m_currentHero->playerOwner = m_prevOwner;
    if (!m_townGarrison)
        m_currentHero->obscure_cell();
}

DC_ADDRESS(0x08d708, 0xb6)
MAC_ADDRESS(0x0c0e4c, 0xb8)
DC_LOC(725, 6)
type_record_show_hero::type_record_show_hero(hero* _hero, char _owner,
                                             type_point _location,
                                             bool _is_boat)
    : type_record_hide_hero(_hero, _owner, false)
{
    m_previousBoat = (_hero->flags & hero::HERO_FLAG_IN_BOAT) != 0;
    m_onBoat = _is_boat;
    m_previousLocation = _hero->get_location();
    m_location = _location;
}

MAC_COMPGEN_ADDRESS(0x0c32d8, 0x6c, IMPLICIT_DTOR, type_record_show_hero)

VA(0x0049b6a0, 0x27)
DC_ADDRESS(0x08d7c0, 0x26)
MAC_ADDRESS(0x0c0f64, 0x50)
OD_ADDRESS(0x5125e0, 0x6d)
DC_LOC(736, 2)
type_event_record* type_record_show_hero::create()
{
    return new type_record_show_hero();
}

DC_ADDRESS(0x08d7e8, 0x4)
MAC_ADDRESS(0x0c0fb4, 0x8)
DC_LOC(744, 2)  // DC stub
type_event_record_type type_record_show_hero::get_type() const
{
    return const_record_show_hero;
}

VA(0x0049b6d0, 0x85)
DC_ADDRESS(0x08d7ec, 0x72)
MAC_ADDRESS(0x0c0fbc, 0x100)
OD_ADDRESS(0x512720, 0xa8)
DC_LOC(752, 11)
bool type_record_show_hero::load(TAbstractFile* infile, int version)
{
    if (!type_record_hide_hero::load(infile, version))
        return false;
    if (infile->read(&m_location, sizeof(m_location)) != sizeof(m_location))
        return false;
    if (infile->read(&m_previousLocation, sizeof(m_previousLocation)) != sizeof(m_previousLocation))
        return false;
    if (infile->read(&m_onBoat, 1) != 1)
        return false;
    if (infile->read(&m_previousBoat, 1) != 1)
        return false;
    return true;
}

VA(0x0049b760, 0x95)
DC_ADDRESS(0x08d860, 0x52)
MAC_ADDRESS(0x0c10bc, 0xc0)
OD_ADDRESS(0x512800, 0x7c)
DC_LOC(770, 7)
bool type_record_show_hero::save(TAbstractFile* outfile)
{
    type_record_hide_hero::save(outfile);
    outfile->write(&m_location, sizeof(m_location));
    outfile->write(&m_previousLocation, sizeof(m_previousLocation));
    outfile->write(&m_onBoat, 1);
    if (outfile->write(&m_previousBoat, 1) != 1)
        return false;
    return true;
}

VA(0x0049b800, 0x15E)
DC_ADDRESS(0x08d8b4, 0x140)
MAC_ADDRESS(0x0c117c, 0x178)
OD_ADDRESS(0x5128a0, 0x196)
DC_LOC(784, 28)
void type_record_show_hero::replay(bool draw)
{
    set_player(m_playerId);

    m_currentHero->mapX = m_location.x;
    m_currentHero->mapY = m_location.y;
    m_currentHero->mapZ = m_location.z;
    m_currentHero->obscure_cell();
    m_currentHero->playerOwner = m_newOwner;
    if (m_onBoat)
        m_currentHero->flags |= hero::HERO_FLAG_IN_BOAT;
    else
        m_currentHero->flags &= ~hero::HERO_FLAG_IN_BOAT;

    if (draw && (GetMapExtra(m_location.x, m_location.y, m_location.z)
                 & giCurWatchPlayerBit)) {
        if (gpCurPlayer->currHero != m_currentHero->id
            || !gpAdvManager->bCurHeroMobile) {
            gpAdvManager->SetHeroContext(m_currentHero->id,
                                         DURING_HERO_MOVE, false, draw);
        }
        gpAdvManager->CompleteDraw(false);
        gpAdvManager->UpdateScreen();
    }
}

VA(0x0049b960, 0x9E)
DC_ADDRESS(0x08d9f4, 0x8c)
MAC_ADDRESS(0x0c12f4, 0xe0)
OD_ADDRESS(0x512aa0, 0xe8)
DC_LOC(817, 20)
void type_record_show_hero::undo()
{
    m_currentHero->restore_cell();
    if (giCurPlayer == m_newOwner) {
        gpAdvManager->cursorVisible = false;
        gpAdvManager->bCurHeroMobile = false;
    }
    m_currentHero->playerOwner = m_prevOwner;
    m_currentHero->mapX = m_previousLocation.x;
    m_currentHero->mapY = m_previousLocation.y;
    m_currentHero->mapZ = m_previousLocation.z;
    if (m_previousBoat)
        m_currentHero->flags |= hero::HERO_FLAG_IN_BOAT;
    else
        m_currentHero->flags &= ~hero::HERO_FLAG_IN_BOAT;
}

// Dead in retail (never called; SoD 3.1 /Od 0x512bd0, unconfirmed in Complete):
// Only the unused game::record_player_death creates this record from
// a player ID. Loading uses its default constructor.
DC_ADDRESS(0x08da80, 0x40)
OD_ADDRESS(0x512bd0, 0x32)
DC_LOC(842, 3)
type_record_player_death::type_record_player_death(char _player_id)
{
    m_deadPlayer = _player_id;
}

VA(0x0049ba00, 0x27)
DC_ADDRESS(0x08dac0, 0x26)
MAC_ADDRESS(0x0c13d4, 0x48)
OD_ADDRESS(0x512c90, 0x6d)
DC_LOC(850, 2)
type_event_record* type_record_player_death::create()
{
    return new type_record_player_death();
}

MAC_COMPGEN_ADDRESS(0x0c3278, 0x60, IMPLICIT_DTOR, type_record_player_death)

VA(0x0049ba30, 0x6)
DC_ADDRESS(0x08dae8, 0x4)
MAC_ADDRESS(0x0c141c, 0x8)
OD_ADDRESS(0x512d50, 0x18)
DC_LOC(858, 2)  // DC stub
type_event_record_type type_record_player_death::get_type() const
{
    return const_record_player_death;
}

VA(0x0049ba40, 0x3D)
DC_ADDRESS(0x08daec, 0x3e)
MAC_ADDRESS(0x0c1424, 0x94)
OD_ADDRESS(0x512d70, 0x51)
DC_LOC(866, 5)
bool type_record_player_death::load(TAbstractFile* infile, int version)
{
    if (infile->read(&m_playerId, 1) != 1)
        return false;
    if (infile->read(&m_deadPlayer, 1) != 1)
        return false;
    return true;
}

VA(0x0049ba80, 0x30)
DC_ADDRESS(0x08db2c, 0x68)
MAC_ADDRESS(0x0c14b8, 0x84)
OD_ADDRESS(0x512de0, 0x48)
DC_LOC(878, 4)
bool type_record_player_death::save(TAbstractFile* outfile)
{
    outfile->write(&m_playerId, 1);
    if (outfile->write(&m_deadPlayer, 1) != 1)
        return false;
    return true;
}

VA(0x0049bab0, 0x11A)
DC_ADDRESS(0x08db94, 0x8a)
MAC_ADDRESS(0x0c153c, 0xf4)
OD_ADDRESS(0x512e40, 0xe9)
DC_LOC(889, 11)
void type_record_player_death::replay(bool draw)
{
    if (draw) {
        std::string result;
        result = format_string((*GameText)[GENERAL_TEXT_PLAYER_DEFEATED_FORMAT],
                             gpGame->GetPlayerName(m_deadPlayer));
        NormalDialog(result.c_str(), NORMAL_DIALOG_DEFAULT, DIALOG_CENTER, DIALOG_CENTER,
                     RES_COLOR, m_deadPlayer, const_no_resource, -1,
                     NORMAL_DIALOG_NO_SPECIAL, PLAYER_DEFEATED_TIMEOUT_MS);
    }
}

DC_ADDRESS(0x08dc20, 0x4)
MAC_ADDRESS(0x0c1630, 0x4)
DC_LOC(905, 2)  // DC stub
void type_record_player_death::undo()
{
}

// Evidence: Mac 0xc1634 places the constructor before create. The Windows
// destructors likewise precede the factory in this class.
DC_ADDRESS(0x08dc24, 0x8c)
MAC_ADDRESS(0x0c1634, 0x5c)
DC_LOC(912, 2)
type_record_shroud::type_record_shroud()
{
}

VA_COMPGEN(0x0049bbd0, 0x21, SCALAR_DELETING_DTOR, type_record_shroud)

// Complete 0x49bc00 destroys the vector and restores the base vtable.
// A written destructor adds a store of the derived vtable. Mac also
// emits the implicit destructor separately from the constructor.
VA_COMPGEN(0x0049bc00, 0x2C, IMPLICIT_DTOR, type_record_shroud)
MAC_COMPGEN_ADDRESS(0x0c26d0, 0x7c, IMPLICIT_DTOR, type_record_shroud)

VA(0x0049bc30, 0x42)
DC_ADDRESS(0x08dcb0, 0x24)
MAC_ADDRESS(0x0c1698, 0x40)
DC_LOC(919, 2)
type_event_record* type_record_shroud::create()
{
    return new type_record_shroud();
}

VA(0x0049bc80, 0x6)
DC_ADDRESS(0x08dcd4, 0x4)
MAC_ADDRESS(0x0c16d8, 0x8)
OD_ADDRESS(0x513160, 0x18)
DC_LOC(927, 2)  // DC stub
type_event_record_type type_record_shroud::get_type() const
{
    return const_record_shroud;
}

VA(0x0049bc90, 0x151)
DC_ADDRESS(0x08dcd8, 0xb0)
MAC_ADDRESS(0x0c16e0, 0xf4)
OD_ADDRESS(0x513180, 0xb0)
DC_LOC(935, 19)
bool type_record_shroud::load(TAbstractFile* infile, int version)
{
    if (infile->read(&m_playerId, 1) != 1)
        return false;

    short count;
    if (infile->read(&count, sizeof(count)) != sizeof(count))
        return false;

    type_shroud_change change;
    m_changes.clear();
    m_changes.reserve(count);

    while (count--) {
        if (infile->read(&change, sizeof(change)) != sizeof(change))
            return false;
        m_changes.push_back(change);
    }
    return true;
}

// Retail bug: a failed write of shroud changes still reports success.
VA(0x0049bdf0, 0x66)
DC_ADDRESS(0x08dd88, 0x62)
MAC_ADDRESS(0x0c17d4, 0xcc)
OD_ADDRESS(0x513290, 0x85)
DC_LOC(960, 12)
bool type_record_shroud::save(TAbstractFile* outfile)
{
    outfile->write(&m_playerId, 1);
    short count = m_changes.size();
    outfile->write(&count, sizeof(count));
    for (int i = 0; i < count; ++i)
        outfile->write(&m_changes[i], sizeof(type_shroud_change));
    return true;
}

DC_ADDRESS(0x08ddec, 0x84)
MAC_ADDRESS(0x0c18a0, 0x60)
DC_LOC(978, 10)
void type_record_shroud::add_change(int x, int y, int z,
                                    short old_value, short new_value)
{
    type_shroud_change change;
    change.x = x;
    change.y = y;
    change.z = z;
    change.old_value = old_value;
    change.new_value = new_value;
    m_changes.push_back(change);
}

VA(0x0049be60, 0xBA)
DC_ADDRESS(0x08de70, 0xf0)
MAC_ADDRESS(0x0c1900, 0xe4)
OD_ADDRESS(0x5133f0, 0x103)
DC_LOC(993, 20)
void type_record_shroud::replay(bool draw)
{
    int i;
    type_shroud_change change;
    bool changed = false;
    i = m_changes.size();
    while (i--) {
        change = m_changes[i];
        if ((change.new_value & giCurWatchPlayerBit)
            != (change.old_value & giCurWatchPlayerBit)) {
            changed = true;
        }
        // Retail bug: this writes back the whole tile, not only what
        // changed. After a replay, tiles opened without a record go dark
        // again if an opponent saw them too. The marks of tiles next to a
        // monster can be lost as well. Such a monster lets heroes pass
        // until the next object is removed from the map.
        *GetMapExtraPtr(change.x, change.y, change.z) = change.new_value;
    }
    // Retail bug: every day a Cover of Darkness closes the fog in one
    // record, and nearby heroes and towns open it again in the next. Each
    // record is drawn, so the fog blinks.
    if (draw && changed) {
        gpAdvManager->CompleteDraw(false);
        gpAdvManager->UpdateScreen();
    }
}

VA(0x0049bf20, 0x6E)
DC_ADDRESS(0x08df60, 0x7e)
MAC_ADDRESS(0x0c19e4, 0xa4)
OD_ADDRESS(0x513540, 0x94)
DC_LOC(1018, 10)
void type_record_shroud::undo()
{
    int i;
    type_shroud_change change;
    i = m_changes.size();
    while (i--) {
        change = m_changes[i];
        *GetMapExtraPtr(change.x, change.y, change.z) = change.old_value;
    }
}

VA(0x0049bf90, 0x1F1)
DC_ADDRESS(0x08dfe0, 0x78)
MAC_ADDRESS(0x0c1a88, 0x124)
OD_ADDRESS(0x513600, 0xe0)
DC_LOC(1034, 10)
void game::record_claim_mine(long id, long new_owner)
{
    mine& currentMine = minePool[id];
    // Dead in retail (never read; SoD 3.1 /Od 0x513654, unconfirmed in Complete):
    // Changing mine ownership takes only the ID and new owner.
    type_point location(currentMine.mapX, currentMine.mapY,
                        currentMine.mapZ);
    SendMapChange(&CMCClaimMine(id, new_owner));
    recorded_events.push_back(new type_record_claim_mine(id, new_owner));
}

VA(0x0049c190, 0x1FE)
DC_ADDRESS(0x08e058, 0x60)
MAC_ADDRESS(0x0c1bac, 0x124)
DC_LOC(1049, 7)
void game::record_claim_town(long id, long new_owner)
{
    // Dead in retail (never read; SoD 3.1 /Od 0x513793, unconfirmed in Complete):
    // The town lookup runs even though only its ID and new owner are needed.
    town* claimedTown = GetTown(id);
    SendMapChange(&CMCClaimTown(id, new_owner));
    recorded_events.push_back(new type_record_claim_town(id, new_owner));
}

VA(0x0049c390, 0x1C2)
DC_ADDRESS(0x08e0b8, 0x4e)
MAC_ADDRESS(0x0c1cd0, 0xec)  // anchor-vtable (constructs 0x63df1c)
OD_ADDRESS(0x5138b0, 0xa1)
DC_LOC(1061, 5)
void game::record_erase_object(NewmapCell* cell, type_point point)
{
    recorded_events.push_back(new type_record_erase(point,
                                                 cell->object_type_index,
                                                 cell->extraInfo,
                                                 cell->objectIndex));
}

VA(0x0049c560, 0x1B8)
DC_ADDRESS(0x08e108, 0x3e)
MAC_ADDRESS(0x0c1dbc, 0xdc)  // anchor-vtable (constructs 0x63deec)
DC_LOC(1071, 3)
void game::record_hide_boat(boat* current_boat, bool occupied,
                            THeroID occupyingHero)
{
    recorded_events.push_back(new type_record_hide_boat(current_boat, occupied,
                                                     occupyingHero));
}

// Most callers pass the departing owner's ID for replay. Hero removal
// passes -1. Undo restores the owner recorded on the hero.
//
// Evidence: Dreamcast names the argument old_owner and forwards it to
// the constructor as the replay owner. Both builds read the undo owner
// from the hero.
VA(0x0049c720, 0x1DD)
DC_ADDRESS(0x08e148, 0x44)
MAC_ADDRESS(0x0c1e98, 0xdc)
OD_ADDRESS(0x513a40, 0x93)
DC_LOC(1079, 3)
void game::record_hide_hero(hero* current_hero, char old_owner,
                            bool townGarrison)
{
    recorded_events.push_back(
        new type_record_hide_hero(current_hero, old_owner, townGarrison));
}

VA(0x0049c900, 0x217)
DC_ADDRESS(0x08e18c, 0x42)
MAC_ADDRESS(0x0c1f74, 0xe4)
OD_ADDRESS(0x513b00, 0x8f)
DC_LOC(1087, 3)
void game::record_show_boat(boat* current_boat, type_point point)
{
    recorded_events.push_back(new type_record_show_boat(current_boat, point));
}

VA(0x0049cb20, 0x226)
DC_ADDRESS(0x08e1d0, 0xa0)
MAC_ADDRESS(0x0c2058, 0xe4)
OD_ADDRESS(0x513bc0, 0x97)
DC_LOC(1096, 4)
void game::record_show_hero(hero* current_hero, char owner,
                            type_point location, bool is_boat)
{
    recorded_events.push_back(new type_record_show_hero(current_hero, owner,
                                                     location, is_boat));
}

VA(0x0049cd50, 0x1FA)
DC_ADDRESS(0x08e270, 0x4a)
MAC_ADDRESS(0x0c213c, 0xf4)
DC_LOC(1106, 4)
void game::record_move(hero* current_hero, int direction, type_point destination)
{
    recorded_events.push_back(new type_record_move_hero(current_hero, direction,
                                                     destination));
}

// Dead in retail (never called; SoD 3.1 /Od 0x513d40, unconfirmed in Complete):
// Saved replays can still contain a player death.
DC_ADDRESS(0x08e2bc, 0x3c)
OD_ADDRESS(0x513d40, 0x8B)
DC_LOC(1115, 3)
void game::record_player_death(char player_id)
{
    recorded_events.push_back(new type_record_player_death(player_id));
}

VA(0x0049cf50, 0x20B)
DC_ADDRESS(0x08e2f8, 0x42)
MAC_ADDRESS(0x0c2230, 0xe4)
OD_ADDRESS(0x513df0, 0x8f)
DC_LOC(1123, 3)
void game::record_teleport(hero* current_hero, type_point destination)
{
    recorded_events.push_back(new type_record_teleport(current_hero, destination));
}

// Only tiles whose visibility changes need a replay entry.
VA(0x0049d160, 0x268)
DC_ADDRESS(0x08e33c, 0x210)
MAC_ADDRESS(0x0c2314, 0x3bc)  // anchor-global (0x63df7c + GetMapExtraPtr)
OD_ADDRESS(0x513eb0, 0x261)
DC_LOC(1136, 44)
void game::SetVisibility(const int startX, const int startY, const int z,
                         const int whichPlayer,
                         int range, bool remote_move)
{
    int x;
    int y;
    unsigned short teamMask;
    unsigned short* oldValue;
    unsigned short newValue;
    double distance;
    type_record_shroud* record;
    RECT rect;

    if (whichPlayer < 0 || whichPlayer >= kNumPlayers)
        return;

    teamMask = GetTeamMask(whichPlayer);
    distance = range + 0.5;
    record = new type_record_shroud();

    rect.left = max(startX - range, 0);
    rect.right = min(startX + range + 1, MAP_WIDTH);
    rect.top = max(startY - range, 0);
    rect.bottom = min(startY + range + 1, MAP_HEIGHT);

    // A mine has range 3. It reveals tile centers up to 3.5 tiles away.
    // The same disk is clipped to the map edges in ResetVisibility.
    //
    //    ..###..     # visible tile
    //    .#####.     M mine
    //    #######     . outside the disk
    //    ###M###
    //    #######
    //    .#####.
    //    ..###..
    for (y = rect.top; y < rect.bottom; ++y) {
        for (x = rect.left; x < rect.right; ++x) {
            if (sqrt(static_cast<double>(
                    (startY - y) * (startY - y)
                    + (startX - x) * (startX - x))) <= distance) {
                oldValue = GetMapExtraPtr(x, y, z);
                newValue = *oldValue | teamMask;
                if (*oldValue != newValue) {
                    record->add_change(x, y, z, *oldValue, newValue);
                    *oldValue = newValue;
                }
            }
        }
    }

    if (remote_move || record->get_change_count() == 0 || gbInReplay) {
        delete record;
    } else {
        recorded_events.push_back(record);
    }
}

// Keep the monster bit. Cover of Darkness also preserves the casting
// team's view. NO_PLAYER clears visibility for every team.
//
// Unlike SetVisibility, this path queues changes during replay too.
VA(0x0049d3d0, 0x260)
DC_ADDRESS(0x08e54c, 0x1e4)
MAC_ADDRESS(0x0c274c, 0x39c)  // anchor-global (0x63df7c + GetMapExtraPtr)
OD_ADDRESS(0x5141e0, 0x24c)
DC_LOC(1189, 45)
void game::ResetVisibility(int start_x, int start_y, int z, int whichPlayer,
                           int range)
{
    int x;
    int y;
    unsigned short enemyMask = MAP_EXTRA_MONSTER;
    double distance;
    unsigned short* old_value;
    unsigned short newValue;
    type_record_shroud* record;
    RECT rect;

    if (whichPlayer != NO_PLAYER)
        enemyMask |= GetTeamMask(whichPlayer);

    distance = range + 0.5;
    record = new type_record_shroud();

    rect.left = max(start_x - range, 0);
    rect.right = min(start_x + range + 1, MAP_WIDTH);
    rect.top = max(start_y - range, 0);
    rect.bottom = min(start_y + range + 1, MAP_HEIGHT);

    for (y = rect.top; y < rect.bottom; ++y) {
        for (x = rect.left; x < rect.right; ++x) {
            if (sqrt(static_cast<double>(
                    (start_y - y) * (start_y - y)
                    + (start_x - x) * (start_x - x))) <= distance) {
                old_value = GetMapExtraPtr(x, y, z);
                newValue = *old_value & enemyMask;
                if (*old_value != newValue) {
                    record->add_change(x, y, z, *old_value, newValue);
                    *old_value = newValue;
                }
            }
        }
    }

    if (record->get_change_count() == 0) {
        delete record;
    } else {
        recorded_events.push_back(record);
    }
}

VA(0x0049d630, 0x8C)
DC_ADDRESS(0x08e730, 0x4a)
MAC_ADDRESS(0x0c2ae8, 0x90)
OD_ADDRESS(0x5144c0, 0x7f)
DC_LOC(1239, 7)
void game::clear_event_records()
{
    int i = recorded_events.size();
    while (i-- != 0)
        delete recorded_events[i];
    recorded_events.clear();
}

// Discard the prefix through that player's first run of events.
VA(0x0049d6c0, 0xD3)
DC_ADDRESS(0x08e77c, 0xb2)
MAC_ADDRESS(0x0c2b78, 0x12c)
OD_ADDRESS(0x514560, 0x14f)
DC_LOC(1251, 26)
void game::clear_event_records(char player_id)
{
    int i;
    int end;
    for (i = 0; i < recorded_events.size(); i++)
        if (recorded_events[i]->get_player_id() == player_id)
            break;
    if (i == recorded_events.size())
        return;
    for (end = i; end < recorded_events.size(); end++)
        if (recorded_events[end]->get_player_id() != player_id)
            break;
    for (int j = 0; j < end; j++)
        delete recorded_events[j];
    recorded_events.erase(recorded_events.begin(), recorded_events.begin() + end);
}

// A click or key press skips the animation. Replay still applies
// every event to restore the current map state.
VA(0x0049d7a0, 0x2C1)
DC_ADDRESS(0x08e830, 0x258)
MAC_ADDRESS(0x0c2ca4, 0x2f4)
OD_ADDRESS(0x514730, 0x2bc)
DC_LOC(1282, 80)
void game::play_recorded_events()
{
    int i;
    long current_player = giCurPlayer;
    hero* currHero = gpGame->GetCurrHero();
    town* currTown;

    gbInReplay = true;

    if (gpCurPlayer->currTown >= 0)
        currTown = gpGame->GetTown(gpCurPlayer->currTown);
    else
        currTown = NULL;

    if (currHero == NULL && currTown == NULL) {
        if (gpCurPlayer->numHeroes > 0) {
            currHero = gpGame->GetHero(gpCurPlayer->heroes[0]);
        } else {
            currTown = gpGame->GetTown(gpCurPlayer->towns[0]);
        }
    }

    i = recorded_events.size();
    while (i--)
        recorded_events[i]->undo();

    // Retail bug: only the map view is drawn again, here and in most of the
    // records. The minimap keeps the newer flags and fog until the replay
    // shows the next hero.
    gpAdvManager->CompleteDraw(false);
    gpAdvManager->UpdateScreen();

    long size = recorded_events.size();
    bool draw;
    bool cancelled = false;
    message msg;
    long old_speed = gConfig.walkSpeed[0];
    unsigned char was_blacked_out = gConfig.BlackoutComputer != 0;
    // A replay must show even the moves hidden during the computer's turn.
    if (old_speed > TSystemOptionsWindow::HERO_SPEED_JUMP)
        gConfig.walkSpeed[0] = TSystemOptionsWindow::HERO_SPEED_JUMP;
    gConfig.BlackoutComputer = 0;

    for (i = 0; i < size; i++) {
        draw = !cancelled
            && recorded_events[i]->get_player_id() != current_player;
        recorded_events[i]->replay(draw);

        msg = gpInputManager->GetEvent();
        if (msg.id != MESSAGE_NONE) {
            if (msg.id == MESSAGE_KEY_DOWN
                || msg.id == MESSAGE_LEFT_BUTTON_DOWN
                || msg.id == MESSAGE_RIGHT_BUTTON_DOWN
                || msg.id == MESSAGE_WIDGET)
                cancelled = true;
            else
                Process1WindowsMessage();
        }
    }

    gbInReplay = false;
    bShowIt = 1;
    set_player(current_player);

    if (currHero != NULL)
        gpAdvManager->SetHeroContext(currHero->id);
    if (currTown != NULL)
        gpAdvManager->SetTownContext(currTown->id);

    gConfig.walkSpeed[0] = old_speed;
    gConfig.BlackoutComputer = was_blacked_out;
    gpAdvManager->CompleteDraw(false);
    gpAdvManager->UpdateScreen();
}

VA(0x0049da70, 0x41)
DC_ADDRESS(0x08ea88, 0x46)
MAC_ADDRESS(0x0c2f98, 0x50)
OD_ADDRESS(0x514aa0, 0x64)
DC_LOC(1367, 6)
bool game::replay_available() const
{
    for (unsigned i = 0; i < recorded_events.size(); ++i) {
        if (recorded_events[i]->get_player_id() != giCurPlayer)
            return true;
    }
    return false;
}

VA(0x0049dac0, 0x19C)
DC_ADDRESS(0x08ead0, 0xf4)
MAC_ADDRESS(0x0c2fe8, 0x19c)
OD_ADDRESS(0x514b20, 0xd2)
DC_LOC(1380, 40)
bool game::load_recorded_events(TAbstractFile* infile, int version)
{
    // The event type doubles as an index. Slot zero is unused.
    DATA(0x006776b0) static type_event_record* (*create_funcs[const_record_shroud + 1])() = {
        NULL,
        type_record_move_hero::create,
        type_record_teleport::create,
        type_record_claim_mine::create,
        type_record_claim_town::create,
        type_record_hide_boat::create,
        type_record_show_boat::create,
        type_record_erase::create,
        type_record_hide_hero::create,
        type_record_show_hero::create,
        type_record_player_death::create,
        type_record_shroud::create
    };
    long count;
    if (infile->read(&count, sizeof(count)) != sizeof(count))
        return false;

    clear_event_records();
    recorded_events.reserve(count);

    char type;
    type_event_record* record;
    while (count--) {
        if (infile->read(&type, 1) != 1)
            return false;
        if (type <= const_record_none || type > const_record_shroud)
            return false;
        record = (*create_funcs[type])();
        // Retail bug: on failure the new record is neither queued nor freed.
        if (!record->load(infile, version))
            return false;
        recorded_events.push_back(record);
    }
    return true;
}

VA(0x0049dc60, 0x8C)
DC_ADDRESS(0x08ebc4, 0x98)
MAC_ADDRESS(0x0c3184, 0xf4)
OD_ADDRESS(0x514c30, 0xbe)
DC_LOC(1426, 15)
bool game::save_recorded_events(TAbstractFile* outfile)
{
    long count = recorded_events.size();
    outfile->write(&count, sizeof(count));
    for (int i = 0; i < count; ++i) {
        char type = recorded_events[i]->get_type();
        outfile->write(&type, 1);
        if (!recorded_events[i]->save(outfile))
            return false;
    }
    return true;
}
