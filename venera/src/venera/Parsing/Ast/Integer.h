#pragma once
#include <venera/Parsing/Expression.h>

namespace Venera::Parsing
{
    class Integer final : public Expression
    {
    private:
        int64 mValue;

    public:
        int64 Value() const {
            return mValue;
        }

        void Dump(int indent) override;

        Integer(Lexing::Token token, int64 value, LanguageType type) :
            Expression(std::move(token)),
            mValue(value) {
            mType = std::move(type);
        }
    };
}