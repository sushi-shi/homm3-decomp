#ifndef HOMM3_ERA_PARTY_H
#define HOMM3_ERA_PARTY_H

class hero;
struct type_point;
namespace Era {
bool cardsAtTavern(hero* h);
void relations(hero* who, bool announce);
class Cards {
    hero* m_who;
    int m_stats[4];
    int m_mana;
public:
    Cards();
    void draw(hero* who, bool announce);
    void restore();
};
hero* asmodeus(hero* who, bool confirm);
int collect(hero* who, hero* proxy, bool victory, bool announce);
}
#endif
