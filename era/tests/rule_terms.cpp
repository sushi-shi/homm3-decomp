// Feed checked integer vectors to the production resolver for comparison
// with Python's exact rational arithmetic.
#include "../vm/rules/internal.h"
#include <iostream>

int main()
{
    using namespace Era::Rules;
    int base, low, high, size;
    while (std::cin >> base >> low >> high >> size) {
        std::vector<Term> contributions;
        for (int i = 0; i < size; ++i) {
            int op, amount;
            if (!(std::cin >> op >> amount) || unsigned(op) >= Numerics)
                return 2;
            contributions.push_back({Numeric(op), amount, "rule" + std::to_string(i)});
        }
        try {
            std::cout << resolve(base, low, high, contributions) << '\n';
        } catch (const std::exception& e) {
            std::cout << e.what() << '\n';
        }
    }
    return std::cin.eof() ? 0 : 1;
}
