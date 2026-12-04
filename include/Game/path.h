#ifndef HOMM3_PATH_H
#define HOMM3_PATH_H

int OppositeDirection(int direction);
// 0x523e80, claimed in src/Game/path.cpp. spells.obj's MirrorImage walks outward from the source stack through
// it, one direction at a time, looking for a free hex to clone into.
int GetAdjacentCellIndexNoArmy(int currIndex, int direction);

#endif  /* HOMM3_PATH_H */
