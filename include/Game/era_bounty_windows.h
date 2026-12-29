#ifndef HOMM3_ERA_BOUNTY_WINDOWS_H
#define HOMM3_ERA_BOUNTY_WINDOWS_H

class hero;

namespace Era {
struct BountyNewsResult;
struct BattleRewardResult;

// ERA Scripts 725: the leader of a new gang, the kingdom of the bandits, and the
// captured leader. A hire returns 1, gold returns 0, cancellation returns -1.
void showWanted(const hero& leader, const BountyNewsResult& words);
void showKingdom(int color, const BountyNewsResult& words);
int askCaptive(int id, bool canHire, const BattleRewardResult& words);
}
#endif
