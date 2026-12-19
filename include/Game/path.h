#ifndef HOMM3_PATH_H
#define HOMM3_PATH_H

int OppositeDirection(int direction);
// Mirror Image searches outward from the original stack without a
// facing direction.
int GetAdjacentCellIndexNoArmy(int currIndex, int direction);

#endif  /* HOMM3_PATH_H */
