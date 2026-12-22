#ifndef HOMM3_ERA_EDITOR_H
#define HOMM3_ERA_EDITOR_H

class hero;
class town;
struct type_point;
namespace Era {
struct EditDialogResult;
bool edit(bool trainer,hero* selected,const type_point* pointer,int entry,int selection);
bool applyEdit(hero* who,town* city,int slot,const EditDialogResult& change,bool ask,int player=-1);
int selectedColor(const char* target);
bool editTraining(hero* who,int slot,int value,bool ranks,bool assign);
bool editOwner(hero* who,town* city,int player);
bool exportState();
}

#endif
