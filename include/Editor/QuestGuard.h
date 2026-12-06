// QuestGuard.h - a Quest Guard: a quest location that only lets a hero
// pass.
#ifndef HOMM3_EDITOR_QUESTGUARD_H
#define HOMM3_EDITOR_QUESTGUARD_H

#include "Editor/QuestLocation.h"

class TQuestGuard : public TQuestLocation {
public:
    TQuestGuard(const TObjectType& objType);
    TQuestGuard(const TObjectType& objType, TRawIStream* pIStream, int version);
};

#endif
