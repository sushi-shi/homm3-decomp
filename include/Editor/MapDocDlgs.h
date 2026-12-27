// The map document's questions and messages (MapDocDlgs.cpp).
#ifndef HOMM3_EDITOR_MAPDOCDLGS_H
#define HOMM3_EDITOR_MAPDOCDLGS_H

class TMapDoc;

void newMapDocument(TMapDoc* pDoc);
bool promptForNewMapParams(TMapDoc* pDoc);
// title is the name offered for the file.
void exportMapText(TMapDoc* pDoc, const CString& title);
void importMapText(TMapDoc* pDoc, const CString& title);

#endif
