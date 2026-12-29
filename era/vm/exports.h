#pragma once

#include "Luau/Allocator.h"
#include "Luau/Parser.h"

#include <set>
#include <stdexcept>
#include <string>

namespace Era {
// The packer and VM inspect the same syntax before evaluation loses
// duplicate keys. Compile this very tree when starting the VM.
struct ModuleSyntax {
    Luau::Allocator allocator;
    Luau::AstNameTable names{allocator};
    Luau::ParseResult tree;

    explicit ModuleSyntax(const std::string& source)
        : tree(Luau::Parser::parse(source.data(), source.size(), names, allocator))
    {
        if (!tree.errors.empty()) {
            const auto& error = tree.errors.front();
            throw std::runtime_error("line " + std::to_string(error.getLocation().begin.line + 1) +
                                     ": " + error.what());
        }
        for (const auto& comment : tree.hotcomments) {
            const auto start = comment.content.find_first_not_of(" \t");
            if (start != std::string::npos && (comment.content.compare(start, 7, "nocheck") == 0 ||
                                                comment.content.compare(start, 9, "nonstrict") == 0))
                throw std::runtime_error("requires strict mode");
        }
    }

    std::set<std::string> subscriptions() const
    {
        // A return in an if, loop or do block can bypass the checked
        // literal. Returns inside function bodies belong to that function.
        struct Chunk : Luau::AstVisitor {
            bool visit(Luau::AstExpr*) override { return false; }
            bool visit(Luau::AstStatReturn*) override
            {
                throw std::runtime_error("conditional module return");
            }
        } chunk;
        const auto& statements = tree.root->body;
        for (size_t i = 0; i + 1 < statements.size; ++i)
            statements.data[i]->visit(&chunk);
        auto* last = statements.size ? statements.data[statements.size - 1]->as<Luau::AstStatReturn>() : nullptr;
        auto* table = last && last->list.size == 1 ? last->list.data[0]->as<Luau::AstExprTable>() : nullptr;
        if (!table || !table->items.size)
            throw std::runtime_error("export a literal table with onEvent = handler");
        std::set<std::string> result;
        for (const auto& item : table->items) {
            if (item.kind != Luau::AstExprTable::Item::Kind::Record)
                throw std::runtime_error("event keys must be literal names");
            const auto& key = item.key->as<Luau::AstExprConstantString>()->value;
            if (!result.emplace(key.data, key.size).second)
                throw std::runtime_error("duplicate event " + std::string(key.data, key.size));
        }
        return result;
    }
};
} // namespace Era
