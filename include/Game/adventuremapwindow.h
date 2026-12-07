#ifndef HOMM3_ADVENTUREMAPWINDOW_H
#define HOMM3_ADVENTUREMAPWINDOW_H

#include "va.h"

#include "advmgr.h"

DC_ADDRESS(0x0bd0a0, 0x14)
DC_LOC(238, 3)
inline void TAdventureMapWindow::set_background_animation(bool enable)
{
    animate_in_background = enable;
}

struct message;

#endif  /* HOMM3_ADVENTUREMAPWINDOW_H */
