#include "LanguageType.h"
#include <sstream>
#include <venera/Helpers.h>

bool Venera::LanguageType::operator==(const LanguageType& other) const
{
    return
        kind == other.kind &&
        primitiveType == other.primitiveType &&
        ptr == other.ptr;
}

using Venera::Lexing::TokenType;
using Venera::LanguageTypeKind;

Venera::LanguageType Venera::LanguageType::Runtime = { .kind = LanguageTypeKind::INVALID };
Venera::LanguageType Venera::LanguageType::Int32 = { .kind = LanguageTypeKind::PRIMITIVE, .primitiveType = TokenType::TY_I32 };
Venera::LanguageType Venera::LanguageType::Int64 = { .kind = LanguageTypeKind::PRIMITIVE, .primitiveType = TokenType::TY_I64 };
Venera::LanguageType Venera::LanguageType::UInt32 = { .kind = LanguageTypeKind::PRIMITIVE, .primitiveType = TokenType::TY_U32 };
Venera::LanguageType Venera::LanguageType::UInt64 = { .kind = LanguageTypeKind::PRIMITIVE, .primitiveType = TokenType::TY_U64 };
Venera::LanguageType Venera::LanguageType::Float32 = { .kind = LanguageTypeKind::PRIMITIVE, .primitiveType = TokenType::TY_F32 };
Venera::LanguageType Venera::LanguageType::Float64 = { .kind = LanguageTypeKind::PRIMITIVE, .primitiveType = TokenType::TY_F64 };
Venera::LanguageType Venera::LanguageType::Boolean = { .kind = LanguageTypeKind::PRIMITIVE, .primitiveType = TokenType::TY_BOOL };
Venera::LanguageType Venera::LanguageType::Untyped = { .kind = LanguageTypeKind::UNTYPED_INT };

std::string Venera::LanguageType::ToString() const
{
    std::stringstream ss;

    switch (kind)
    {
        case LanguageTypeKind::PRIMITIVE:
        {
            switch (primitiveType)
            {
                case TokenType::TY_U8:
                    ss << "U8";
                    break;
                case TokenType::TY_U16:
                    ss << "U16";
                    break;
                case TokenType::TY_U32:
                    ss << "U32";
                    break;
                case TokenType::TY_U64:
                    ss << "U64";
                    break;
                case TokenType::TY_I8:
                    ss << "I8";
                    break;
                case TokenType::TY_I16:
                    ss << "I16";
                    break;
                case TokenType::TY_I32:
                    ss << "I32";
                    break;
                case TokenType::TY_I64:
                    ss << "I64";
                    break;
                case TokenType::TY_F32:
                    ss << "F32";
                    break;
                case TokenType::TY_F64:
                    ss << "F64";
                    break;
                case TokenType::TY_BOOL:
                    ss << "BOOL";
                    break;
                default:
                    ss << "UNKNOWN";
                    break;
            }

            break;
        }

        case LanguageTypeKind::FUNCTION:
            ss << "<function>";
            break;

        case LanguageTypeKind::UNTYPED_INT:
            ss << "<untyped int>";
            break;

        case LanguageTypeKind::INVALID:
        default:
            ss << "<unresolved type>";
            break;
    }

    int p = ptr;
    while (p > 0)
    {
        ss << "PTR";

        if (p > 1)
            ss << ' ';

        --p;
    }

    return ss.str();
}

bool Venera::LanguageType::IsUnsigned() const
{
    if (kind == LanguageTypeKind::PRIMITIVE)
        return IsOneOf(primitiveType, Lexing::TokenType::TY_U8, Lexing::TokenType::TY_U16, Lexing::TokenType::TY_U32, Lexing::TokenType::TY_U64);

    return false;
}

bool Venera::LanguageType::IsNumeric() const
{
    if (kind != LanguageTypeKind::PRIMITIVE)
        return false;

    return IsOneOf(primitiveType,
        TokenType::TY_U8, TokenType::TY_U16, TokenType::TY_U32, TokenType::TY_U64,
        TokenType::TY_I8, TokenType::TY_I16, TokenType::TY_I32, TokenType::TY_I64,
        TokenType::TY_F32, TokenType::TY_F64);
}

bool Venera::LanguageType::IsFloating() const
{
    if (kind != LanguageTypeKind::PRIMITIVE)
        return false;

    return IsOneOf(primitiveType, TokenType::TY_F32, TokenType::TY_F64);
}

bool Venera::LanguageType::CanCoerce(const LanguageType& a, const LanguageType& b)
{
    return a.IsNumeric() && b.IsNumeric();
}

bool Venera::LanguageType::FitsUnsignedValue(uint64 value) const
{
    if (kind != LanguageTypeKind::PRIMITIVE)
        return false;

    switch (primitiveType)
    {
        case TokenType::TY_U8: return value <= UINT8_MAX;
        case TokenType::TY_U16: return value <= UINT16_MAX;
        case TokenType::TY_U32: return value <= UINT32_MAX;
        case TokenType::TY_U64: return true;

        case TokenType::TY_I8: return value <= INT8_MAX;
        case TokenType::TY_I16: return value <= INT16_MAX;
        case TokenType::TY_I32: return value <= INT32_MAX;
        case TokenType::TY_I64: return value <= INT64_MAX;

        default: return false;
    }
}

Venera::LanguageType Venera::LanguageType::CommonNumericType(const LanguageType& a, const LanguageType& b)
{
    if (!a.IsNumeric() || !b.IsNumeric() || a != b)
        return LanguageType::Runtime;

    // In the future we'll have to handle numeric coercion
    return a;
}