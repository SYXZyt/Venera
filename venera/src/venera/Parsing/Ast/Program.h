#pragma once
#include <venera/Parsing/Statement.h>
#include <venera/Parsing/Ast/VariableDeclaration.h>
#include <vector>
#include <memory>
#include <optional>

namespace Venera::Parsing
{
    class Program final : public Statement
    {
    private:
        std::vector<std::shared_ptr<Statement>> mStatements;
        std::vector<std::shared_ptr<VariableDeclaration>> mVariables;
        std::optional<Lexing::Token> mProgramName;

    public:
        const std::vector<std::shared_ptr<Statement>>& Statements() const {
            return mStatements;
        }

        const std::optional<Lexing::Token>& ProgramName() const {
            return mProgramName;
        }

        const std::vector<std::shared_ptr<VariableDeclaration>>& Variables() const {
            return mVariables;
        }

        void Dump(int indent) override;

        Program(std::vector<std::shared_ptr<Statement>> statements, std::optional<Lexing::Token> programName, Lexing::Token token, std::vector<std::shared_ptr<VariableDeclaration>> variables) :
            Statement(std::move(token)),
            mProgramName(std::move(programName)),
            mStatements(std::move(statements)),
            mVariables(std::move(variables)) {
        }
    };
}