#ifndef HOMM3_EVENT_RECORD_H
#define HOMM3_EVENT_RECORD_H

#include <vector>

#include "heroid.h"
#include "struct.h"

class TAbstractFile;
class hero;
class boat;
class NewmapCell;

// Record discriminant returned by get_type().
enum type_event_record_type {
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

// Polymorphic base of the recorded adventure actions.
class type_event_record {
public:
    type_event_record();
    virtual ~type_event_record();
    virtual type_event_record_type get_type() const = 0;
    virtual bool load(TAbstractFile* infile, int version);
    virtual bool save(TAbstractFile* outfile);
    virtual void replay(bool draw);
    virtual void undo();

    char get_player_id() const { return m_playerId; }

    signed char m_playerId;
};

// A recorded hero step. load/save serialize player_id, the hero's own id
// (hero+0x1a, re-resolved to &gpGame->heroes[id] on load), direction, source
// and destination.
class type_record_move_hero : public type_event_record {
public:
    static type_event_record* create();
    virtual type_event_record_type get_type() const;
    virtual bool load(TAbstractFile* infile, int version);
    virtual bool save(TAbstractFile* outfile);
    virtual void replay(bool draw);
    virtual void undo();
    // The hero, its CURRENT facing byte snapshotted into restore_flag,
    // the step direction, the hero's own map point into source and the
    // caller's into destination.
    type_record_move_hero(hero* who, char _direction, type_point _destination);

    type_record_move_hero() {}

    hero* m_currentHero;
    type_point m_source;           // hero position before the move
    signed char m_restoreFlag;    // hero+0x47 snapshot (not serialized)
    signed char m_direction;
    type_point m_destination;
};

// Teleport reuses move_hero's whole serializer and its undo. Only get_type
// and replay differ.
class type_record_teleport : public type_record_move_hero {
public:
    // record_teleport reads hero+0x47 TWICE - once at the call site for
    // this argument and once inside the base body for restore_flag.
    type_record_teleport(hero* who, type_point _destination);

    type_record_teleport() {}

    static type_event_record* create();
    virtual type_event_record_type get_type() const;
    virtual void replay(bool draw);
};

class type_record_claim_mine : public type_event_record {
public:
    static type_event_record* create();
    virtual type_event_record_type get_type() const;
    virtual bool load(TAbstractFile* infile, int version);
    virtual bool save(TAbstractFile* outfile);
    virtual void replay(bool draw);
    virtual void undo();

    type_record_claim_mine(long _id, char _owner);

    type_record_claim_mine() {}

    int m_id;
    signed char m_newOwner;
    signed char m_oldOwner;
};

// The town variant has the same four-field tail. replay writes new_owner to
// towns[id].owner; undo restores old_owner from the following byte.
class type_record_claim_town : public type_record_claim_mine {
public:
    type_record_claim_town(long _id, char _new_owner);

    type_record_claim_town() {}

    static type_event_record* create();
    virtual type_event_record_type get_type() const;
    virtual void replay(bool draw);
    virtual void undo();
};

// A recorded boat-hide. load/save serialize the boat (by its byte id at boat+0x19,
// re-resolved via &gpGame->boats[]); two flag bytes and two hero IDs are only present in
// save versions [0x12,0x1e] except 0x1c, or >= 0x23; older saves default them to
// {1,0,-1,-1}.
class type_record_hide_boat : public type_event_record {
public:
    static type_event_record* create();
    virtual type_event_record_type get_type() const;
    virtual bool load(TAbstractFile* infile, int version);
    virtual bool save(TAbstractFile* outfile);
    virtual void replay(bool draw);
    virtual void undo();
    type_record_hide_boat(boat* currentBoat, unsigned char occupied,
                          THeroID occupyingHero);

    type_record_hide_boat() {}

    boat* m_currentBoat;
    unsigned char m_occupied;  // replay occupancy (old-save default 1)
    unsigned char m_previousOccupied;  // undo occupancy (old-save default 0)
    THeroID m_occupyingHero;         // replay hero ID (old-save default -1)
    THeroID m_previousOccupyingHero; // undo hero ID (old-save default -1)
};

// show_boat extends hide_boat with two trailing type_points. load calls
// hide_boat::load then reads them. The two are four bytes apiece and
// serialized whole, which is why they read as dwords in load/save.
class type_record_show_boat : public type_record_hide_boat {
public:
    static type_event_record* create();
    virtual type_event_record_type get_type() const;
    virtual bool load(TAbstractFile* infile, int version);
    virtual bool save(TAbstractFile* outfile);
    virtual void replay(bool draw);
    virtual void undo();
    type_record_show_boat(boat* _current_boat, type_point _location);

    type_record_show_boat() {}

    type_point m_location;           // replay destination
    type_point m_previousLocation;  // restored by undo
};

// A recorded object erasure. load/save serialize four dwords after
// player_id, in declaration order: the map location, the erased object's id,
// its extra-info word and its object-list index.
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

    type_record_erase() {}

    type_point m_location;
    long m_objectId;
    unsigned long m_extraInfo;
    long m_objectIndex;
};

// The final byte records whether the hero was a town garrison, in which
// case undo must not put it on the map.
class type_record_hide_hero : public type_event_record {
public:
    static type_event_record* create();
    virtual type_event_record_type get_type() const;
    virtual bool load(TAbstractFile* infile, int version);
    virtual bool save(TAbstractFile* outfile);
    virtual void replay(bool draw);
    virtual void undo();

    type_record_hide_hero(hero* who, char newOwner,
                          unsigned char townGarrison);

    type_record_hide_hero() {}

    hero* m_currentHero;
    signed char m_newOwner;
    signed char m_prevOwner;
    unsigned char m_townGarrison;
};

// show_hero extends hide_hero with the replay and undo map locations followed
// by the corresponding aboard-boat flags.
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

    type_record_show_hero() {}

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

    type_record_player_death() {}
    type_record_player_death(char _player_id);
    virtual void undo();

    signed char m_extra;  // second serialized byte (role TBD)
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
