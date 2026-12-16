#pragma once
#include <venera/Parsing/Expression.h>

namespace Venera::Parsing
{
    class Cast final : public Expression
    {
    private:
        std::shared_ptr<Expression> mInner;
        bool mExplicit;

    public:
        const std::shared_ptr<Expression>& Inner() const {
            return mInner;
        }

        std::shared_ptr<Expression>& InnerSlot() {
            return mInner;
        }

        bool IsExplicit() const {
            return mExplicit;
        }

        void Dump(int indent) override;

        Cast(std::shared_ptr<Expression> inner, LanguageType to, bool isExplicit) :
            Expression(inner->Token()),
            mInner(std::move(inner)),
            mExplicit(isExplicit) {
            mType = std::move(to);
        }
    };
}