// bitmap8.cpp - E:\gamedcs\bitmap8.cpp
//
// Retail links this object between bitmap24 and bitmap816. Its one
// surviving contribution is the <string> guard at 0x44f7b0, behind
// bitmap24's own guard 0x44f790 and ahead of Bitmap816's deleting
// destructor 0x44f7d0. Dreamcast's bitmap8.obj defines Bitmap8Bit: three
// constructors (bitmap8.cpp lines 32, 40, 55), the destructor (68), import
// (75), clear (102), exportPCXFile (208) and importPCXFile (248). Nothing
// in Complete references the class, so the linker's /OPT:REF removed its
// functions and its vtable (none lies between Bitmap24Bit's 0x63b9f4 and
// Bitmap816's 0x63ba14).
//
// The Windows source had the class: Loki h3maped compiles Bitmap8.cpp with
// all of it (0x08196074..0x08196514: the three constructors, destructor,
// import, clear, exportPCXFile, importPCXFile and the seven accessors;
// nothing calls them there either), its PCX bodies emptied for Linux, and
// Dreamcast's exportPCXFile calls Victor's allocimage, savepcx and
// freeimage, importPCXFile pcxinfo, allocimage, loadpcx, flipimage and
// freeimage. It is not restored because the image would no longer link:
// LINK resolves every symbol before /OPT:REF discards COMDATs (a scratch
// link of an unreferenced /Gy function calling savepcx fails with LNK2001
// and LNK1120), and our victor.lib defines no savepcx: retail keeps no
// body of it, so its definition went with the dropped Victor code, in a
// linked member or one of the seven only dropped code reached
// (docs/vc6/victor-library.md). Restoring the class needs that definition
// first (config/source/dc_only.tsv); the unit holds what retail proves: a
// source in this link slot that reached <string>.
#include <string>

#include "bitmap8.h"
