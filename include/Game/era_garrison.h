#ifndef HOMM3_ERA_GARRISON_H
#define HOMM3_ERA_GARRISON_H

class hero;
class combatManager;
class garrison;
class NewmapCell;
namespace Era {
class PassTactics {
public:
    PassTactics(int id, hero& visitor, const garrison& post);
    ~PassTactics();
private:
    hero* m_visitor;
    int m_tactics;
    PassTactics(const PassTactics&);
    void operator=(const PassTactics&);
};

void normalizeGate(NewmapCell& cell);
void loadGarrisons();
void postGuards();
void fillGarrisons();
void growGuards();
void enterPass(int index, int terrain, bool human);
void leavePass(int index, int terrain, hero* victor);
bool defendingPass();
int passObstacle(int index, int& hex);
void defendPass(combatManager& battle, int round);
}
#endif
