#pragma once
#include <venera/Parsing/Statement.h>
#include <venera/Parsing/Expression.h>

namespace Venera::Parsing
{
    class Write final : public Statement
    {
    private:
        Lexing::Token mOp;
        std::shared_ptr<Expression> mTarget;
        std::shared_ptr<Expression> mValue;

    public:
        const std::shared_ptr<Expression>& GetTarget() const {
            return mTarget;
        }

        std::shared_ptr<Expression>& GetTargetSlot() {
            return mTarget;
        }

        const Lexing::Token& GetOperator() const {
            return mOp;
        }

        void Dump(int indent);

        Write(Lexing::Token write, Lexing::Token op, std::shared_ptr<Expression> target, std::shared_ptr<Expression> expr) :
            Statement(std::move(write)),
            mOp(std::move(op)),
            mTarget(std::move(target)),
            mValue(std::move(expr)) {
        }
    };
}