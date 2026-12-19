#ifndef HOMM3_EVENT_RECORD_H
#define HOMM3_EVENT_RECORD_H

#include "va.h"

#include <vector>

#include "heroid.h"
#include "struct.h"

class TAbstractFile;
class hero;
class boat;
class NewmapCell;

// The save file stores one byte per event type. Zero has no factory.
//
// Evidence: Dreamcast type 0x52da names the entries. The get_type slots in the
// Windows vtables return the same values.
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
//
// Slot 1 of the base vtable at 0x63de74 points to __purecall. The
// empty replay and undo slots share code with other classes. Dreamcast
// has forward records for these classes, so member names are inferred
// except for the fields of type_shroud_change.
class type_event_record {
public:
    type_event_record();
    virtual ~type_event_record();
    virtual type_event_record_type get_type() const = 0;
    // Pass the save version so each record can read its older formats.
    //
    // Evidence: Dreamcast names bool results and a bool replay argument.
    // Windows adds the save version to load.
    virtual bool load(TAbstractFile* infile, int version);
    virtual bool save(TAbstractFile* outfile);
    virtual void replay(bool draw);
    virtual void undo();

    DC_ADDRESS(0x08ec5c, 0x4)
    DC_LOC(64, 2)  // DC stub
    char get_player_id() const { return m_playerId; }

    signed char m_playerId;  // +0x04
};

// A move records the hero's facing for undo. The saved event contains
// only the player, hero ID, direction and two map points.
class type_record_move_hero : public type_event_record {
public:
    static type_event_record* create();
    virtual type_event_record_type get_type() const OVERRIDE;
    virtual bool load(TAbstractFile* infile, int version) OVERRIDE;
    virtual bool save(TAbstractFile* outfile) OVERRIDE;
    virtual void replay(bool draw) OVERRIDE;
    virtual void undo() OVERRIDE;
    type_record_move_hero(hero* _hero, char _direction, type_point _destination);

protected:
    DC_ADDRESS(0x08ec60, 0x6c)
    DC_LOC(85, 1)
    type_record_move_hero() {}
public:

    hero* m_currentHero;           // +0x08
    type_point m_source;           // +0x0c
    signed char m_previousFacing;  // +0x10
    signed char m_direction;       // +0x11
    type_point m_destination;      // +0x12
};

// Teleport shares the move record's format and undo operation.
class type_record_teleport : public type_record_move_hero {
public:
    type_record_teleport(hero* _hero, type_point _destination);

protected:
    DC_ADDRESS(0x08ed18, 0x3c)
    DC_LOC(108, 1)
    type_record_teleport() {}

public:
    static type_event_record* create();
    virtual type_event_record_type get_type() const OVERRIDE;
    virtual void replay(bool draw) OVERRIDE;
};

// Both mine and town claims store the old owner before the new owner
// in a save file, reversing the two bytes in memory.
class type_record_claim_mine : public type_event_record {
public:
    static type_event_record* create();
    virtual type_event_record_type get_type() const OVERRIDE;
    virtual bool load(TAbstractFile* infile, int version) OVERRIDE;
    virtual bool save(TAbstractFile* outfile) OVERRIDE;
    virtual void replay(bool draw) OVERRIDE;
    virtual void undo() OVERRIDE;

    type_record_claim_mine(long _id, char _owner);

protected:
    DC_ADDRESS(0x08eda0, 0x3c)
    DC_LOC(128, 1)
    type_record_claim_mine() {}
public:

    int m_id;                 // +0x08
    signed char m_newOwner;  // +0x0c
    signed char m_oldOwner;  // +0x0d
};

class type_record_claim_town : public type_record_claim_mine {
public:
    type_record_claim_town(long _id, char _new_owner);

protected:
    DC_ADDRESS(0x08ee28, 0x3c)
    DC_LOC(149, 1)
    type_record_claim_town() {}

public:
    static type_event_record* create();
    virtual type_event_record_type get_type() const OVERRIDE;
    virtual void replay(bool draw) OVERRIDE;
    virtual void undo() OVERRIDE;
};

// Early saves store only the acting player and the boat ID. Newer saves
// include the previous and current occupancy flags and two hero IDs.
// Each hero ID takes two bytes on disk.
class type_record_hide_boat : public type_event_record {
public:
    static type_event_record* create();
    virtual type_event_record_type get_type() const OVERRIDE;
    virtual bool load(TAbstractFile* infile, int version) OVERRIDE;
    virtual bool save(TAbstractFile* outfile) OVERRIDE;
    virtual void replay(bool draw) OVERRIDE;
    virtual void undo() OVERRIDE;
    type_record_hide_boat(boat* _current_boat, bool occupied,
                          THeroID occupyingHero);

protected:
    DC_ADDRESS(0x08eeb0, 0x3c)
    DC_LOC(169, 1)
    type_record_hide_boat() {}
public:

    boat* m_currentBoat;              // +0x08
    unsigned char m_occupied;         // +0x0c
    unsigned char m_previousOccupied; // +0x0d
    THeroID m_occupyingHero;          // +0x10
    THeroID m_previousOccupyingHero;  // +0x14
};

// Showing a boat also records its destination and original position.
class type_record_show_boat : public type_record_hide_boat {
public:
    static type_event_record* create();
    virtual type_event_record_type get_type() const OVERRIDE;
    virtual bool load(TAbstractFile* infile, int version) OVERRIDE;
    virtual bool save(TAbstractFile* outfile) OVERRIDE;
    virtual void replay(bool draw) OVERRIDE;
    virtual void undo() OVERRIDE;
    type_record_show_boat(boat* _current_boat, type_point _location);

protected:
    DC_ADDRESS(0x08ef38, 0x6c)
    DC_LOC(190, 1)
    type_record_show_boat() {}

public:
    type_point m_location;           // +0x18 - replay destination
    type_point m_previousLocation;  // +0x1c - restored by undo
};

// Undo places the erased object back on the map by ID and restores
// the trigger tile's extra data and object index.
class type_record_erase : public type_event_record {
public:
    static type_event_record* create();
    virtual type_event_record_type get_type() const OVERRIDE;
    virtual bool load(TAbstractFile* infile, int version) OVERRIDE;
    virtual bool save(TAbstractFile* outfile) OVERRIDE;
    virtual void replay(bool draw) OVERRIDE;
    virtual void undo() OVERRIDE;
    type_record_erase(type_point _location, long _object_id,
                      unsigned long _extra_info, long _object_index);

protected:
    DC_ADDRESS(0x08eff0, 0x54)
    DC_LOC(214, 1)
    type_record_erase() {}

public:
    type_point m_location;         // +0x08
    long m_objectId;              // +0x0c
    unsigned long m_extraInfo;    // +0x10
    long m_objectIndex;           // +0x14
};

// When undoing a garrison change, restore the owner without putting
// the hero back on the adventure map.
class type_record_hide_hero : public type_event_record {
public:
    static type_event_record* create();
    virtual type_event_record_type get_type() const OVERRIDE;
    virtual bool load(TAbstractFile* infile, int version) OVERRIDE;
    virtual bool save(TAbstractFile* outfile) OVERRIDE;
    virtual void replay(bool draw) OVERRIDE;
    virtual void undo() OVERRIDE;

    // Android preserves the extra bool argument for a garrison change.
    type_record_hide_hero(hero* _hero, char _owner, bool townGarrison);

protected:
    DC_ADDRESS(0x08f090, 0x3c)
    DC_LOC(238, 1)
    type_record_hide_hero() {}
public:

    hero* m_currentHero;          // +0x08
    signed char m_newOwner;       // +0x0c
    signed char m_prevOwner;      // +0x0d
    unsigned char m_townGarrison; // +0x0e
};

// Showing a hero also saves the new and previous positions and boat flags.
class type_record_show_hero : public type_record_hide_hero {
public:
    static type_event_record* create();
    virtual type_event_record_type get_type() const OVERRIDE;
    virtual bool load(TAbstractFile* infile, int version) OVERRIDE;
    virtual bool save(TAbstractFile* outfile) OVERRIDE;
    virtual void replay(bool draw) OVERRIDE;
    virtual void undo() OVERRIDE;
    type_record_show_hero(hero* _hero, char _owner, type_point _location,
                          bool _is_boat);

protected:
    DC_ADDRESS(0x08f118, 0x6c)
    DC_LOC(262, 1)
    type_record_show_hero() {}
public:

    type_point m_location;          // +0x10 - replay destination
    type_point m_previousLocation; // +0x14 - restored by undo
    unsigned char m_onBoat;        // +0x18 - replay state
    unsigned char m_previousBoat;  // +0x19 - restored by undo
};

class type_record_player_death : public type_event_record {
public:
    static type_event_record* create();
    virtual type_event_record_type get_type() const OVERRIDE;
    virtual bool load(TAbstractFile* infile, int version) OVERRIDE;
    virtual bool save(TAbstractFile* outfile) OVERRIDE;
    virtual void replay(bool draw) OVERRIDE;

protected:
    DC_ADDRESS(0x08f1d0, 0x3c)
    DC_LOC(286, 1)
    type_record_player_death() {}
public:
    type_record_player_death(char _player_id);
    virtual void undo() OVERRIDE;

    signed char m_deadPlayer;  // +0x08, distinct from the acting player
};

class type_record_shroud : public type_event_record {
public:
    struct type_shroud_change : public type_point {
        unsigned short old_value;
        unsigned short new_value;
    };

    type_record_shroud();

    static type_event_record* create();

    virtual type_event_record_type get_type() const OVERRIDE;
    virtual bool load(TAbstractFile* infile, int version) OVERRIDE;
    virtual bool save(TAbstractFile* outfile) OVERRIDE;
    virtual void replay(bool draw) OVERRIDE;
    virtual void undo() OVERRIDE;

    void add_change(int x, int y, int z, short old_value, short new_value);

    DC_ADDRESS(0x08f258, 0x18)
    DC_LOC(319, 2)
    long get_change_count() const { return m_changes.size(); }

    std::vector<type_shroud_change> m_changes;  // +0x08
};

#endif  /* HOMM3_EVENT_RECORD_H */
