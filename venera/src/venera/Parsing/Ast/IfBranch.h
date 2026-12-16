#pragma once
#include <venera/Parsing/Statement.h>
#include <venera/Parsing/Expression.h>
#include <vector>
#include <memory>
#include <optional>

namespace Venera::Parsing
{
    class IfBranch final : public Statement
    {
    private:
        std::vector<std::shared_ptr<Statement>> mStatements;
        std::shared_ptr<Expression> mCondition;

    public:
        const std::shared_ptr<Expression>& Condition() const {
            return mCondition;
        }

        std::shared_ptr<Expression>& ConditionSlot() {
            return mCondition;
        }

        const std::vector<std::shared_ptr<Statement>>& Body() const {
            return mStatements;
        }

        void Dump(int indent) override;

        IfBranch(Lexing::Token token, std::shared_ptr<Expression> condition, std::vector<std::shared_ptr<Statement>> statements) :
            Statement(std::move(token)),
            mCondition(std::move(condition)),
            mStatements(std::move(statements)) {
        }
    };
}