// dpnetwin.cpp - E:\gamedcs\dpnetwin.cpp
//
// Retail links a functionless object between dimensiondoorwindow and
// drawing: the <string> guard 0x491f00 (behind dimensiondoorwindow's
// 0x491ee0, ahead of drawing's masks 0x491f20) and sixteen bytes of .rdata,
// the game's DirectPlay application GUID at 0x63dc18, between
// TSkuttleBoatWindow's vtable (dimensiondoorwindow) and CDPlay's (dxplay).
// Dreamcast's roster has dpnetwin.obj in exactly that slot, and its one
// contribution is `_GUID_Heroes3` in .rdata: the source that defines the
// GUID the network code names.
#include "va.h"

#include <string>

#include "remote.h"

// remote.h declares it with C linkage, as Dreamcast's `_GUID_Heroes3` shows.
DATA(0x0063dc18) const GUID GUID_Heroes3 = {
    0x8b743aa0, 0x53b2, 0x11d2,
    { 0x80, 0x8a, 0x00, 0x60, 0x08, 0x95, 0xfb, 0x43 }
};
