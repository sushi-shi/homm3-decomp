// Read the staged file list on stdin so a full pack fits on Windows too.
#include "exports.h"

#include <fstream>
#include <iostream>
#include <iterator>
#include <utility>
#include <vector>

// The analyzer runs in a folder containing just the pack. Check the same
// paths the game will accept, including imports inside a handler or typeof.
class Imports : public Luau::AstVisitor {
    const std::set<std::string>& libraries;

    [[noreturn]] static void reject(const Luau::AstNode* node, const std::string& reason)
    {
        throw std::runtime_error("line " + std::to_string(node->location.begin.line + 1) + ": " + reason);
    }

public:
    explicit Imports(const std::set<std::string>& libraries) : libraries(libraries) {}
    bool visit(Luau::AstType*) override { return true; }
    bool visit(Luau::AstTypePack*) override { return true; }
    bool visit(Luau::AstExprCall* call) override
    {
        auto* global = call->func->as<Luau::AstExprGlobal>();
        if (!global || !(global->name == "require"))
            return true;
        auto* literal = call->args.size == 1 ? call->args.data[0]->as<Luau::AstExprConstantString>() : nullptr;
        if (!literal)
            reject(call, "require expects one literal library path");
        const std::string path(literal->value.data, literal->value.size);
        if (path.compare(0, 2, "./") || !libraries.count(path.substr(2)))
            reject(call, "require expects a packed library such as ./api");
        return false;
    }
    bool visit(Luau::AstExprGlobal* global) override
    {
        if (global->name == "require")
            reject(global, "call require directly with a literal library path");
        return true;
    }
};

int main()
{
    std::vector<std::pair<std::string, std::string>> sources;
    std::set<std::string> libraries;
    std::string role, id;
    while (std::cin >> role >> id) {
        sources.emplace_back(role, id);
        if (role == "lib")
            libraries.insert(id);
    }
    Imports imports(libraries);
    for (const auto& [kind, name] : sources) {
        try {
            std::ifstream file(name + ".luau", std::ios::binary);
            if (!file)
                throw std::runtime_error("cannot read staged source");
            const std::string source(std::istreambuf_iterator<char>{file}, std::istreambuf_iterator<char>{});
            Era::ModuleSyntax syntax(source);
            syntax.tree.root->visit(&imports);
            if (kind == "mod") {
                const auto subscriptions = syntax.subscriptions();
                std::cout << name;
                for (const auto& key : subscriptions)
                    std::cout << ' ' << key;
                std::cout << '\n';
            }
        } catch (const std::exception& error) {
            std::cerr << name << ".luau: " << error.what() << '\n';
            return 1;
        }
    }
    return std::cin.eof() ? 0 : 1;
}
