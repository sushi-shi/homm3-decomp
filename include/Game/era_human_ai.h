#ifndef HOMM3_ERA_HUMAN_AI_H
#define HOMM3_ERA_HUMAN_AI_H
class hero;
namespace Era {
struct HeroLevel;
void describeRival(const hero& h,HeroLevel& e);
// HE:A2, HE:A- and HE:A of WoG.
int artifactCopies(const hero* who,int id,bool worn);
void stowWornArtifacts(hero* who,int id,int keep=0);
void preferArtifact(hero* who,int id,int previous);
void stowArtifact(hero* who,int id);
}
#endif
