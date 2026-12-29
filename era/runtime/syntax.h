#pragma once

#include "Luau/Allocator.h"
#include "Luau/Parser.h"

#include <stdexcept>
#include <string>

namespace Era {
// Parse the same strict source for data literals and rule programs.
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
};
} // namespace Era
