#pragma once
#include <venera/Analysis/Symbol.h>
#include <venera/Lexing/Token.h>
#include <venera/LanguageType.h>

namespace Venera::Parsing
{
    class VariableDeclaration final
    {
    private:
        Lexing::Token mName;
        LanguageType mType;
        Analysis::Symbol* mSymbol; // Analyser will fill this in

    public:
        const Lexing::Token& Name() const {
            return mName;
        }

        const LanguageType& Type() const {
            return mType;
        }

        Analysis::Symbol* GetSymbol() const {
            return mSymbol;
        }

        void SetSymbol(Analysis::Symbol* symbol) {
            mSymbol = symbol;
        }

        VariableDeclaration(Lexing::Token name, LanguageType type) :
            mName(std::move(name)),
            mType(std::move(type)),
            mSymbol(nullptr) {
        }
    };
}