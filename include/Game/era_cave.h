#ifndef HOMM3_ERA_CAVE_H
#define HOMM3_ERA_CAVE_H
namespace Era {
struct Turn;
struct TurnResult;
void snapshotContracts(Turn& e);
bool settleContract(const Turn& e, const TurnResult& r);
}
#endif
