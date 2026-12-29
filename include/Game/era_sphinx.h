#ifndef HOMM3_ERA_SPHINX_H
#define HOMM3_ERA_SPHINX_H
class hero;
class NewmapCell;

// Landmark rules can opt into the installed question sheet, or supply
// their own question and compare the visitor's text themselves.
namespace Era {
bool isSphinx(const NewmapCell* cell);
struct SphinxFate;
struct Visit;
struct VisitResult;
struct VisitQuestion;
int riddleCount();
void describeQuestions(Visit& e);
bool readAnswers(VisitQuestion& q, int number, unsigned& cursor);
bool askRiddle(Visit& e, const VisitResult& r);
bool awardFate(hero* who, const SphinxFate& fate);
}
#endif
