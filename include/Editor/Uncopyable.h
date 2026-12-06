// Uncopyable.h - a base that forbids copying.
#ifndef HOMM3_UNCOPYABLE_H
#define HOMM3_UNCOPYABLE_H

class TUncopyable {
protected:
    TUncopyable() {}

private:
    TUncopyable(const TUncopyable& other);
    TUncopyable& operator=(const TUncopyable& other);
};

#endif
