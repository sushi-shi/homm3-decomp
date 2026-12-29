#ifndef HOMM3_ERA_BANK_H
#define HOMM3_ERA_BANK_H

class town;

namespace Era {
bool textInput(const char* title, const char* prompt, char* output, int capacity);
bool bank();
struct LoanBook;
struct LoanBookResult;
bool loanBook(const town& site, LoanBook& book, LoanBookResult& offers);
bool transfers();
bool smallLoans();
int boundedInput(const char* title, const char* prompt, int minimum, int maximum);
int numberInput(const char* title, const char* prompt, int maximum);
void bankMorning(int owner, bool announce);
// The picture of the gold above the income.
bool overBank(int x, int y);
void office(town& site);
bool financeProject(town& site, int building);
void openBank(town& site);
}

#endif
