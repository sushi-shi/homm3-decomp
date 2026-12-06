// ObjectHelp.h - context help for an object type. The map edit window's
// "What's This" command shows the selected object's help.
#ifndef HOMM3_EDITOR_OBJECTHELP_H
#define HOMM3_EDITOR_OBJECTHELP_H

struct TObjectType;

void displayObjectHelp(const TObjectType& objType);

#endif
