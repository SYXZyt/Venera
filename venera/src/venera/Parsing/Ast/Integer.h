#pragma once
#include <venera/Parsing/Expression.h>

namespace Venera::Parsing
{
    class Integer final : public Expression
    {
    private:
        uint64 mValue;

    public:
        uint64 Value() const {
            return mValue;
        }

        void Dump(int indent) override;

        Integer(Lexing::Token token, uint64 value, LanguageType type) :
            Expression(std::move(token)),
            mValue(value) {
            mType = std::move(type);
        }
    };
}