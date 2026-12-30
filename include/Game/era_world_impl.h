#ifndef HOMM3_ERA_WORLD_IMPL_H
#define HOMM3_ERA_WORLD_IMPL_H

// Shared by the files that implement the members of era/world.py:
// era_world_game.cpp, era_world_hero.cpp, era_world_town.cpp,
// era_world_map.cpp, era_world_contents.cpp, era_world_army.cpp,
// era_world_gear.cpp, era_world_catalog.cpp, era_world_battle.cpp,
// era_world_rules.cpp and era_world_ui.cpp.
// A member checks its arguments against the live game
// and answers, refuses or reports a fault. It knows no rule.
#include "platform.h"
#include "terrain.h"
#include "includes.h"
#include "game.h"
#include "global.h"
#include "hero.h"
#include "town.h"
#include "mapcell.h"
#include "armygrp.h"
#include "sskilltraits.h"
#include "era.h"
#include "era_world.h"
#include "era_rule_settings.h"
#include "era_world_api.h"

#include <string>
#include <vector>

class army;
class combatManager;

namespace Era {
struct ScreenButton;

namespace World {

// A fault is a mistake of the script and ends its handler.
int fault(Call& c, const char* why);
// A refusal is an ordinary answer: not enough gold, no room, nobody to ask.
int refuse(Call& c, const char* why);
int gone(Call& c, const char* kind);
// The numbers that name a square or a troop below, the only battle, and the
// word of a campfire, which has the goods below their amount.
//
//     16 15     8 7      0
//    +--+--------+--------+
//    |z |   y    |   x    |   a square
//    +--+--------+--------+
enum HandleParts {
    RunningBattle = 0,
    SquareBits = 8, SquareMask = 255, LayerShift = 16, LayerMask = 1, LastSquare = 0x1ffff,
    SlotBits = 3, SlotMask = 7, SlotRange = 8,      // SlotRange numbers belong to each army
    CampfireBits = 4, CampfireGoods = 15
};
// Results.
int number(Call& c, int value);
int words(Call& c, const char* text);
void splitRows(const char* text, std::vector<std::string>& rows, char separator = '\x1e');
// A list that outgrows the call is a fault, never a shorter list.
void append(Call& c, int value);
// A handle, or nothing for a negative id.
int handle(Call& c, int id);

playerData* findPlayer(int color);
hero* findHero(int id);
// An artifact of a hero is named by the hero and its place, worn ones first:
// hero * 128 + slot, or hero * 128 + kNumArtifactSlots + place in the pack.
hero* findPiece(int id);
town* findTown(int id);
// A map object is named by its square: x + y * 256 + z * 65536.
NewmapCell* findObject(int id);
class ScriptWindow;
struct WindowItem;
ScriptWindow* findWindow(int id);
WindowItem* findItem(int id);
ScreenButton* findButton(int id);
type_point squarePoint(int id);
// An army is named by its holder and the holder's number in its pool, a
// place in it by the army and the slot:
//
//     27   23 22                  3 2    0
//    +-------+---------------------+------+
//    | holder|       number        | slot |   a troop
//    +-------+---------------------+------+
//            the same without the slot         an army
// A fighter is one of two armies between HeroFights and HeroFought, such as
// a band, which has no army of its own on the map.
enum Holder {
    HeldByHero, HeldByTown, HeldByGarrison, HeldByMine, HeldByDwelling, HeldByBank, HeldByBox, HeldByBand, HeldByFighter,
    HeldByTreasure
};
int armyOf(Holder holder, int index);
Holder holderOf(int army);
int holderIndex(int army);
// -1 for a band and for an army that only exists for a calculation.
int armyNumber(const armyGroup& group);
armyGroup* findArmy(int id);
armyGroup* findTroop(int id);
// An artifact is named by its hero and its place, worn 0 to 18 or in the pack.
NewmapCell* findSquare(int id);
bool warMachine(int id);
TCreatureTypeTraits* findCreature(int id);
TArtifactTraits* findArtifact(int id);
const TSSkillTraits* findSkill(int id);
// With the effects of creatures behind the spells.
TSpellTraits* findSpell(int id);
// NULL for what no hero can learn.
const TSpellTraits* heroSpell(int id);
int squareOf(int x, int y, int z);
int colorOf(const playerData& self);
// A value of the computer in ten thousandths, 0 for none.
int inTenThousands(double value);
// The color, or -1 for nobody.
int owner(int color);
// The victory condition or a quest asks for the artifact or for a set that
// it belongs to.
bool wantedArtifact(int id);
int readSetting(Call& c, Setting which);
int assignSetting(Call& c, Setting which);
// The number of a hero for a handle, -1 for nobody. It is not the hero's own
// number for one who only leads in this battle.
int heroHandle(const hero* who);
// The running battle is number 0. A stack has the number of its spawn.
combatManager* findBattle(int id);
army* findStack(int id);
// The rank at which the hero of a side would cast a spell on a stack now, -1
// if the hero does not know it, cannot pay for it or cannot aim it there.
int spellMastery(combatManager& battle, int side, int spell, const army* target);
// Take back the changes of stats whose rounds are over.
void endTimedChanges();
// Dialogs belong to the person at this computer during their own turn.
bool watching();
// The same before a dialog opens. In a person's visit to a place of the map
// the first one puts the hero back into the panel at the lower right, where a
// message or the day may still hide the skills that the dialog is about.
bool facing();
class Reception {
    bool m_before;
public:
    explicit Reception(bool human);
    ~Reception();
};
// A person plays this color at this computer, whoever has the turn.
bool present(const playerData& self);

// Seven slots of an artifact merchant, in the towns or in a black market.
int wareOf(const TArtifact* wares, Call& c);
int setWareOf(TArtifact* wares, Call& c);

// The view is drawn again once the handler is done.
void changedMap();
// What waits in a windmill, water wheel, mystical garden or warehouse, also
// under a hero.
bool siteStock(NewmapCell& cell, int& resource, int& amount);
// The mine on the square of a call, also under a hero. No lighthouse.
mine* mineAt(const Call& c);
// A name can later become a format string and must not be blank.
bool validName(const char* name, unsigned longest);

#include "world_prototypes.inc"

}
}

#endif
