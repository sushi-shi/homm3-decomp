#ifndef HOMM3_ERA_REWARDS_H
#define HOMM3_ERA_REWARDS_H
#include "era_choices.h"
#include "struct.h"

class hero;
class town;

namespace Era {
class FieldTraining;
struct BattleEncounter;

// Checkpoints for each participant, in the order of the rules.
// Only recovery has an original army for casualty comparisons.
enum RewardStage {
    FieldRecovery = BattleRewardStageRecovery, FieldTrophies = BattleRewardStageTrophies,
    FieldSupplies = BattleRewardStageSupplies, FieldEarnings = BattleRewardStageEarnings,
    FieldDefeat = BattleRewardStageDefeat, FieldAdventure = BattleRewardStageAdventure,
    FieldSpoils = BattleRewardStageSpoils
};
bool fieldRewards(RewardStage stage, hero* const* sides, int winner, bool human,
                  const int units[2][7] = 0, const int counts[2][7] = 0,
                  const BattleEncounter* encounter = 0, bool simulated = false);

// One snapshot per encounter, outside the rematch loop. The fate of one
// battle never supplies the defender, walls or equipment for another.
class BattleRewards {
    int m_id[2], m_owner[2], m_equipped[2];
    bool m_town, m_fortified;

public:
    BattleRewards(const hero* left, const hero* right, const town* city);
    void borrowedAttacker() { m_id[0] = -1; }
    void complete(int side, bool simulated, bool finishHeroes, bool retreated,
                  bool surrendered, FieldTraining* training);
};
}
#endif
