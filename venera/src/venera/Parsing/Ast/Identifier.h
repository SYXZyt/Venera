#pragma once
#include <venera/Parsing/Expression.h>
#include <venera/Analysis/Symbol.h>

namespace Venera::Parsing
{
    class Identifier final : public Expression
    {
    private:
        Analysis::Symbol* mSymbol;

    public:
        Analysis::Symbol* GetSymbol() const {
            return mSymbol;
        }

        void SetSymbol(Analysis::Symbol* symbol) {
            mSymbol = symbol;
        }

        void Dump(int indent);

        Identifier(Lexing::Token token) :
            Expression(std::move(token)),
            mSymbol(nullptr) {
        }
    };
}