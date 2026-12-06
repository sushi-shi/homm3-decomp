// QuestGuard.cpp - a Quest Guard: a quest location with nothing of its
// own.
#include "Editor/stdafx.h"
#include "Editor/common.h"
#include "terrain.h"

#include "Editor/QuestGuard.h"

TQuestGuard::TQuestGuard(const TObjectType& objType) : TGameObject(objType), TQuestLocation(objType)
{
}

TQuestGuard::TQuestGuard(const TObjectType& objType, TRawIStream* pIStream, int version)
    : TGameObject(objType), TQuestLocation(objType, pIStream, version)
{
}
