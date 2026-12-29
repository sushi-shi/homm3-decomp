#ifndef HOMM3_ERA_OPTIONS_H
#define HOMM3_ERA_OPTIONS_H
class town;
class hero;
class NewmapCell;
struct TownExtra;
struct type_point;

namespace Era {
bool generatedMap();
void configureOptions();
void resetOptions();
void applyArtifactRules();
void applyRestrictions(bool loading);
bool guildBan(int spell);
void restrictSources();
bool chooseNeutralTown(TownExtra& data);
void construction(town& city,int building);
bool purchase(town& city,bool ask);
bool heroBar(hero* who,bool movement);
bool skillOrder(hero* who,bool shift,bool ctrl,bool ask);
void editSign(NewmapCell* cell,const type_point& p,int owner,bool ask);
bool readSign(NewmapCell* cell,const type_point& p,int owner);
enum Notice { SorceryNotice, CardsNotice, CombatNotice, LoanNotice };
bool showMessage(int owner,Notice topic);
bool messageSettings(int owner);
class QuickChoice {
    int m_mode;
public:
    QuickChoice(bool human);
    ~QuickChoice();
};
}
#endif
