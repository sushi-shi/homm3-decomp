#pragma once

#include <map>
#include <string>
#include <vector>

namespace Era::Rules { struct Node; }

namespace Era::Native {
// Calls and receipts share a format. A value never gets parsed as template
// text, even when a town or player name contains braces.
class Pattern {
    struct Field {
        std::string before;
        size_t index;
    };
    std::vector<Field> fields;
    std::string tail;
public:
    void bind(const Rules::Node&, const std::vector<std::string>& signature);
    std::string render(const std::vector<std::string>& values) const;
};

struct Phrase {
    struct Parameter { std::string name; bool number; };
    std::vector<Parameter> arguments;
    Pattern pattern;
};

struct Messages {
    std::map<std::string, Messages, std::less<>> sections;
    std::map<std::string, Phrase, std::less<>> phrases;
    void read(const Rules::Node& data, unsigned depth = 0);
};
}
