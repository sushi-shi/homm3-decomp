#include "includes.h"

#include <math.h>

#include "event_record.h"

#include "abstractfile.h"
#include "advmgr.h"
#include "cursor.h"
#include "game.h"
#include "global.h"
#include "inputmgr.h"
#include "kb.h"
#include "kbwin.h"
#include "message.h"
#include "misc.h"
#include "prefs.h"
#include "terrain.h"
#include "textresource.h"

// Save revision 0x1c omits the occupancy and hero IDs from the boat record.
const int g_saveVersionBoatFieldsAbsent = 0x1c;

type_event_record::type_event_record()
{
    m_playerId = giCurPlayer;
}

// The derived load/save bodies call these base bodies (this+4, one byte):
// loads keep the base failure check; saves discard its result.
bool type_event_record::load(TAbstractFile* infile, int version)
{
    return infile->read(&m_playerId, 1) == 1;
}

bool type_event_record::save(TAbstractFile* outfile)
{
    return outfile->write(&m_playerId, 1) == 1;
}

// The char parameter narrows the saved seat at the latter call; each replay
// passes m_playerId.
static void set_player(char new_player)
{
    if (giCurPlayer != new_player) {
        gpAdvManager->DeactivateCurrTown(false);
        gpAdvManager->DeactivateCurrHero(false);
    }
    giCurPlayer = new_player;
    gpCurPlayer = &gpGame->player[new_player];
    giCurPlayerBit = 1 << new_player;
}

void type_event_record::replay(bool draw)
{
}

// The base slot is the shared empty body.
void type_event_record::undo()
{
}

type_record_move_hero::type_record_move_hero(hero* _hero,
                                             char _direction,
                                             type_point _destination)
{
    m_currentHero = _hero;
    m_restoreFlag = _hero->facing;
    m_direction = _direction;
    m_source = _hero->get_location();
    m_destination = _destination;
}

// Slot 0 of TEN derived vtables at once.

type_event_record* type_record_move_hero::create()
{
    return new type_record_move_hero();
}

type_event_record_type type_record_move_hero::get_type() const
{
    return const_record_move_hero;
}

bool type_record_move_hero::load(TAbstractFile* infile, int version)
{
    if (!type_event_record::load(infile, version))
        return false;
    int heroId;
    if (infile->read(&heroId, sizeof(heroId)) != sizeof(heroId))
        return false;
    m_currentHero = gpGame->GetHero(heroId);
    if (infile->read(&m_direction, 1) != 1)
        return false;
    if (infile->read(&m_source, sizeof(m_source)) != sizeof(m_source))
        return false;
    bool ok = infile->read(&m_destination, sizeof(m_destination)) == sizeof(m_destination);
    return ok;
}

bool type_record_move_hero::save(TAbstractFile* outfile)
{
    int heroId = m_currentHero->id;
    type_event_record::save(outfile);
    outfile->write(&heroId, sizeof(heroId));
    outfile->write(&m_direction, 1);
    outfile->write(&m_source, sizeof(m_source));
    bool ok = outfile->write(&m_destination, sizeof(m_destination)) == sizeof(m_destination);
    return ok;
}

void type_record_move_hero::replay(bool draw)
{
    set_player(m_playerId);

    if (gpCurPlayer->currHero != m_currentHero->id
        || !gpAdvManager->bCurHeroMobile) {
        gpAdvManager->SetHeroContext(m_currentHero->id, 1, false, draw);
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

// The hero's `valid` byte is sampled BEFORE restore_cell clears it.
void type_record_move_hero::undo()
{
    bool wasOnMap = m_currentHero->is_on_map();
    m_currentHero->restore_cell();
    m_currentHero->facing = m_restoreFlag;
    m_currentHero->mapX = m_source.x;
    m_currentHero->mapY = m_source.y;
    m_currentHero->mapZ = m_source.z;
    if (wasOnMap)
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

type_record_claim_mine::type_record_claim_mine(long _id,
                                               char _owner)
{
    m_id = _id;
    m_newOwner = _owner;
    m_oldOwner = gpGame->GetMine(_id)->playerOwner;
}

type_event_record_type type_record_claim_mine::get_type() const
{
    return const_record_claim_mine;
}

type_event_record* type_record_claim_mine::create()
{
    return new type_record_claim_mine();
}

bool type_record_claim_mine::load(TAbstractFile* infile, int version)
{
    if (!type_event_record::load(infile, version))
        return false;
    if (infile->read(&m_id, sizeof(m_id)) != sizeof(m_id))
        return false;
    if (infile->read(&m_oldOwner, 1) != 1)
        return false;
    bool ok = infile->read(&m_newOwner, 1) == 1;
    return ok;
}

bool type_record_claim_mine::save(TAbstractFile* outfile)
{
    type_event_record::save(outfile);
    outfile->write(&m_id, sizeof(m_id));
    outfile->write(&m_oldOwner, 1);
    bool ok = outfile->write(&m_newOwner, 1) == 1;
    return ok;
}

void type_record_claim_mine::replay(bool draw)
{
    gpGame->ClaimMine(m_id, m_newOwner, const_recorded_action);
    if (draw) {
        mine& claimed = *gpGame->GetMine(m_id);
        if (GetMapExtra(claimed.mapX, claimed.mapY, claimed.mapZ)
            & giCurWatchPlayerBit) {
            gpAdvManager->CompleteDraw(false);
            gpAdvManager->UpdateScreen(0, 0);
        }
    }
}

void type_record_claim_mine::undo()
{
    gpGame->GetMine(m_id)->playerOwner = m_oldOwner;
}

type_event_record::~type_event_record()
{
}

type_record_claim_town::type_record_claim_town(long _id,
                                               char _new_owner)
    : type_record_claim_mine()
{
    m_id = _id;
    m_newOwner = _new_owner;
    m_oldOwner = gpGame->townPool[_id].playerOwner;
}

type_event_record_type type_record_claim_town::get_type() const
{
    return const_record_claim_town;
}

type_event_record* type_record_claim_town::create()
{
    return new type_record_claim_town();
}

void type_record_claim_town::replay(bool draw)
{
    gpGame->townPool[m_id].playerOwner = m_newOwner;
    if (draw) {
        town& claimed = gpGame->townPool[m_id];
        if (GetMapExtra(claimed.mapX, claimed.mapY, claimed.mapZ)
            & giCurWatchPlayerBit) {
            gpAdvManager->CompleteDraw(false);
            gpAdvManager->UpdateScreen(0, 0);
        }
    }
}

void type_record_claim_town::undo()
{
    gpGame->townPool[m_id].playerOwner = m_oldOwner;
}

type_record_hide_boat::type_record_hide_boat(boat* currentBoat,
                                                    unsigned char occupied,
                                                    THeroID occupyingHero)
{
    m_currentBoat = currentBoat;
    m_occupied = occupied;
    m_previousOccupied = m_currentBoat->occupied;
    m_occupyingHero = occupyingHero;
    m_previousOccupyingHero = m_currentBoat->occupying_hero;
}

type_event_record* type_record_hide_boat::create()
{
    return new type_record_hide_boat();
}

type_event_record_type type_record_hide_boat::get_type() const
{
    return const_record_hide_boat;
}

bool type_record_hide_boat::load(TAbstractFile* infile, int version)
{
    if (!type_event_record::load(infile, version))
        return false;
    signed char id;
    if (infile->read(&id, 1) != 1)
        return false;
    if (version >= 0x12 && version != g_saveVersionBoatFieldsAbsent
        && (version <= 0x1e || version >= 0x23)) {
        m_previousOccupied = readValue<char>(infile) != 0;
        m_occupied = readValue<char>(infile) != 0;
        m_previousOccupyingHero = static_cast<THeroID>(readValue<short>(infile));
        m_occupyingHero = static_cast<THeroID>(readValue<short>(infile));
    } else {
        m_previousOccupied = 0;
        m_occupied = 1;
        m_previousOccupyingHero = eHeroNone;
        m_occupyingHero = eHeroNone;
    }
    m_currentBoat = gpGame->GetBoat(id);
    return true;
}

bool type_record_hide_boat::save(TAbstractFile* outfile)
{
    type_event_record::save(outfile);
    if (outfile->write(&m_currentBoat->id, 1) != 1)
        return false;
    writeValue<unsigned char>(outfile, m_previousOccupied);
    writeValue<unsigned char>(outfile, m_occupied);
    writeValue<short>(outfile, m_previousOccupyingHero);
    writeValue<short>(outfile, m_occupyingHero);
    return true;
}

void type_record_hide_boat::replay(bool draw)
{
    m_currentBoat->occupied = m_occupied;
    m_currentBoat->occupying_hero = m_occupyingHero;
    m_currentBoat->restore_cell();
    if (draw) {
        gpAdvManager->CompleteDraw(false);
        gpAdvManager->UpdateScreen(0, 0);
    }
}

void type_record_hide_boat::undo()
{
    m_currentBoat->occupied = m_previousOccupied;
    m_currentBoat->occupying_hero = m_previousOccupyingHero;
    m_currentBoat->obscure_cell();
}

inline type_record_show_boat::type_record_show_boat(boat* _current_boat,
                                                    type_point _location)
    : type_record_hide_boat(_current_boat, 0,
                            _current_boat->occupying_hero)
{
    m_previousLocation = _current_boat->get_location();
    m_location = _location;
}

type_event_record* type_record_show_boat::create()
{
    return new type_record_show_boat();
}

type_event_record_type type_record_show_boat::get_type() const
{
    return const_record_show_boat;
}

bool type_record_show_boat::load(TAbstractFile* infile, int version)
{
    if (!type_record_hide_boat::load(infile, version))
        return false;
    if (infile->read(&m_location, sizeof(m_location)) != sizeof(m_location))
        return false;
    bool ok = infile->read(&m_previousLocation, sizeof(m_previousLocation))
                       == sizeof(m_previousLocation);
    return ok;
}

bool type_record_show_boat::save(TAbstractFile* outfile)
{
    type_record_hide_boat::save(outfile);
    outfile->write(&m_location, sizeof(m_location));
    bool ok = outfile->write(&m_previousLocation, sizeof(m_previousLocation))
                       == sizeof(m_previousLocation);
    return ok;
}

void type_record_show_boat::replay(bool draw)
{
    m_currentBoat->occupied = m_occupied;
    m_currentBoat->mapX = m_location.x;
    m_currentBoat->mapY = m_location.y;
    m_currentBoat->mapZ = m_location.z;
    m_currentBoat->obscure_cell();
    // GetMapExtra(m_location), the by-value overload, changes this body and
    // the erase and show-hero replays.
    if (draw && (GetMapExtra(m_location.x, m_location.y, m_location.z)
                 & giCurWatchPlayerBit)) {
        gpAdvManager->CompleteDraw(false);
        gpAdvManager->UpdateScreen(0, 0);
    }
}

void type_record_show_boat::undo()
{
    m_currentBoat->occupied = m_previousOccupied;
    m_currentBoat->restore_cell();
    m_currentBoat->mapX = m_previousLocation.x;
    m_currentBoat->mapY = m_previousLocation.y;
    m_currentBoat->mapZ = m_previousLocation.z;
}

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

type_event_record* type_record_erase::create()
{
    return new type_record_erase();
}

type_event_record_type type_record_erase::get_type() const
{
    return const_record_erase;
}

bool type_record_erase::load(TAbstractFile* infile, int version)
{
    if (!type_event_record::load(infile, version))
        return false;
    if (infile->read(&m_location, sizeof(m_location)) != sizeof(m_location))
        return false;
    if (infile->read(&m_objectId, sizeof(m_objectId)) != sizeof(m_objectId))
        return false;
    if (infile->read(&m_extraInfo, sizeof(m_extraInfo)) != sizeof(m_extraInfo))
        return false;
    bool ok = infile->read(&m_objectIndex, sizeof(m_objectIndex)) == sizeof(m_objectIndex);
    return ok;
}

bool type_record_erase::save(TAbstractFile* outfile)
{
    type_event_record::save(outfile);
    outfile->write(&m_location, sizeof(m_location));
    outfile->write(&m_objectId, sizeof(m_objectId));
    outfile->write(&m_extraInfo, sizeof(m_extraInfo));
    bool ok = outfile->write(&m_objectIndex, sizeof(m_objectIndex)) == sizeof(m_objectIndex);
    return ok;
}

void type_record_erase::replay(bool draw)
{
    NewmapCell* cell = gpGame->get_cell(m_location);
    gpAdvManager->MobilizeCurrHero(1, false, draw);
    gpAdvManager->EraseObj(cell, m_location, false);
    if (draw && (GetMapExtra(m_location.x, m_location.y, m_location.z)
                 & giCurWatchPlayerBit)) {
        gpAdvManager->CompleteDraw(false);
        gpAdvManager->UpdateScreen(0, 0);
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

type_event_record_type type_record_hide_hero::get_type() const
{
    return const_record_hide_hero;
}

inline type_record_hide_hero::type_record_hide_hero(hero* who, char newOwner,
                                                    unsigned char townGarrison)
{
    m_currentHero = who;
    m_prevOwner = who->playerOwner;
    m_newOwner = newOwner;
    m_townGarrison = townGarrison;
}

type_event_record* type_record_hide_hero::create()
{
    return new type_record_hide_hero();
}

bool type_record_hide_hero::load(TAbstractFile* infile, int version)
{
    if (!type_event_record::load(infile, version))
        return false;
    int id;
    if (infile->read(&id, sizeof(id)) != sizeof(id))
        return false;
    m_currentHero = gpGame->GetHero(id);
    if (infile->read(&m_newOwner, 1) != 1)
        return false;
    if (infile->read(&m_prevOwner, 1) != 1)
        return false;
    if (m_prevOwner < 0) {
        m_townGarrison = 0;
    } else {
        m_townGarrison = (static_cast<unsigned>(m_prevOwner) >> 6) & 1;
        m_prevOwner &= 0x3f;
    }
    return true;
}

bool type_record_hide_hero::save(TAbstractFile* outfile)
{
    type_event_record::save(outfile);
    outfile->write(&m_currentHero->id, sizeof(m_currentHero->id));
    outfile->write(&m_newOwner, 1);
    unsigned char packed = m_prevOwner;
    if (m_townGarrison)
        packed |= 0x40;
    bool ok = outfile->write(&packed, 1) == 1;
    return ok;
}

void type_record_hide_hero::replay(bool draw)
{
    set_player(m_playerId);

    if (!m_townGarrison) {
        if (giCurPlayer == m_prevOwner) {
            if (gpCurPlayer->currHero != m_currentHero->id
                || !gpAdvManager->bCurHeroMobile) {
                gpAdvManager->SetHeroContext(m_currentHero->id, 1, false, draw);
            }
        }
        m_currentHero->restore_cell();
    }
    m_currentHero->restore_cell();

    m_currentHero->playerOwner = m_newOwner;
    if (giCurPlayer == m_prevOwner && !m_townGarrison) {
        gpAdvManager->cursorVisible = false;
        gpAdvManager->bCurHeroMobile = false;
    }
    if (draw) {
        gpAdvManager->CompleteDraw(false);
        gpAdvManager->UpdateScreen(0, 0);
    }
}

void type_record_hide_hero::undo()
{
    m_currentHero->playerOwner = m_prevOwner;
    if (!m_townGarrison)
        m_currentHero->obscure_cell();
}

inline type_record_show_hero::type_record_show_hero(hero* _hero, char _owner,
                                                    type_point _location,
                                                    bool _is_boat)
    : type_record_hide_hero(_hero, _owner, 0)
{
    m_previousBoat = (_hero->flags >> 18) & 1;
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
    bool ok = infile->read(&m_previousBoat, 1) == 1;
    return ok;
}

bool type_record_show_hero::save(TAbstractFile* outfile)
{
    type_record_hide_hero::save(outfile);
    outfile->write(&m_location, sizeof(m_location));
    outfile->write(&m_previousLocation, sizeof(m_previousLocation));
    outfile->write(&m_onBoat, 1);
    bool ok = outfile->write(&m_previousBoat, 1) == 1;
    return ok;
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
            gpAdvManager->SetHeroContext(m_currentHero->id, 1, false, draw);
        }
        gpAdvManager->CompleteDraw(false);
        gpAdvManager->UpdateScreen(0, 0);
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

type_record_player_death::type_record_player_death(char _player_id)
{
    m_extra = _player_id;
}

type_event_record* type_record_player_death::create()
{
    return new type_record_player_death();
}

type_event_record_type type_record_player_death::get_type() const
{
    return const_record_player_death;
}

bool type_record_player_death::load(TAbstractFile* infile, int version)
{
    if (!type_event_record::load(infile, version))
        return false;
    bool ok = infile->read(&m_extra, 1) == 1;
    return ok;
}

bool type_record_player_death::save(TAbstractFile* outfile)
{
    type_event_record::save(outfile);
    bool ok = outfile->write(&m_extra, 1) == 1;
    return ok;
}

void type_record_player_death::replay(bool draw)
{
    if (draw) {
        std::string result;
        result = format_string((*GameText)[GENERAL_TEXT_PLAYER_DEFEATED_FORMAT],
                             gpGame->GetPlayerName(m_extra));
        NormalDialog(result.c_str(), NORMAL_DIALOG_DEFAULT, -1, -1, RES_COLOR, m_extra,
                     -1, -1, -1, 5000, -1, 0);
    }
}

// The player-death undo slot shares the empty base undo body.
void type_record_player_death::undo()
{
}

// The constructor is written out, ahead of create().
type_record_shroud::type_record_shroud()
{
}

// DC0x8f398 has only vector/base cleanup, supplied by the implicit
// destructor.

type_event_record* type_record_shroud::create()
{
    return new type_record_shroud();
}

type_event_record_type type_record_shroud::get_type() const
{
    return const_record_shroud;
}

bool type_record_shroud::load(TAbstractFile* infile, int version)
{
    if (!type_event_record::load(infile, version))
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

bool type_record_shroud::save(TAbstractFile* outfile)
{
    type_event_record::save(outfile);
    short count = m_changes.size();
    outfile->write(&count, sizeof(count));
    for (int i = 0; i < count; ++i)
        outfile->write(&m_changes[i], sizeof(type_shroud_change));
    return true;
}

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

void type_record_shroud::replay(bool draw)
{
    bool changed = false;
    int i = m_changes.size();
    while (i--) {
        type_shroud_change change = m_changes[i];
        if ((giCurWatchPlayerBit & change.new_value)
            != (giCurWatchPlayerBit & change.old_value)) {
            changed = true;
        }
        *GetMapExtraPtr(change.x, change.y, change.z) = change.new_value;
    }
    if (draw && changed) {
        gpAdvManager->CompleteDraw(false);
        gpAdvManager->UpdateScreen(0, 0);
    }
}

void type_record_shroud::undo()
{
    int i = m_changes.size();
    while (i--) {
        type_shroud_change change = m_changes[i];
        *GetMapExtraPtr(change.x, change.y, change.z) = change.old_value;
    }
}

void game::record_claim_mine(long id, long new_owner)
{
    mine& currentMine = minePool[id];
    type_point location(currentMine.mapX, currentMine.mapY,
                        currentMine.mapZ);
    CMCClaimMine msg(id, new_owner);
    SendMapChange(&msg);
    recorded_events.push_back(new type_record_claim_mine(id, new_owner));
}

void game::record_claim_town(long id, long new_owner)
{
    GetTown(id);
    CMCClaimTown msg(id, new_owner);
    SendMapChange(&msg);
    recorded_events.push_back(new type_record_claim_town(id, new_owner));
}

void game::record_erase_object(NewmapCell* cell, type_point point)
{
    recorded_events.push_back(new type_record_erase(point,
                                                 cell->object_type_index,
                                                 cell->extraInfo,
                                                 cell->objectIndex));
}

// Complete takes THREE arguments.
void game::record_hide_boat(boat* current_boat, unsigned char occupied,
                            THeroID occupyingHero)
{
    recorded_events.push_back(new type_record_hide_boat(current_boat, occupied,
                                                     occupyingHero));
}

void game::record_hide_hero(hero* who, char newOwner,
                            unsigned char townGarrison)
{
    recorded_events.push_back(new type_record_hide_hero(who, newOwner,
                                                     townGarrison));
}

void game::record_show_boat(boat* current_boat, type_point point)
{
    recorded_events.push_back(new type_record_show_boat(current_boat, point));
}

void game::record_show_hero(hero* who, char owner, type_point point,
                            bool reset)
{
    recorded_events.push_back(new type_record_show_hero(who, owner, point,
                                                     reset));
}

void game::record_move(hero* current_hero, int direction, type_point destination)
{
    recorded_events.push_back(new type_record_move_hero(current_hero, direction,
                                                     destination));
}

void game::record_player_death(char player_id)
{
    recorded_events.push_back(new type_record_player_death(player_id));
}

void game::record_teleport(hero* current_hero, type_point destination)
{
    recorded_events.push_back(new type_record_teleport(current_hero, destination));
}

void game::SetVisibility(const int startX, const int startY, const int z,
                         const int whichPlayer,
                         int range, bool remote_move)
{
    if (whichPlayer < 0 || whichPlayer >= kNumPlayers)
        return;

    unsigned short teamMask = GetTeamMask(whichPlayer);
    double distance = range + 0.5;
    type_record_shroud* record = new type_record_shroud();

    RECT rect;
    rect.left = max(startX - range, 0);
    rect.right = min(startX + range + 1, MAP_WIDTH);
    rect.top = max(startY - range, 0);
    rect.bottom = min(startY + range + 1, MAP_HEIGHT);

    for (int y = rect.top; y < rect.bottom; ++y) {
        for (int x = rect.left; x < rect.right; ++x) {
            if (sqrt(static_cast<double>(
                    (startX - x) * (startX - x)
                    + (startY - y) * (startY - y))) <= distance) {
                unsigned short* oldValue = GetMapExtraPtr(x, y, z);
                unsigned short newValue = *oldValue | teamMask;
                if (*oldValue != newValue) {
                    record->add_change(x, y, z, *oldValue, newValue);
                    *oldValue = newValue;
                }
            }
        }
    }

    if (!remote_move && record->get_change_count() != 0 && !gbInReplay)
    {
        recorded_events.push_back(record);
    } else {
        delete record;
    }
}

// SetVisibility's negative twin, and it is NOT a complement: the surviving
// mask is `GetTeamMask(whichPlayer) | 0x100` ANDed into every cell, so a
// named player keeps its own team's bit and everyone else loses theirs -
// Cover of Darkness's semantics exactly - while -1 clears all eight. It
// also has no replay guard on the queue, only the empty-record one.
// Unchanged cells are skipped.
void game::ResetVisibility(int start_x, int start_y, int z, int whichPlayer,
                           int range)
{
    unsigned short enemyMask = 0x100;
    if (whichPlayer != -1)
        enemyMask = GetTeamMask(whichPlayer) | 0x100;

    double distance = range + 0.5;
    type_record_shroud* record = new type_record_shroud();

    RECT rect;
    rect.left = max(start_x - range, 0);
    rect.right = min(start_x + range + 1, MAP_WIDTH);
    rect.top = max(start_y - range, 0);
    rect.bottom = min(start_y + range + 1, MAP_HEIGHT);

    for (int y = rect.top; y < rect.bottom; ++y) {
        for (int x = rect.left; x < rect.right; ++x) {
            if (sqrt(static_cast<double>(
                    (start_x - x) * (start_x - x)
                    + (start_y - y) * (start_y - y))) <= distance) {
                unsigned short* old_value = GetMapExtraPtr(x, y, z);
                unsigned short newValue = *old_value & enemyMask;
                if (*old_value != newValue) {
                    record->add_change(x, y, z, *old_value, newValue);
                    *old_value = newValue;
                }
            }
        }
    }

    // The empty arm comes first: the test is spelled == 0, not != 0.
    if (record->get_change_count() == 0) {
        delete record;
    } else {
        recorded_events.push_back(record);
    }
}

void game::clear_event_records()
{
    int i = recorded_events.size();
    while (i-- != 0)
        delete recorded_events[i];
    recorded_events.clear();
}

void game::clear_event_records(char player_id)
{
    int i = 0;
    while (i < recorded_events.size() && recorded_events[i]->get_player_id() != player_id)
        ++i;
    if (i == recorded_events.size())
        return;
    while (i < recorded_events.size() && recorded_events[i]->get_player_id() == player_id)
        ++i;
    for (int j = 0; j < i; ++j)
        delete recorded_events[j];
    recorded_events.erase(recorded_events.begin(), recorded_events.begin() + i);
}

void game::play_recorded_events()
{
    long current_player = giCurPlayer;
    playerData* actingPlayer = gpCurPlayer;

    town* currTown;
    hero* currHero = gpGame->GetCurrHero();

    gbInReplay = true;

    if (actingPlayer->currTown >= 0)
        currTown = gpGame->GetTown(actingPlayer->currTown);
    else
        currTown = NULL;

    if (currHero == NULL && currTown == NULL) {
        if (actingPlayer->numHeroes > 0) {
            currHero = gpGame->GetHero(actingPlayer->heroes[0]);
        } else {
            currTown = gpGame->GetTown(actingPlayer->towns[0]);
        }
    }

    long size = recorded_events.size();
    while (size--)
        recorded_events[size]->undo();

    gpAdvManager->CompleteDraw(false);
    gpAdvManager->UpdateScreen(0, 0);

    size = recorded_events.size();
    bool cancelled = false;
    message msg;
    long old_speed = gConfig.walkSpeed[0];
    unsigned char was_blacked_out = gConfig.BlackoutComputer != 0;
    if (gConfig.walkSpeed[0] > 4)
        gConfig.walkSpeed[0] = 4;
    gConfig.BlackoutComputer = 0;

    for (int j = 0; j < size; ++j) {
        bool draw = !cancelled
            && recorded_events[j]->get_player_id() != current_player;
        recorded_events[j]->replay(draw);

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
        gpAdvManager->SetHeroContext(currHero->id, 0, false, true);
    if (currTown != NULL)
        gpAdvManager->SetTownContext(currTown->id, false, true);

    gConfig.walkSpeed[0] = old_speed;
    gConfig.BlackoutComputer = was_blacked_out;
    gpAdvManager->CompleteDraw(false);
    gpAdvManager->UpdateScreen(0, 0);
}

bool game::replay_available() const
{
    for (unsigned i = 0; i < recorded_events.size(); ++i) {
        if (recorded_events[i]->get_player_id() != giCurPlayer)
            return true;
    }
    return false;
}

bool game::load_recorded_events(TAbstractFile* infile, int version)
{
    static type_event_record* (*create_funcs[12])() = {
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
        if (type <= 0 || type > const_record_shroud)
            return false;
        record = (*create_funcs[type])();
        if (!record->load(infile, version))
            return false;
        recorded_events.push_back(record);
    }
    return true;
}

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
