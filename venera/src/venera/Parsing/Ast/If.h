#pragma once
#include <venera/Parsing/Statement.h>
#include <venera/Parsing/Ast/IfBranch.h>
#include <vector>
#include <memory>
#include <optional>

namespace Venera::Parsing
{
    class If final : public Statement
    {
    private:
        std::vector<std::shared_ptr<IfBranch>> mBranches;
        std::optional<std::vector<std::shared_ptr<Statement>>> mElseBranch;

    public:
        const std::vector<std::shared_ptr<IfBranch>>& Branches() const {
            return mBranches;
        }

        const std::optional<std::vector<std::shared_ptr<Statement>>>& ElseBranch() const {
            return mElseBranch;
        }

        void Dump(int indent) override;

        If(Lexing::Token token, std::vector<std::shared_ptr<IfBranch>> branches, std::optional<std::vector<std::shared_ptr<Statement>>> elseBody) :
            Statement(std::move(token)),
            mBranches(std::move(branches)),
            mElseBranch(std::move(elseBody)) {
        }
    };
}