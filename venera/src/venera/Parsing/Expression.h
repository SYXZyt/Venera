#pragma once
#include <venera/Lexing/Token.h>
#include <venera/LanguageType.h>

namespace Venera::Parsing
{
    class Expression
    {
    protected:
        Lexing::Token mToken;
        LanguageType mType;

    public:
        const Lexing::Token Token() const {
            return mToken;
        }

        const LanguageType& GetType() const {
            return mType;
        }

        void SetType(LanguageType type) {
            mType = std::move(type);
        }

        virtual void Dump(int indent) = 0;

        Expression(Lexing::Token token) :
            mToken(std::move(token)) {
        }

        virtual ~Expression() = default;
    };
}