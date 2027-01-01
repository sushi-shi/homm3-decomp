#ifndef HOMM3_ERA_SALE_H
#define HOMM3_ERA_SALE_H

namespace Era {
// During a sale all creatures cost a part of their gold. The full prices are
// kept, so that nothing is lost by rounding when it ends.
void setSale(int divisor);
void endSale();
// The gold a creature costs on an ordinary day, and a new such price.
int regularPrice(int unit);
void changePrice(int unit, int full);
}
#endif
