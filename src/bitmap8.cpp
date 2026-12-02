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
// Bitmap816's 0x63ba14). With no retail body to compare against, the class
// is not reconstructed here (config/source/dc_only.tsv); the unit holds
// what retail proves: a source in this link slot that reached <string>.
#include <string>

#include "bitmap8.h"
