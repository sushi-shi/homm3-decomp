#pragma once

#include <cstdint>
#include <string>
#include <vector>

namespace Era::Rules { struct Node; }

namespace Era::Native {
// Calls and receipts share a format. Literal spans never get parsed again,
// so a town named "{gold}" cannot introduce a second substitution.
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

template<class... Args> class Message : private Pattern {
    static const std::string& value(const std::string& s) { return s; }
    static std::string value(int64_t n) { return std::to_string(n); }
public:
    using Pattern::bind;
    std::string operator()(const Args&... args) const { return render({value(args)...}); }
};

struct Messages {
#include "native_messages.inc"
    void load(const std::string& feature, const Rules::Node& data);
};
}
