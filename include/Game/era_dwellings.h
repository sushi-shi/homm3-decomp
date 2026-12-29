#ifndef HOMM3_ERA_DWELLINGS_H
#define HOMM3_ERA_DWELLINGS_H
class armyGroup;
class generator;
class hero;
class recruitUnit;
class town;
namespace Era {
// The weekly growth of a dwelling on the map, with WoG's options 7 and 8.
void growDwelling(generator& home);
bool recruitFree(generator& home, int slot, armyGroup& group);
// The dwellings of the level 8 creatures (map objects 17/80 to 17/88) have rules
// of their own, unless WoG's option 0 makes them like all others.
void godsStart();
void godsMorning(int player);
// True: the visit ends here.
bool godsHome(const hero* who, int id, bool human);
void godsVisited(int id, bool human);
// Their creatures wait in a town of their kind: one more choice in the window of
// its upgraded dwelling of level 7.
class GodsOffer {
    int m_id;
    short m_stock;
public:
    GodsOffer(const town& city, recruitUnit& window);
    ~GodsOffer();
};
}
#endif
