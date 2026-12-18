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

// Record discriminant returned by get_type(); values byte-proven from the
// retail get_type bodies (mov eax,N / ret) reached through each class vtable.
// The names are Dreamcast CodeView's type_event_record_type enumerators
// (it also has const_record_none = 0).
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

// Polymorphic base of the recorded adventure actions. Retail's
// replay_available reads the signed owner byte immediately after the vptr;
// Dreamcast supplies the class and `player_id` identity at the same offset.
// Virtual layout (byte-proven from the type_record_* vtables): slot 0 is the
// scalar deleting destructor, slot 1 get_type, then load/save/replay/undo.
// get_type is PURE: slot 1 of the base vtable (0x63de74) is 0x617d9a, which
// is the CRT's __purecall stub (`push 0x19 / call __amsg_exit`) and nothing
// else. Slots 4 and 5 are the empty bodies at 0x485d80 (`ret 4`) and
// 0x5bc690 (`ret`), both /OPT:ICF folds shared with unrelated compilands, so
// both retain their ordinary source definitions here without duplicate RVA claims.
class type_event_record {
public:
    type_event_record();
    virtual ~type_event_record();
    virtual type_event_record_type get_type() const = 0;
    // Original load/save UAA_NPAX publics prove bool results. Complete
    // retains the TAbstractFile stream abstraction and added load version.
    // Derived ok locals infer bool from binary I/O comparisons, not debug byte width.
    virtual bool load(TAbstractFile* infile, int version);
    virtual bool save(TAbstractFile* outfile);
    // Original replay publics for this base and all eleven overrides are
    // UAAX_N: the draw formal is bool, independently of lowered byte records.
    virtual void replay(bool draw);
    virtual void undo();

    DC_ADDRESS(0x08ec5c, 0x4)
    DC_LOC(64, 2)  // DC stub
    char get_player_id() const { return m_playerId; }

    signed char m_playerId;  // +0x04
};

// A recorded hero step. load/save (0x49a690/0x49a750) serialize player_id,
// the hero's own id (hero+0x1a, re-resolved to &gpGame->heroes[id] on load),
// direction(+0x11), source(+0xc) and destination(+0x12); the +0x10 byte holds
// the pre-move hero attribute (hero+0x47) and is captured at record time, not
// serialized. undo (0x49a910) restores source, +0x10 and re-obscures the cell.
class type_record_move_hero : public type_event_record {
public:
    static type_event_record* create();
    virtual type_event_record_type get_type() const OVERRIDE;
    virtual bool load(TAbstractFile* infile, int version) OVERRIDE;
    virtual bool save(TAbstractFile* outfile) OVERRIDE;
    virtual void replay(bool draw) OVERRIDE;
    virtual void undo() OVERRIDE;
    // Retail's record_move (0x49cd50) expands this: the hero, its CURRENT
    // facing byte snapshotted into restore_flag, the step direction, the
    // hero's own map point into source and the caller's into destination.
    type_record_move_hero(hero* _hero, char _direction, type_point _destination);

protected:
    DC_ADDRESS(0x08ec60, 0x6c)
    DC_LOC(85, 1)
    type_record_move_hero() {}
public:

    hero* m_currentHero;          // +0x08
    type_point m_source;           // +0x0c - hero position before the move
    signed char m_previousFacing; // +0x10 - the hero's facing before the move (not serialized)
    signed char m_direction;       // +0x11
    type_point m_destination;      // +0x12
};

// Teleport reuses move_hero's whole serializer and its undo: slots 2, 3 and
// 5 of its vtable (0x63dea4) are literally move_hero's addresses. Only
// get_type and replay differ.
class type_record_teleport : public type_record_move_hero {
public:
    // record_teleport (0x49cf50) reads hero+0x47 TWICE - once at the call
    // site for this argument and once inside the base body for
    // restore_flag - which is what proves the facing is forwarded here.
    type_record_teleport(hero* _hero, type_point _destination);

protected:
    // Evidence: the protected default constructors of the teleport,
    // claim-town and show-boat records fit the SoD 3.1 jump table; only
    // their static create() calls them.
    DC_ADDRESS(0x08ed18, 0x3c)
    DC_LOC(108, 1)
    type_record_teleport() {}

public:
    static type_event_record* create();
    virtual type_event_record_type get_type() const OVERRIDE;
    virtual void replay(bool draw) OVERRIDE;
};

// Retail serializes these four fields in address order except that the two
// owner bytes are written old-then-new. replay reads new_owner at +0x0c;
// undo reads old_owner at +0x0d and restores mines[id].playerOwner.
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

// The town variant has the same four-field tail. replay writes new_owner to
// towns[id].owner; undo restores old_owner from the following byte.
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

// A recorded boat-hide. load/save (0x49ad00/0x49adf0) serialize the boat (by its
// byte id at boat+0x19, re-resolved via &gpGame->boats[]); two flag bytes(+0xc,
// +0xd) and two hero IDs (+0x10/+0x14, THeroID in memory, signed 16-bit on disk) are only
// present in save versions [0x12,0x1e] except 0x1c, or >= 0x23; older saves
// default them to {1,0,-1,-1}.
class type_record_hide_boat : public type_event_record {
public:
    static type_event_record* create();
    virtual type_event_record_type get_type() const OVERRIDE;
    virtual bool load(TAbstractFile* infile, int version) OVERRIDE;
    virtual bool save(TAbstractFile* outfile) OVERRIDE;
    virtual void replay(bool draw) OVERRIDE;
    virtual void undo() OVERRIDE;
    // The +0xc/+0x10 pair is the state replay installs and comes from the
    // caller; the +0xd/+0x14 pair is the boat's CURRENT state, snapshotted
    // here for undo.
    type_record_hide_boat(boat* _current_boat, bool occupied,
                          THeroID occupyingHero);

protected:
    DC_ADDRESS(0x08eeb0, 0x3c)
    DC_LOC(169, 1)
    type_record_hide_boat() {}
public:

    boat* m_currentBoat;      // +0x08
    // Replay 0x49ae80 installs the caller's new occupancy/hero pair;
    // the constructor supplies these role-derived names (PC-only fields).
    unsigned char m_occupied;  // +0x0c - replay occupancy (old-save default 1)
    // Undo 0x49aed0 restores the snapshot taken from the original boat.
    unsigned char m_previousOccupied;  // +0x0d - undo occupancy (old-save default 0)
    THeroID m_occupyingHero;         // +0x10 - replay hero ID (old-save default -1)
    THeroID m_previousOccupyingHero; // +0x14 - undo hero ID (old-save default -1)
};

// show_boat extends hide_boat with two trailing type_points (+0x18/+0x1c).
// load calls hide_boat::load then reads them; save inlines hide_boat::save
// then writes them. The two are four bytes apiece and serialized whole, which
// is why they read as dwords in load/save - but replay unpacks +0x18 into the
// boat's x/y/z and undo unpacks +0x1c, both with the 10/10/4 bitfield shifts,
// and that is what types them.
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

// A recorded object erasure. load/save (0x49b190/0x49b220) serialize four
// dwords after player_id, in declaration order: the map location, the erased
// object's id, its extra-info word and its object-list index.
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

    DC_ADDRESS(0x08eff0, 0x54)
    DC_LOC(214, 1)
    type_record_erase() {}

    type_point m_location;         // +0x08
    long m_objectId;              // +0x0c
    unsigned long m_extraInfo;    // +0x10
    long m_objectIndex;           // +0x14
};

// Dreamcast names the complete tail; retail independently proves each
// offset through load/save/replay/undo. The final byte records whether the
// hero was a town garrison, in which case undo must not put it on the map.
class type_record_hide_hero : public type_event_record {
public:
    static type_event_record* create();
    virtual type_event_record_type get_type() const OVERRIDE;
    virtual bool load(TAbstractFile* infile, int version) OVERRIDE;
    virtual bool save(TAbstractFile* outfile) OVERRIDE;
    virtual void replay(bool draw) OVERRIDE;
    virtual void undo() OVERRIDE;

    // HD Android: type_record_hide_hero(hero*, char, bool).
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

// show_hero extends hide_hero with the replay and undo map locations followed
// by the corresponding aboard-boat flags. Retail replay reads the first pair;
// undo reads the second pair.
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

    // Retail replay sign-extends this serialized byte for both the player-name
    // lookup and the dialog payload; the role is still unknown, but its
    // signedness is byte-proven.
    signed char m_deadPlayer;  // +0x08 - the player who died (replay names him)
};

class type_record_shroud : public type_event_record {
public:
    struct type_shroud_change : public type_point {
        unsigned short old_value;
        unsigned short new_value;
    };

    // Defined out of line ahead of create() in event_record.cpp (see there).
    type_record_shroud();

    static type_event_record* create();

    virtual type_event_record_type get_type() const OVERRIDE;
    virtual bool load(TAbstractFile* infile, int version) OVERRIDE;
    virtual bool save(TAbstractFile* outfile) OVERRIDE;
    virtual void replay(bool draw) OVERRIDE;
    virtual void undo() OVERRIDE;

    // E:\gamedcs\event_record.cpp:978 () and event_record.h:319
    // (dc 0x8f258). Neither survives as a retail body - the carve leaves no
    // row between save (0x49bdf0) and replay (0x49be60) - so Complete
    // expanded both into game::SetVisibility / game::ResetVisibility.
    void add_change(int x, int y, int z, short old_value, short new_value);

    DC_ADDRESS(0x08f258, 0x18)
    DC_LOC(319, 2)
    long get_change_count() const { return m_changes.size(); }

    std::vector<type_shroud_change> m_changes;  // +0x08 (allocator at +0x08)
};

#endif  /* HOMM3_EVENT_RECORD_H */
