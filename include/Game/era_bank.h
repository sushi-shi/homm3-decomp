#ifndef HOMM3_ERA_BANK_H
#define HOMM3_ERA_BANK_H

class town;

namespace Era {
bool textInput(const char* title, const char* prompt, char* output, int capacity);
bool bank();
bool transfers();
bool smallLoans();
int boundedInput(const char* title, const char* prompt, int minimum, int maximum);
int numberInput(const char* title, const char* prompt, int maximum);
void bankMorning(int owner, bool announce);
bool advance(int owner, int resource, int offer, bool emergency, bool ask);
bool settle(int owner, int resource, bool ask);
bool remit(int from, int to, int resource, int amount);
bool borrow(int owner, int resource, int amount);
void office(town& site);
}

#endif
