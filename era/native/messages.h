#pragma once

#include <cstdint>
#include <string>
#include <tuple>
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
protected:
    void load(const Rules::Node&, const char* name, const std::vector<std::string>& signature);
    static const std::string& value(const std::string& s) { return s; }
    static std::string value(int64_t n) { return std::to_string(n); }
};

template<class... Args> class Message : private Pattern {
public:
    using Pattern::load;
    std::string operator()(const Args&... args) const { return render({value(args)...}); }
};

// Calls with several fields supply each name exactly once. Look them up by
// type so changing their word order cannot swap e.g. gold and mana.
template<class... Fields> class NamedMessage : private Pattern {
public:
    using Pattern::load;
    template<class... Args> std::string operator()(const Args&... args) const {
        static_assert(sizeof...(Args) == sizeof...(Fields), "wrong number of message fields");
        const auto supplied = std::tie(args...);
        return render({value(std::get<const Fields&>(supplied).value)...});
    }
};

#include "native_messages.inc"
}
