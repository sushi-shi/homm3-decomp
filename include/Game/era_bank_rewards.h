#ifndef HOMM3_ERA_BANK_REWARDS_H
#define HOMM3_ERA_BANK_REWARDS_H

#include <string>
#include <vector>

class hero;
class NewmapCell;
struct type_creature_bank;
struct type_dialog_resource;
struct type_point;

namespace Era {
struct ExportRecord;

// The additional prizes belong to a particular encounter. The ordinary bank
// record already stores its artifacts. The other values follow ERA's save data.
void loadBankPrizes(int kind, int state);
void exportBankPrizes(ExportRecord& row, int kind, int state, const int* resources);
void rollBankPrizes(type_creature_bank& bank, int kind, int state, int index);
int drawnBankGrade(int index, int kind);
const char* bankPicture(const NewmapCell& cell);
void updateBankPicture(NewmapCell& cell);

// Pay the hero after combat, before CheckLevel. The player gets the eighth
// resource with the other resources, after the dialog.
class BankPrizes {
public:
    BankPrizes(hero& who, const NewmapCell& cell, const type_point& point);
    int bars() const { return m_bars; }
    void giveBars(int player) const;
    void describe(const hero& who, std::string& message, std::vector<type_dialog_resource>& pictures) const;

private:
    int m_bars, m_experience, m_points, m_luck, m_morale;
    int m_primary[4], m_learned[4], m_count;
};
}
#endif
