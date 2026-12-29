#ifndef HOMM3_ERA_DWELLINGS_H
#define HOMM3_ERA_DWELLINGS_H
class armyGroup;
class generator;
class recruitUnit;
class town;
namespace Era {
bool recruitFree(generator& home, int slot, armyGroup& group);
// One more creature for the window of a town's dwelling, see Enlisting in
// era/schema.py. The window has to close within its life.
class ExtraRecruits {
    int m_town, m_unit;
    short m_offered, m_stock;
    ExtraRecruits(const ExtraRecruits&);
    ExtraRecruits& operator=(const ExtraRecruits&);
public:
    ExtraRecruits(const town& city, recruitUnit& window);
    ~ExtraRecruits();
};
}
#endif
