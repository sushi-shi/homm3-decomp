#ifndef HOMM3_ERA_TRAINER_H
#define HOMM3_ERA_TRAINER_H
class combatManager;
class hero;
class town;
struct type_point;

namespace Era {
struct EditDialog;
struct EditDialogResult;
void describeEditor(EditDialog& e,hero* who,town* city,const type_point* pointer);
bool canEditTile(const type_point& point,const EditDialogResult& change);
struct Henchman;
enum TrainerOption { Coordinates, ShowEvents, Passability, Builder, Scanner, Multicast };
// The tools belong to a local game of one person, see era/README.md.
void startTrainer(bool active);
// F2, F3 and F6, and a click with Alt held, on the adventure map or in a battle. True if a tool took it.
bool developerKey(int screen,int key,int modifiers,const type_point* pointer);
bool developerClick(int item,int slot,const type_point* pointer);
bool trainingOption(TrainerOption option);
void trainerAfterCast(combatManager& battle);
void tileHint(int x,int y,int z);
class TrainerOverlay {
    int m_level, m_playerBit;
    bool m_events, m_pass;
public:
    explicit TrainerOverlay(int level);
    void showMapFlags(int x,int y,int left,int top) const;
};
void saveHenchman(int id,const Henchman& teammate);
bool trainerAction(hero* who,town* city,const type_point* point,const EditDialogResult& change,bool ask,int owner=-1);
}

#endif
