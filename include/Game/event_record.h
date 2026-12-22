#ifndef HOMM3_EVENT_RECORD_H
#define HOMM3_EVENT_RECORD_H

#include <vector>

#include "heroid.h"
#include "playercount.h"
#include "struct.h"

class TAbstractFile;
class hero;
class boat;
class NewmapCell;

// The save file stores one byte per event type. Zero has no factory.
enum type_event_record_type {
    const_record_none         = 0,
    const_record_move_hero    = 1,
    const_record_teleport     = 2,
    const_record_claim_mine   = 3,
    const_record_claim_town   = 4,
    const_record_hide_boat    = 5,
    const_record_show_boat    = 6,
    const_record_erase        = 7,
    const_record_hide_hero    = 8,
    const_record_show_hero    = 9,
    const_record_player_death = 10,
    const_record_shroud       = 11,
};

// Events remember the acting player. Replay first undoes the recorded
// actions in reverse order, then plays them forward for the observer.
class type_event_record {
public:
    type_event_record();
    virtual ~type_event_record();
    virtual type_event_record_type get_type() const = 0;
    // Pass the save version so each record can read its older formats.
    virtual bool load(TAbstractFile* infile, int version);
    virtual bool save(TAbstractFile* outfile);
    virtual void replay(bool draw);
    virtual void undo();

    char get_player_id() const { return m_playerId; }

    // A network game changes the day with no current player, so the
    // records made then (for example the losses of a player removed for
    // holding no town for seven days) carry player 8. They are neither
    // undone nor replayed.
    bool has_valid_player() const
    {
        return m_playerId >= 0 && m_playerId < kNumPlayers;
    }

    signed char m_playerId;
};

// A move records the hero's facing for undo. The saved event contains
// only the player, hero ID, direction and two map points. Teleports
// store the hero's facing byte in place of a movement direction.
class type_record_move_hero : public type_event_record {
public:
    static type_event_record* create();
    virtual type_event_record_type get_type() const;
    virtual bool load(TAbstractFile* infile, int version);
    virtual bool save(TAbstractFile* outfile);
    virtual void replay(bool draw);
    virtual void undo();
    type_record_move_hero(hero* _hero, char _direction, type_point _destination);

protected:
    type_record_move_hero() {}
public:

    hero* m_currentHero;
    type_point m_source;
    signed char m_previousFacing;
    signed char m_direction;
    type_point m_destination;
};

// Teleport shares the move record's format and undo operation.
class type_record_teleport : public type_record_move_hero {
public:
    type_record_teleport(hero* _hero, type_point _destination);

protected:
    type_record_teleport() {}

public:
    static type_event_record* create();
    virtual type_event_record_type get_type() const;
    virtual void replay(bool draw);
};

// Both mine and town claims store the old owner before the new owner
// in a save file, reversing the two bytes in memory.
class type_record_claim_mine : public type_event_record {
public:
    static type_event_record* create();
    virtual type_event_record_type get_type() const;
    virtual bool load(TAbstractFile* infile, int version);
    virtual bool save(TAbstractFile* outfile);
    virtual void replay(bool draw);
    virtual void undo();

    type_record_claim_mine(long _id, char _owner);

protected:
    type_record_claim_mine() {}
public:

    int m_id;
    signed char m_newOwner;
    signed char m_oldOwner;
};

class type_record_claim_town : public type_record_claim_mine {
public:
    type_record_claim_town(long _id, char _new_owner);

protected:
    type_record_claim_town() {}

public:
    static type_event_record* create();
    virtual type_event_record_type get_type() const;
    virtual void replay(bool draw);
    virtual void undo();
};

// Early saves store only the acting player and the boat ID. Newer saves
// include the previous and current occupancy flags and two hero IDs.
// Each hero ID takes two bytes on disk.
class type_record_hide_boat : public type_event_record {
public:
    static type_event_record* create();
    virtual type_event_record_type get_type() const;
    virtual bool load(TAbstractFile* infile, int version);
    virtual bool save(TAbstractFile* outfile);
    virtual void replay(bool draw);
    virtual void undo();
    type_record_hide_boat(boat* _current_boat, bool occupied,
                          THeroID occupyingHero);

protected:
    type_record_hide_boat() {}
public:

    boat* m_currentBoat;
    unsigned char m_occupied;
    unsigned char m_previousOccupied;
    THeroID m_occupyingHero;
    THeroID m_previousOccupyingHero;
};

// Showing a boat also records its destination and original position.
class type_record_show_boat : public type_record_hide_boat {
public:
    static type_event_record* create();
    virtual type_event_record_type get_type() const;
    virtual bool load(TAbstractFile* infile, int version);
    virtual bool save(TAbstractFile* outfile);
    virtual void replay(bool draw);
    virtual void undo();
    type_record_show_boat(boat* _current_boat, type_point _location);

protected:
    type_record_show_boat() {}

public:
    type_point m_location;           // replay destination
    type_point m_previousLocation;  // restored by undo
};

// Undo places the erased object back on the map by ID and restores
// the trigger tile's extra data and object index.
class type_record_erase : public type_event_record {
public:
    static type_event_record* create();
    virtual type_event_record_type get_type() const;
    virtual bool load(TAbstractFile* infile, int version);
    virtual bool save(TAbstractFile* outfile);
    virtual void replay(bool draw);
    virtual void undo();
    type_record_erase(type_point _location, long _object_id,
                      unsigned long _extra_info, long _object_index);

protected:
    type_record_erase() {}

public:
    type_point m_location;
    long m_objectId;
    unsigned long m_extraInfo;
    long m_objectIndex;
};

// When undoing a garrison change, restore the owner without putting
// the hero back on the adventure map.
class type_record_hide_hero : public type_event_record {
public:
    static type_event_record* create();
    virtual type_event_record_type get_type() const;
    virtual bool load(TAbstractFile* infile, int version);
    virtual bool save(TAbstractFile* outfile);
    virtual void replay(bool draw);
    virtual void undo();

    type_record_hide_hero(hero* _hero, char _owner, bool townGarrison);

protected:
    type_record_hide_hero() {}
public:

    hero* m_currentHero;
    signed char m_newOwner;
    signed char m_prevOwner;
    unsigned char m_townGarrison;
};

// Showing a hero also saves the new and previous positions and boat flags.
class type_record_show_hero : public type_record_hide_hero {
public:
    static type_event_record* create();
    virtual type_event_record_type get_type() const;
    virtual bool load(TAbstractFile* infile, int version);
    virtual bool save(TAbstractFile* outfile);
    virtual void replay(bool draw);
    virtual void undo();
    type_record_show_hero(hero* _hero, char _owner, type_point _location,
                          bool _is_boat);

protected:
    type_record_show_hero() {}
public:

    type_point m_location;          // replay destination
    type_point m_previousLocation; // restored by undo
    unsigned char m_onBoat;        // replay state
    unsigned char m_previousBoat;  // restored by undo
};

class type_record_player_death : public type_event_record {
public:
    static type_event_record* create();
    virtual type_event_record_type get_type() const;
    virtual bool load(TAbstractFile* infile, int version);
    virtual bool save(TAbstractFile* outfile);
    virtual void replay(bool draw);

protected:
    type_record_player_death() {}
public:
    type_record_player_death(char _player_id);
    virtual void undo();

    signed char m_deadPlayer;  // distinct from the acting player
};

class type_record_shroud : public type_event_record {
public:
    struct type_shroud_change : public type_point {
        unsigned short old_value;
        unsigned short new_value;
    };

    type_record_shroud();

    static type_event_record* create();

    virtual type_event_record_type get_type() const;
    virtual bool load(TAbstractFile* infile, int version);
    virtual bool save(TAbstractFile* outfile);
    virtual void replay(bool draw);
    virtual void undo();

    void add_change(int x, int y, int z, short old_value, short new_value);

    long get_change_count() const { return m_changes.size(); }

    std::vector<type_shroud_change> m_changes;
};

#endif
