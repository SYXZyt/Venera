#pragma once
#include <venera/Type.h>
#include <venera/Lexing/Token.h>
#include <string>

namespace Venera
{
    enum class LanguageTypeKind : uint8
    {
        INVALID,
        PRIMITIVE,
        FUNCTION,
        UNTYPED_INT, // An integer with no type suffix
    };

    struct LanguageType final
    {
        bool operator==(const LanguageType& other) const;
        bool operator!=(const LanguageType& other) const {
            return !(*this == other);
        }

        static LanguageType Runtime;
        static LanguageType Int32;
        static LanguageType Int64;
        static LanguageType UInt32;
        static LanguageType UInt64;
        static LanguageType Float32;
        static LanguageType Float64;
        static LanguageType Boolean;
        static LanguageType Untyped;

        LanguageTypeKind kind = LanguageTypeKind::INVALID;
        Lexing::TokenType primitiveType = Lexing::TokenType::NONE;
        uint8 ptr = 0;

        std::string ToString() const;

        static bool CastAllowed(const LanguageType& from, const LanguageType& to);

        bool IsUnsigned() const;
        bool IsNumeric() const;
        bool IsFloating() const;
        bool IsInteger() const;
        bool IsBoolean() const;
        bool IsUntyped() const;

        uint64 MaxValue() const;

        bool FitsUnsignedValue(uint64 value) const;
        bool FitsLiteral(uint64 m, bool negative) const;

        uint32 BitWidth() const;

        // The type both operands convert to (spec 4.4), or Runtime if either isn't numeric
        static LanguageType CommonNumericType(const LanguageType& a, const LanguageType& b);
    };
}