#ifndef HOMM3_ADVENTUREMAPWINDOW_H
#define HOMM3_ADVENTUREMAPWINDOW_H

#include "va.h"

#include "advmgr.h"

// E:\gamedcs\AdventureMapWindow.h:238
DC_ADDRESS(0x0bd0a0, 0x14)
inline void TAdventureMapWindow::set_background_animation(unsigned char enable)
{
    animate_in_background = enable;
}

class message;

#endif  /* HOMM3_ADVENTUREMAPWINDOW_H */
