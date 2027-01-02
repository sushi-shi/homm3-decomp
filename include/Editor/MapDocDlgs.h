// The map document's questions and messages (MapDocDlgs.cpp).
#ifndef HOMM3_EDITOR_MAPDOCDLGS_H
#define HOMM3_EDITOR_MAPDOCDLGS_H

#include "Platform/Utf8.h"

class TFileFailure;
class TMapDoc;

// A message box under the editor's title.
void showMapEditorError(const utf8::Text& text);
void showFileFailure(const utf8::Text& pathName, const TFileFailure& failure);

// The name of a map's file, or "Untitled", as the player reads it.
utf8::Text getMapTitle(const TMapDoc& doc);

// Make a new map as the document's parameters have it, or recover the one that
// an editor left in the autosave file.
void newMapDocument(TMapDoc* pDoc);
// Ask for the next new map's version, size and levels; false when the user
// cancels.
bool promptForNewMapParams(TMapDoc* pDoc);

// Ask for a map's file, starting in the folder of the last one; an empty path
// when the user cancels.
utf8::Text promptForMapToOpen(const utf8::Text& lastPathName);
// Save the map to its file, or to one the user chooses. False when it is not
// saved.
bool saveMapDocument(TMapDoc* pDoc);
bool saveMapDocumentAs(TMapDoc* pDoc);
// Before the map goes: ask whether to save its changes. False when it must
// stay.
bool saveModifiedMap(TMapDoc* pDoc);

// The map's text form.
void exportMapText(TMapDoc* pDoc);
void importMapText(TMapDoc* pDoc);

#endif
