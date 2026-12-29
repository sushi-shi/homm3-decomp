#include "../vm/rules/internal.h"

namespace Era::Native {
using Rules::Node;
using Rules::require;

void Pattern::load(const Node& data, const char* name, const std::vector<std::string>& signature)
{
    try {
        bind(data.at(name), signature);
    } catch (const std::exception& e) {
        Rules::fail(std::string(name) + " " + e.what());
    }
}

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

void Messages::load(const std::string& feature, const Node& data)
{
#include "native_messages_link.inc"
    require(data.type == Node::Nil, "unexpected built-in messages");
}
}
