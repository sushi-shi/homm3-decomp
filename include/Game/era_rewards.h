#ifndef HOMM3_ERA_REWARDS_H
#define HOMM3_ERA_REWARDS_H
#include "era_choices.h"
#include "struct.h"

class hero;

namespace Era {

// Checkpoints for each participant, in the order of the rules.
// Only recovery has an original army for casualty comparisons.
enum RewardStage {
    FieldRecovery = BattleRewardStageRecovery, FieldTrophies = BattleRewardStageTrophies,
    FieldSupplies = BattleRewardStageSupplies, FieldEarnings = BattleRewardStageEarnings,
    FieldSpoils = BattleRewardStageSpoils
};
bool fieldRewards(RewardStage stage, hero* const* sides, int winner, bool human,
                  const int units[2][7] = 0, const int counts[2][7] = 0);

}
#endif
