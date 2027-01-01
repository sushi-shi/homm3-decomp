#include "../runtime/internal.h"

namespace Era::Native {
using Rules::Node;
using Rules::require;

void Pattern::bind(const Node& source, const std::vector<std::string>& signature)
{
    source.record({"fields", "pieces"});
    const auto& names = source.at("fields").list(16, 0);
    require(names.size() == signature.size(), "wrong message arguments");
    for (size_t i = 0; i < names.size(); ++i)
        require(names[i].string() == signature[i], "expected message argument " + signature[i]);

    std::set<size_t> used;
    size_t bytes = 0;
    for (const Node& piece : source.at("pieces").list(256)) {
        if (piece.type == Node::String) {
            tail += piece.text.empty() ? "\n" : piece.text;
            bytes += piece.text.empty() ? 1 : piece.text.size();
        } else {
            const size_t index = piece.integer(0, int(names.size()) - 1);
            fields.push_back({std::move(tail), index});
            tail.clear();
            used.insert(index);
            bytes += names[index].text.size() + 2;
        }
    }
    require(bytes <= 2048 && used.size() == names.size(), "oversized message or unused argument");
}

std::string Pattern::render(const std::vector<std::string>& values) const
{
    if (fields.empty() && tail.empty())
        throw std::logic_error("unbound message");
    std::string result;
    for (const auto& field : fields) {
        result += field.before;
        result += values.at(field.index);
    }
    result += tail;
    return result;
}

void Messages::read(const Node& data, unsigned depth)
{
    require(data.type == Node::Table && data.items.empty() && !data.fields.empty() && data.fields.size() <= 256,
            "expected named messages");
    for (const auto& [key, value] : data.fields) {
        if (!value.has("pieces") || value.get("pieces").type != Node::Table ||
                !value.get("pieces").fields.empty()) {
            require(depth == 0, "expected a message in " + key);
            sections[key].read(value, depth + 1);
            continue;
        }
        auto& phrase = phrases[key];
        std::vector<std::string> signature;
        for (const auto& argument : value.at("fields").list(16, 0)) {
            const auto& spec = argument.string();
            auto split = spec.find(':');
            std::string name = spec.substr(0, split);
            const bool number = split != std::string::npos;
            require(Rules::identifier(name) && (!number || spec.substr(split) == ":int") &&
                    (phrase.arguments.empty() || phrase.arguments.back().name < name),
                    "invalid message arguments for " + key);
            phrase.arguments.push_back({std::move(name), number});
            signature.push_back(spec);
        }
        phrase.pattern.bind(value, signature);
    }
}
}
