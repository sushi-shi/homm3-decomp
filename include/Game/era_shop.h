#ifndef HOMM3_ERA_SHOP_H
#define HOMM3_ERA_SHOP_H

class hero;

namespace Era {
// The recruitment window, AI trade calculation and final debit all call
// GetMonsterCost. Use the same price throughout one external visit.
class Recruitment {
    int m_previous;
public:
    explicit Recruitment(const hero* who);
    ~Recruitment();
    static int gold(int fullPrice);
};
}
#endif
