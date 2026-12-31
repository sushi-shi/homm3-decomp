#ifndef HOMM3_ERA_PICKER_H
#define HOMM3_ERA_PICKER_H
#include <vector>
class hero;
struct type_artifact;
class heroWindow;
struct message;
namespace Era {
// Whether the middle mouse button does something. The game itself never sees it.
bool pickerOn();
// Fill the choices and return the number of spell scrolls at the end.
int pickerItems(hero& who, int slot, std::vector<type_artifact>& items);
// Whether this click asks for the artifacts that fit a slot.
bool pickerClick(const message& msg);
enum PickerAnswer { PickerNotAsked, PickerSame, PickerChanged };
// The window with them, below the "item" of the slot. Not asked: no slot of an
// own hero was meant.
PickerAnswer pickArtifact(heroWindow& window, int item, hero* who, int slot);
}
#endif
