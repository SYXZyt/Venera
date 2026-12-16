#pragma once
#include <venera/Parsing/Expression.h>

namespace Venera::Parsing
{
    class Floating final : public Expression
    {
    private:
        double mValue;

    public:
        double Value() const {
            return mValue;
        }

        void Dump(int indent) override;

        Floating(Lexing::Token token, double value, LanguageType type) :
            Expression(std::move(token)),
            mValue(value) {
            mType = std::move(type);
        }
    };
}