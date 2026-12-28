// A Quest Guard: a quest location that only lets a hero pass. It adds
// nothing to the location.
#ifndef HOMM3_EDITOR_QUESTGUARD_H
#define HOMM3_EDITOR_QUESTGUARD_H

#include "fixed_ints.h"
#include "Editor/QuestLocation.h"

class TQuestGuard : public TQuestLocation {
public:
    TQuestGuard(const TObjectType& objType);
    TQuestGuard(const TObjectType& objType, TRawIStream* pIStream, i32 version);
};

#endif
