// DirectPlay advertises and filters sessions with this application ID.
//
// Dreamcast's dpnetwin.obj defines only _GUID_Heroes3. In Complete the
// guard at 0x491f00 and the GUID between the dimensiondoorwindow and
// dxplay vtables identify the same unit.
#include "va.h"

#include "remote.h"

DATA(0x0063dc18) const GUID GUID_Heroes3 = {
    0x8b743aa0, 0x53b2, 0x11d2,
    { 0x80, 0x8a, 0x00, 0x60, 0x08, 0x95, 0xfb, 0x43 }
};
