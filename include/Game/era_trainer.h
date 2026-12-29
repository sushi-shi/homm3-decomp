#ifndef HOMM3_ERA_TRAINER_H
#define HOMM3_ERA_TRAINER_H
class hero;
class town;
struct type_point;

namespace Era {
struct EditDialog;
struct EditDialogResult;
struct Henchman;
enum TrainerOption { Coordinates, ShowEvents, Passability, Builder, Scanner, Multicast };
void startTrainer(bool active,bool hints);
bool trainerShortcut(unsigned key);
bool trainingOption(TrainerOption option);
int currentTool();
void tileHint(int x,int y,int z);
void showMapFlags(int x,int y,int z,int width,int height,int scrollX,int scrollY);
void saveHenchman(int id,const Henchman& teammate);
void trainerSnapshot(EditDialog& input,const type_point* pointer);
bool trainerAction(hero* who,town* city,const type_point* point,const EditDialogResult& change,bool ask);
}

#endif
