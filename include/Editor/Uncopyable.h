// The terrain painter and map line filter inherit this base in Loki.
#ifndef HOMM3_UNCOPYABLE_H
#define HOMM3_UNCOPYABLE_H

class TUncopyable {
public:
    TUncopyable() {}

private:
    TUncopyable(const TUncopyable& other);
    TUncopyable& operator=(const TUncopyable& other);
};

#endif  /* HOMM3_UNCOPYABLE_H */
