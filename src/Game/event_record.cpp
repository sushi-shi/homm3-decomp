#include "era.h"
#include "era_before_battle.h"
#include "era_repairs.h"
#include "era_maps.h"
#include "era_sites.h"
#include "includes.h"
#include "Platform/Rect.h"

#include <math.h>

#include "terrain.h"
#include "event_record.h"

#include "map_io.h"
#include "advmgr.h"
#include "cursor.h"
#include "game.h"
#include "hdoptions.h"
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
bool gbInReplay = false;

type_event_record::type_event_record()
{
    m_playerId = giCurPlayer;
}

type_event_record::~type_event_record()
{
}

// Each record begins with the acting player's ID. The derived loaders
// read it directly through the stream.
//
// The matching save calls ignore the first write result.
bool type_event_record::load(TAbstractFile* infile, i32 version)
{
    return infile->read(&m_playerId, 1) == 1;
}

bool type_event_record::save(TAbstractFile* outfile)
{
    return outfile->write(&m_playerId, 1) == 1;
}

// Release the current town and hero before switching the acting player.
static void set_player(i8 new_player)
{
    if (giCurPlayer != new_player) {
        gpAdvManager->DeactivateCurrTown();
        gpAdvManager->DeactivateCurrHero();
    }
    giCurPlayer = new_player;
    gpCurPlayer = &gpGame->player[new_player];
    giCurPlayerBit = 1 << new_player;
}

void type_event_record::replay(bool draw)
{
}

void type_event_record::undo()
{
}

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

type_event_record* type_record_move_hero::create()
{
    return new type_record_move_hero();
}

type_event_record_type type_record_move_hero::get_type() const
{
    return const_record_move_hero;
}

// Retail bug: no saved field supplies m_previousFacing. Undo reads it
// after loading even though the factory constructor leaves it unset.
bool type_record_move_hero::load(TAbstractFile* infile, i32 version)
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

bool type_record_move_hero::save(TAbstractFile* outfile)
{
    THeroID id = m_currentHero->id;
    outfile->write(&m_playerId, 1);
    outfile->write(&id, sizeof(id));
    outfile->write(&m_direction, 1);
    ClearUnusedBits(m_source);
    ClearUnusedBits(m_destination);
    outfile->write(&m_source, sizeof(m_source));
    if (outfile->write(&m_destination, sizeof(m_destination)) != sizeof(m_destination))
        return false;
    return true;
}

void type_record_move_hero::replay(bool draw)
{
    set_player(m_playerId);

    if (gpCurPlayer->currHero != m_currentHero->id
        || !gpAdvManager->bCurHeroMobile) {
        gpAdvManager->SetHeroContext(m_currentHero->id,
                                     DURING_HERO_MOVE, false, draw);
    }

    const EMapDirection direction = EMapDirection(m_direction);
    m_currentHero->facing = m_direction;
    bShowIt = draw && gpAdvManager->GetMoveShowIt(m_currentHero, direction);
    if (bShowIt)
        gpAdvManager->cursorVisible = true;

    if (gpAdvManager->cursorDirection != direction)
        gpAdvManager->TurnTo(direction);
    gpAdvManager->animate_move(m_currentHero, direction,
                               m_destination.x - m_source.x,
                               m_destination.y - m_source.y);
}

// restore_cell clears the flag that says the hero is on the map.
void type_record_move_hero::undo()
{
    bool wasOnMap = m_currentHero->is_on_map();
    m_currentHero->restore_cell();
    m_currentHero->facing = m_previousFacing;
    m_currentHero->mapX = m_source.x;
    m_currentHero->mapY = m_source.y;
    m_currentHero->mapZ = m_source.z;
    // Undoing a teleport from outside the map leaves no tile covered.
    if (wasOnMap && m_source.is_valid() && m_source.z >= 0 && m_source.z < gpGame->GetNumMapLevels())
        m_currentHero->obscure_cell();
}

type_record_teleport::type_record_teleport(hero* _hero,
                                           type_point _destination)
    : type_record_move_hero(_hero, _hero->facing, _destination)
{
}

type_event_record* type_record_teleport::create()
{
    return new type_record_teleport();
}

type_event_record_type type_record_teleport::get_type() const
{
    return const_record_teleport;
}

void type_record_teleport::replay(bool draw)
{
    set_player(m_playerId);

    gpAdvManager->TeleportTo(m_currentHero, m_destination, NULL, false, draw, true);
}

type_record_claim_mine::type_record_claim_mine(i32 _id,
                                               char _owner)
{
    m_id = _id;
    m_newOwner = _owner;
    m_oldOwner = gpGame->minePool[m_id].playerOwner;
}

type_event_record* type_record_claim_mine::create()
{
    return new type_record_claim_mine();
}

type_event_record_type type_record_claim_mine::get_type() const
{
    return const_record_claim_mine;
}

bool type_record_claim_mine::load(TAbstractFile* infile, i32 version)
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

bool type_record_claim_mine::save(TAbstractFile* outfile)
{
    outfile->write(&m_playerId, 1);
    outfile->write(&m_id, sizeof(m_id));
    outfile->write(&m_oldOwner, 1);
    if (outfile->write(&m_newOwner, 1) != 1)
        return false;
    return true;
}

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

void type_record_claim_mine::undo()
{
    gpGame->minePool[m_id].playerOwner = m_oldOwner;
}

// The default base constructor skips the mine lookup. The old owner
// comes from the town instead.
type_record_claim_town::type_record_claim_town(i32 _id,
                                               char _new_owner)
    : type_record_claim_mine()
{
    m_id = _id;
    m_newOwner = _new_owner;
    m_oldOwner = gpGame->townPool[m_id].playerOwner;
}

type_event_record* type_record_claim_town::create()
{
    return new type_record_claim_town();
}

type_event_record_type type_record_claim_town::get_type() const
{
    return const_record_claim_town;
}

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

void type_record_claim_town::undo()
{
    gpGame->townPool[m_id].playerOwner = m_oldOwner;
}

type_record_hide_boat::type_record_hide_boat(boat* _current_boat,
                                             bool occupied,
                                             THeroID occupyingHero)
{
    m_boatId = _current_boat->id;
    m_occupied = occupied;
    m_previousOccupied = _current_boat->occupied;
    m_occupyingHero = occupyingHero;
    m_previousOccupyingHero = _current_boat->occupying_hero;
}

boat* type_record_hide_boat::currentBoat() const
{
    return gpGame->GetBoat(m_boatId);
}

type_event_record* type_record_hide_boat::create()
{
    return new type_record_hide_boat();
}

type_event_record_type type_record_hide_boat::get_type() const
{
    return const_record_hide_boat;
}

bool type_record_hide_boat::load(TAbstractFile* infile, i32 version)
{
    if (!type_event_record::load(infile, version))
        return false;
    m_boatId = Era::readCount(infile, version);
    if (m_boatId < 0 || u32(m_boatId) >= gpGame->boatPool.size())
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
        u8 flags[2];
        i16 heroes[2];
        if (infile->read(flags, sizeof(flags)) != sizeof(flags) ||
            infile->read(heroes, sizeof(heroes)) != sizeof(heroes))
            return false;
        m_previousOccupied = flags[0] != 0;
        m_occupied = flags[1] != 0;
        m_previousOccupyingHero = static_cast<THeroID>(heroes[0]);
        m_occupyingHero = static_cast<THeroID>(heroes[1]);
    }
    return true;
}

bool type_record_hide_boat::save(TAbstractFile* outfile)
{
    return type_event_record::save(outfile) && Era::writeCount(outfile, m_boatId) &&
        write_char(outfile, m_previousOccupied) && write_char(outfile, m_occupied) &&
        write_short(outfile, m_previousOccupyingHero) && write_short(outfile, m_occupyingHero);
}

void type_record_hide_boat::replay(bool draw)
{
    boat* const vessel = currentBoat();
    vessel->occupied = m_occupied;
    vessel->occupying_hero = m_occupyingHero;
    vessel->restore_cell();
    if (draw) {
        gpAdvManager->CompleteDraw(false);
        gpAdvManager->UpdateScreen();
    }
}

// The boat wrapper widens its ID for obscure_cell.
void type_record_hide_boat::undo()
{
    boat* const vessel = currentBoat();
    vessel->occupied = m_previousOccupied;
    vessel->occupying_hero = m_previousOccupyingHero;
    vessel->obscure_cell();
}

type_record_show_boat::type_record_show_boat(boat* _current_boat,
                                             type_point _location)
    : type_record_hide_boat(_current_boat, false,
                            _current_boat->occupying_hero)
{
    m_previousLocation = _current_boat->get_location();
    m_location = _location;
    // CreateBoat records the event before it allocates the boat. In ERA
    // 0x49C5AE reads a byte left uninitialized at 0x4BAF87. The hot-seat
    // build uses 1 here. Keep a new boat unavailable to Summon Boat on
    // rewind, when it has no square yet. Existing boats keep their flag.
    if (Era::plugins() && !_current_boat->allocated && _current_boat->mapX == -1 &&
        _current_boat->mapY == -1 && _current_boat->mapZ == -1)
        m_previousOccupied = true;
}

type_event_record* type_record_show_boat::create()
{
    return new type_record_show_boat();
}

type_event_record_type type_record_show_boat::get_type() const
{
    return const_record_show_boat;
}

bool type_record_show_boat::load(TAbstractFile* infile, i32 version)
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

bool type_record_show_boat::save(TAbstractFile* outfile)
{
    ClearUnusedBits(m_location);
    ClearUnusedBits(m_previousLocation);
    return type_record_hide_boat::save(outfile) &&
        outfile->write(&m_location, sizeof(m_location)) == sizeof(m_location) &&
        outfile->write(&m_previousLocation, sizeof(m_previousLocation)) == sizeof(m_previousLocation);
}

void type_record_show_boat::replay(bool draw)
{
    boat* const vessel = currentBoat();
    vessel->occupied = m_occupied;
    vessel->mapX = m_location.x;
    vessel->mapY = m_location.y;
    vessel->mapZ = m_location.z;
    vessel->obscure_cell();
    if (draw && (GetMapExtra(m_location.x, m_location.y, m_location.z)
                 & giCurWatchPlayerBit)) {
        gpAdvManager->CompleteDraw(false);
        gpAdvManager->UpdateScreen();
    }
}

void type_record_show_boat::undo()
{
    boat* const vessel = currentBoat();
    vessel->occupied = m_previousOccupied;
    vessel->restore_cell();
    vessel->mapX = m_previousLocation.x;
    vessel->mapY = m_previousLocation.y;
    vessel->mapZ = m_previousLocation.z;
}

type_record_erase::type_record_erase(type_point _location,
                                            i32 _object_id,
                                            u32 _extra_info,
                                            i32 _object_index)
{
    m_location = _location;
    m_objectId = _object_id;
    m_extraInfo = _extra_info;
    m_objectIndex = _object_index;
}

type_event_record* type_record_erase::create()
{
    return new type_record_erase();
}

type_event_record_type type_record_erase::get_type() const
{
    return const_record_erase;
}

bool type_record_erase::load(TAbstractFile* infile, i32 version)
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

bool type_record_erase::save(TAbstractFile* outfile)
{
    outfile->write(&m_playerId, 1);
    ClearUnusedBits(m_location);
    outfile->write(&m_location, sizeof(m_location));
    outfile->write(&m_objectId, sizeof(m_objectId));
    outfile->write(&m_extraInfo, sizeof(m_extraInfo));
    if (outfile->write(&m_objectIndex, sizeof(m_objectIndex)) != sizeof(m_objectIndex))
        return false;
    return true;
}

// The selected hero is lifted off the map while the object goes, so the
// erase sees the cells as they lie under the hero. The game lifts it
// through MobilizeCurrHero, which also centres the view on the hero and,
// with no hero selected, selects the player's next hero or town. The HD
// edition lifts the hero alone, changing neither the view nor the
// selection.
void type_record_erase::replay(bool draw)
{
    NewmapCell* cell = gpGame->get_cell(m_location);
    hero* lifted = NULL;
    if (!gHDOptions.active) {
        gpAdvManager->MobilizeCurrHero(DURING_HERO_MOVE, false, draw);
    } else if (!gpAdvManager->bCurHeroMobile
               && gpCurPlayer->currHero != eHeroNone) {
        lifted = gpGame->GetHero(gpCurPlayer->currHero);
        if (lifted->is_on_map())
            lifted->restore_cell();
        else
            lifted = NULL;
    }
    // Retail bug: this also tells the other players of a network game to
    // remove the object. It is long gone there, so another object on the
    // same tile can disappear from their map.
    gpAdvManager->EraseObj(cell, m_location, false);
    if (lifted)
        lifted->obscure_cell();
    if (draw && (GetMapExtra(m_location.x, m_location.y, m_location.z)
                 & giCurWatchPlayerBit)) {
        gpAdvManager->CompleteDraw(false);
        gpAdvManager->UpdateScreen();
    }
    gpAdvManager->DemobilizeCurrHero(false, draw);
}

void type_record_erase::undo()
{
    gpGame->worldMap.PlaceObject(m_objectId, false);
    NewmapCell* cell = gpGame->get_cell(m_location);
    cell->extraInfo = m_extraInfo;
    cell->objectIndex = m_objectIndex;
}

type_record_hide_hero::type_record_hide_hero(hero* _hero, char _owner,
                                             bool townGarrison)
{
    m_currentHero = _hero;
    m_prevOwner = _hero->playerOwner;
    m_newOwner = _owner;
    m_townGarrison = townGarrison;
}

type_event_record* type_record_hide_hero::create()
{
    return new type_record_hide_hero();
}

type_event_record_type type_record_hide_hero::get_type() const
{
    return const_record_hide_hero;
}

bool type_record_hide_hero::load(TAbstractFile* infile, i32 version)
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

bool type_record_hide_hero::save(TAbstractFile* outfile)
{
    outfile->write(&m_playerId, 1);
    outfile->write(&m_currentHero->id, sizeof(m_currentHero->id));
    outfile->write(&m_newOwner, 1);
    u8 packed = m_prevOwner;
    if (m_townGarrison)
        packed |= 0x40;
    if (outfile->write(&packed, 1) != 1)
        return false;
    return true;
}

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
        m_currentHero->restore_cell();
    } else if (gHDOptions.active) {
        // A garrison hero is in the town, not on the map: the HD edition
        // only marks it off the map. The game restores the cell the hero
        // last covered, which can write an old record over the town
        // entrance.
        m_currentHero->forget_cell();
    } else {
        m_currentHero->restore_cell();
    }

    m_currentHero->playerOwner = m_newOwner;
    // Retail bug: the dead hero stays the player's current hero. If another
    // hero of that player picks something up next, the replay puts the dead
    // hero back on the map without an owner, and the game can crash.
    if (giCurPlayer == m_prevOwner && !m_townGarrison) {
        gpAdvManager->cursorVisible = false;
        gpAdvManager->bCurHeroMobile = false;
#if HOMM3_FIX_BUGS
        if (gpCurPlayer->currHero == m_currentHero->id)
            gpCurPlayer->currHero = eHeroNone;
#endif
    }
    if (draw) {
        gpAdvManager->CompleteDraw(false);
        gpAdvManager->UpdateScreen();
    }
}

void type_record_hide_hero::undo()
{
    m_currentHero->playerOwner = m_prevOwner;
    if (!m_townGarrison)
        m_currentHero->obscure_cell();
}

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

type_event_record* type_record_show_hero::create()
{
    return new type_record_show_hero();
}

type_event_record_type type_record_show_hero::get_type() const
{
    return const_record_show_hero;
}

bool type_record_show_hero::load(TAbstractFile* infile, i32 version)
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

bool type_record_show_hero::save(TAbstractFile* outfile)
{
    type_record_hide_hero::save(outfile);
    ClearUnusedBits(m_location);
    ClearUnusedBits(m_previousLocation);
    outfile->write(&m_location, sizeof(m_location));
    outfile->write(&m_previousLocation, sizeof(m_previousLocation));
    outfile->write(&m_onBoat, 1);
    if (outfile->write(&m_previousBoat, 1) != 1)
        return false;
    return true;
}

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

// Never called.
// Only the unused game::record_player_death creates this record from
// a player ID. Loading uses its default constructor.
type_record_player_death::type_record_player_death(char _player_id)
{
    m_deadPlayer = _player_id;
}

type_event_record* type_record_player_death::create()
{
    return new type_record_player_death();
}

type_event_record_type type_record_player_death::get_type() const
{
    return const_record_player_death;
}

bool type_record_player_death::load(TAbstractFile* infile, i32 version)
{
    if (infile->read(&m_playerId, 1) != 1)
        return false;
    if (infile->read(&m_deadPlayer, 1) != 1)
        return false;
    return true;
}

bool type_record_player_death::save(TAbstractFile* outfile)
{
    outfile->write(&m_playerId, 1);
    if (outfile->write(&m_deadPlayer, 1) != 1)
        return false;
    return true;
}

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

void type_record_player_death::undo()
{
}

type_record_shroud::type_record_shroud()
{
}

type_event_record* type_record_shroud::create()
{
    return new type_record_shroud();
}

type_event_record_type type_record_shroud::get_type() const
{
    return const_record_shroud;
}

bool type_record_shroud::load(TAbstractFile* infile, i32 version)
{
    if (infile->read(&m_playerId, 1) != 1)
        return false;

    i16 count;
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
bool type_record_shroud::save(TAbstractFile* outfile)
{
    outfile->write(&m_playerId, 1);
    i16 count = m_changes.size();
    outfile->write(&count, sizeof(count));
    for (i32 i = 0; i < count; ++i) {
        ClearUnusedBits(m_changes[i]);
        outfile->write(&m_changes[i], sizeof(type_shroud_change));
    }
    return true;
}

void type_record_shroud::add_change(i32 x, i32 y, i32 z,
                                    i16 old_value, i16 new_value)
{
    type_shroud_change change;
    change.x = x;
    change.y = y;
    change.z = z;
    change.old_value = old_value;
    change.new_value = new_value;
    m_changes.push_back(change);
}

void type_record_shroud::replay(bool draw)
{
    i32 i;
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

void type_record_shroud::undo()
{
    i32 i;
    type_shroud_change change;
    i = m_changes.size();
    while (i--) {
        change = m_changes[i];
        *GetMapExtraPtr(change.x, change.y, change.z) = change.old_value;
    }
}

void game::record_claim_mine(i32 id, i32 new_owner)
{
    CMCClaimMine change(id, new_owner);
    SendMapChange(&change);
    recorded_events.push_back(new type_record_claim_mine(id, new_owner));
}

void game::record_claim_town(i32 id, i32 new_owner)
{
    CMCClaimTown change(id, new_owner);
    SendMapChange(&change);
    recorded_events.push_back(new type_record_claim_town(id, new_owner));
}

void game::record_erase_object(NewmapCell* cell, type_point point)
{
    recorded_events.push_back(new type_record_erase(point,
                                                 cell->object_type_index,
                                                 cell->extraInfo,
                                                 cell->objectIndex));
}

void game::record_hide_boat(boat* current_boat, bool occupied,
                            THeroID occupyingHero)
{
    recorded_events.push_back(new type_record_hide_boat(current_boat, occupied,
                                                     occupyingHero));
}

// Most callers pass the departing owner's ID for replay. Hero removal
// passes -1. Undo restores the owner recorded on the hero.
void game::record_hide_hero(hero* current_hero, char old_owner,
                            bool townGarrison)
{
    recorded_events.push_back(
        new type_record_hide_hero(current_hero, old_owner, townGarrison));
}

void game::record_show_boat(boat* current_boat, type_point point)
{
    recorded_events.push_back(new type_record_show_boat(current_boat, point));
}

void game::record_show_hero(hero* current_hero, char owner,
                            type_point location, bool is_boat)
{
    recorded_events.push_back(new type_record_show_hero(current_hero, owner,
                                                     location, is_boat));
}

void game::record_move(hero* current_hero, EMapDirection direction, type_point destination)
{
    recorded_events.push_back(new type_record_move_hero(
        current_hero, static_cast<char>(direction), destination));
}

// Never called.
// Saved replays can still contain a player death.
void game::record_player_death(char player_id)
{
    recorded_events.push_back(new type_record_player_death(player_id));
}

void game::record_teleport(hero* current_hero, type_point destination)
{
    recorded_events.push_back(new type_record_teleport(current_hero, destination));
}

// Only tiles whose visibility changes need a replay entry.
void game::SetVisibility(const i32 startX, const i32 startY, const i32 z,
                         const i32 whichPlayer,
                         i32 range, bool remote_move)
{
    i32 x;
    i32 y;
    u16 teamMask;
    u16* oldValue;
    u16 newValue;
    double distance;
    type_record_shroud* record;
    RECT rect;

    // A mod may assign a hero to a player before placing them on the
    // map. Such a hero cannot reveal a layer while alliances change.
    if (whichPlayer < 0 || whichPlayer >= kNumPlayers ||
        !mapExtra || u32(z) >= GetNumMapLevels())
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
void game::ResetVisibility(i32 start_x, i32 start_y, i32 z, i32 whichPlayer,
                           i32 range)
{
    i32 x;
    i32 y;
    u16 enemyMask = MAP_EXTRA_MONSTER;
    double distance;
    u16* old_value;
    u16 newValue;
    type_record_shroud* record;
    RECT rect;

    if (!mapExtra || u32(z) >= GetNumMapLevels())
        return;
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

// For discardSiteChanges: none of the moves stays.
enum { AllMoves = -1 };

void game::clear_event_records()
{
    if (this == gpGame)
        Era::discardSiteChanges(AllMoves);
    i32 i = recorded_events.size();
    while (i-- != 0)
        delete recorded_events[i];
    recorded_events.clear();
}

// Discard the prefix through that player's first run of events.
void game::clear_event_records(char player_id)
{
    i32 i;
    i32 end;
    for (i = 0; i < recorded_events.size(); i++)
        if (recorded_events[i]->get_player_id() == player_id)
            break;
    if (i == recorded_events.size())
        return;
    for (end = i; end < recorded_events.size(); end++)
        if (recorded_events[end]->get_player_id() != player_id)
            break;
    for (i32 j = 0; j < end; j++)
        delete recorded_events[j];
    recorded_events.erase(recorded_events.begin(), recorded_events.begin() + end);
    if (this == gpGame)
        Era::discardSiteChanges(end);
}

// A click or key press skips the animation. Replay still applies
// every event to restore the current map state. Records without a player
// (has_valid_player) are neither undone nor replayed: the original made
// player 8 current for them, past the end of the player table.
void game::play_recorded_events(bool ownTurn)
{
    i32 i;
    i32 current_player = giCurPlayer;
    hero* currHero = gpGame->GetCurrHero();
    town* currTown;

    m_replayingTurn = true;
    gbInReplay = true;

    if (gpCurPlayer->currTown >= 0)
        currTown = gpGame->GetTown(gpCurPlayer->currTown);
    else
        currTown = NULL;

    // In the HD edition a player with neither heroes nor towns gets
    // nothing selected. The game selects the first town of the empty list,
    // which is none unless the list is stale.
    if (currHero == NULL && currTown == NULL) {
        if (gpCurPlayer->numHeroes > 0) {
            currHero = gpGame->GetHero(gpCurPlayer->heroes[0]);
        } else if (!gHDOptions.active || gpCurPlayer->numTowns > 0) {
            currTown = gpGame->GetTown(gpCurPlayer->towns[0]);
        }
    }

    Era::beginSiteReplay();
    i = recorded_events.size();
    while (i--) {
        Era::replaySites(i + 1, true);
        if (recorded_events[i]->has_valid_player())
            recorded_events[i]->undo();
    }
    Era::replaySites(0, true);

    // Retail bug: only the map view is drawn again, here and in most of the
    // records. The minimap keeps the newer flags and fog until the replay
    // shows the next hero.
    gpAdvManager->CompleteDraw(false);
    gpAdvManager->UpdateScreen();

    i32 size = recorded_events.size();
    bool draw;
    bool cancelled = false;
    message msg;
    i32 old_speed = gConfig.walkSpeed[0];
    u8 was_blacked_out = gConfig.BlackoutComputer != 0;
    // A replay must show even the moves hidden during the computer's turn.
    i32 fastest = Era::replaySpeed(TSystemOptionsWindow::HERO_SPEED_JUMP);
    if (old_speed > fastest)
        gConfig.walkSpeed[0] = fastest;
    gConfig.BlackoutComputer = 0;

    if (size)
        Era::replaySites(0, false);
    for (i = 0; i < size; i++) {
        if (!recorded_events[i]->has_valid_player()) {
            Era::replaySites(i + 1, false);
            continue;
        }
        draw = !cancelled
            && (recorded_events[i]->get_player_id() == current_player) == ownTurn;
        recorded_events[i]->replay(draw);
        if (Era::replaySites(i + 1, false)) {
            gpAdvManager->CompleteDraw(false);
            gpAdvManager->UpdateScreen();
        }

        msg = gpInputManager->GetEvent();
        if (gHDOptions.active) {
            // HD: only Escape stops the replay; the rest of it is then
            // played without being shown.
            if (msg.id == MESSAGE_KEY_DOWN && msg.codeX == KEYCODE_ESCAPE)
                cancelled = true;
            if (!cancelled)
                Process1WindowsMessage();
        } else if (msg.id != MESSAGE_NONE) {
            if (msg.id == MESSAGE_KEY_DOWN
                || msg.id == MESSAGE_LEFT_BUTTON_DOWN
                || msg.id == MESSAGE_RIGHT_BUTTON_DOWN
                || msg.id == MESSAGE_WIDGET)
                cancelled = true;
            else
                Process1WindowsMessage();
        }
    }

    Era::endSiteReplay();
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
    m_replayingTurn = false;

    if (gHDOptions.active && kHDFixAutofixMap)
        gpAdvManager->CheckMapAfterReplay();
}

bool game::replay_available() const
{
    for (u32 i = 0; i < recorded_events.size(); ++i) {
        if (recorded_events[i]->get_player_id() != giCurPlayer)
            return true;
    }
    return false;
}

bool game::load_recorded_events(TAbstractFile* infile, i32 version)
{
    // The event type doubles as an index. Slot zero is unused.
    static type_event_record* (*create_funcs[const_record_shroud + 1])() = {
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
    i32 count;
    if (infile->read(&count, sizeof(count)) != sizeof(count) || count < 0)
        return false;

    clear_event_records();

    u8 type;
    type_event_record* record;
    while (count--) {
        if (infile->read(&type, 1) != 1)
            return false;
        if (type <= const_record_none || type > const_record_shroud)
            return false;
        record = (*create_funcs[type])();
        if (!record->load(infile, version)) {
            // Retail bug: on failure the new record is neither queued nor freed.
            // Release it for the extended replay format.
            if (version >= SAVE_FORMAT_WIDE_POOLS)
                delete record;
            return false;
        }
        recorded_events.push_back(record);
    }
    return true;
}

bool game::save_recorded_events(TAbstractFile* outfile)
{
    const i32 count = Era::eventsToSave(recordedEventCount());
    if (outfile->write(&count, sizeof(count)) != sizeof(count))
        return false;
    for (i32 i = 0; i < count; ++i) {
        u8 type = recorded_events[i]->get_type();
        if (outfile->write(&type, 1) != 1 || !recorded_events[i]->save(outfile))
            return false;
    }
    return true;
}
