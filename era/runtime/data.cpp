#include "internal.h"
#include "syntax.h"

#include <cmath>

namespace Era::Rules {
namespace {
using namespace Luau;

Node readLiteral(AstExpr* expr, int depth, unsigned& budget)
{
    require(depth < 24 && budget > 0, "content nesting or size limit");
    --budget;
    if (auto* text = expr->as<AstExprConstantString>()) {
        auto s = Text(text->value.data, text->value.size);
        // A fully qualified rule has three 64-byte path components and
        // a 32-byte export. Domain fields impose their own tighter limits.
        require(s.size() <= 227 && s.find_first_of("\0\r\n", 0, 3) == Text::npos, "invalid content string");
        return Node(std::move(s));
    }
    if (auto* b = expr->as<AstExprConstantBool>())
        return Node(Node::Boolean, b->value);
    if (auto* table = expr->as<AstExprTable>()) {
        Node node(Node::Table);
        for (auto& field : table->items) {
            auto value = readLiteral(field.value, depth + 1, budget);
            if (!field.key) {
                require(node.fields.empty(), "mixed content table");
                node.items.push_back(std::move(value));
            } else {
                auto k = readLiteral(field.key, depth + 1, budget);
                const Text& key = k.string();
                require(node.items.empty() && identifier(key), "content expects named fields");
                require(node.fields.emplace(key, std::move(value)).second, "duplicate field " + key);
            }
        }
        return node;
    }
    double factor = 1;
    if (auto* unary = expr->as<AstExprUnary>(); unary && unary->op == AstExprUnary::Op::Minus) {
        factor = -1;
        expr = unary->expr;
    }
    auto* number = expr->as<AstExprConstantNumber>();
    require(number, "declarations must consist of literals");
    const double n = factor * number->value;
    require(n >= INT_MIN && n <= INT_MAX && std::floor(n) == n, "invalid content integer");
    return Node(Node::Integer, int(n));
}
}

Node literal(const Text& source)
{
    ModuleSyntax syntax(source);
    auto body = syntax.tree.root->body;
    auto* ret = body.size == 1 ? body.data[0]->as<Luau::AstStatReturn>() : nullptr;
    require(ret && ret->list.size == 1, "expected one literal content declaration");
    unsigned budget = 32768;
    return readLiteral(ret->list.data[0], 0, budget);
}

bool identifier(const Text& name)
{
    return !name.empty() && name.size() <= 32 && name[0] >= 'a' && name[0] <= 'z' &&
           name.find_first_not_of("abcdefghijklmnopqrstuvwxyz_ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789") == Text::npos;
}

const Node& Node::get(const Text& key) const
{
    static const Node none;
    const auto it = fields.find(key);
    return it == fields.end() ? none : it->second;
}

const Node& Node::at(const Text& key) const
{
    const Node& n = get(key);
    if (n.type == Nil)
        fail("missing " + key);
    return n;
}

const Text& Node::string() const
{
    require(type == String && !text.empty(), "expected a name");
    return text;
}

int Node::integer(int low, int high) const
{
    require(type == Integer && low <= number && number <= high, "integer out of bounds");
    return number;
}

bool Node::flag() const
{
    require(type == Boolean && number == 1, "expected an explicit grant");
    return true;
}

void Node::record(std::initializer_list<std::string_view> allowed) const
{
    require(type == Table && items.empty(), "expected a record");
    for (const auto& pair : fields)
        if (std::find(allowed.begin(), allowed.end(), pair.first) == allowed.end())
            fail("unexpected field " + pair.first);
}

const std::vector<Node>& Node::list(size_t maximum, size_t minimum) const
{
    require(type == Table && fields.empty() && items.size() >= minimum && items.size() <= maximum,
            "expected a list within the declared bounds");
    return items;
}

int Session::id(const Text& kind, const Text& name) const
{
    for (const auto& [word, number] : catalog.at(kind).names)
        if (word == name && number >= 0)
            return number;
    fail("unknown " + kind + " " + name);
}

Names Session::words(const Text& kind) const
{
    Names out;
    for (const auto& [word, number] : catalog.at(kind).names) {
        if (number < 0)
            continue;
        if (size_t(number) >= out.size())
            out.resize(number + 1);
        if (out[number].empty())
            out[number] = word;
    }
    return out;
}

// FNV-1a is a deterministic version and identity tag. No reliance on the
// implementation's std::hash, the host pointer width or map insertion order.
uint64_t fingerprint(uint64_t seed, std::string_view text)
{
    for (unsigned char c : text)
        seed = (seed ^ c) * 1099511628211ULL;
    return (seed ^ 255) * 1099511628211ULL;
}
}
