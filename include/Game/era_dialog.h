#ifndef HOMM3_ERA_DIALOG_H
#define HOMM3_ERA_DIALOG_H
#include "armygrp.h"
#include <vector>
struct type_dialog_resource;

namespace Era {
void refreshMapLocators();
void refreshMapResources();
void refreshHero();
void refreshTown();
void refreshDialog();
void setMapWait(bool waiting);
// Kinds of pictures, see EGameResource.
inline bool luckOrMoralePicture(int kind) { return kind >= RES_GOOD_LUCK && kind <= RES_BAD_MORALE; }
inline bool primarySkillPicture(int kind) { return kind >= RES_PRIMARY_SKILL_ATTACK && kind <= RES_PRIMARY_SKILL_KNOWLEDGE; }
// Of the faction that the kind counts.
inline bool buildingPicture(int kind) { return kind >= RES_BUILDING_TT_0 && kind <= RES_BUILDING_TT_8; }
bool validDialogPicture(int kind, int number);
void addPicture(std::vector<type_dialog_resource>& pictures, int kind, int number);
// Takes an empty line as an answer. Only Cancel returns false.
bool askLine(const char* title, const char* prompt, char* output, int capacity);
// IF:Q and IF:N use different dialog layouts, even with just OK. Optional
// captions replace the text below each picture. Kind 7 represents mithril or
// several resources without a number. The result is the dialog's answer.
enum PictureLayout { ThreePictures, EightPictures };
// "captions" has a text for each picture or NULL for the game's own.
int askPictures(const char* text, const std::vector<type_dialog_resource>& pictures, int type,
                const char* const* captions, PictureLayout layout = ThreePictures);
// With ask, return whether the player chose Yes. A notice returns false.
// Only IF:N selects the eight-picture layout, regardless of button count.
bool showPictures(const char* text, const std::vector<type_dialog_resource>& pictures, bool ask,
                  PictureLayout layout = ThreePictures);
// The same with one of the NORMAL_DIALOG kinds of kb.h.
bool showPictures(const char* text, const std::vector<type_dialog_resource>& pictures, int kind,
                  PictureLayout layout = ThreePictures);
}
#endif
