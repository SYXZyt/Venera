#pragma once
#include <venera/Parsing/Statement.h>
#include <venera/Parsing/Ast/VariableDeclaration.h>
#include <vector>
#include <memory>
#include <optional>

namespace Venera::Parsing
{
    class Block final : public Statement
    {
    private:
        std::vector<std::shared_ptr<Statement>> mStatements;
        std::vector<std::shared_ptr<VariableDeclaration>> mVariables;

    public:
        const std::vector<std::shared_ptr<Statement>>& Statements() const {
            return mStatements;
        }

        const std::vector<std::shared_ptr<VariableDeclaration>>& Variables() const {
            return mVariables;
        }

        void Dump(int indent) override;

        Block(Lexing::Token token, std::vector<std::shared_ptr<Statement>> statements, std::vector<std::shared_ptr<VariableDeclaration>> variables) :
            Statement(std::move(token)),
            mStatements(std::move(statements)),
            mVariables(std::move(variables)) {
        }
    };
}