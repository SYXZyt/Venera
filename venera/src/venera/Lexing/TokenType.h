#pragma once
#include <venera/Type.h>

namespace Venera::Lexing
{
    enum class TokenType : uint8
    {
        NONE,

        IDENTIFIER,

        L_PAREN,
        R_PAREN,

        COMMA,

        KW_PROGRAM,
        KW_DO,
        KW_END,
        KW_NAME,
        KW_RETURN,
        KW_IF,
        KW_ELSE,
        KW_CAST,
        KW_AS,
        KW_AND,
        KW_OR,
        KW_NOT,
        KW_BAND,
        KW_BOR,
        KW_BXOR,
        KW_BNOT,
        KW_SHL,
        KW_SHR,
        KW_WRITE,
        KW_INC,
        KW_DEC,

        CA_ADD,
        CA_SUB,
        CA_MUL,
        CA_DIV,
        CA_MOD,

        OP_ADD,
        OP_SUB,
        OP_MUL,
        OP_DIV,
        OP_MOD,

        OP_EQ,
        OP_NEQ,
        OP_GRT,
        OP_GRE,
        OP_LSS,
        OP_LSE,

        TY_U8,
        TY_U16,
        TY_U32,
        TY_U64,

        TY_I8,
        TY_I16,
        TY_I32,
        TY_I64,

        TY_F32,
        TY_F64,

        TY_BOOL,

        LIT_BASE10,
        LIT_BASE16,
        LIT_FLOATING,
        LIT_TRUE,
        LIT_FALSE,
    };

    extern const char* ToString(TokenType type);
}

#include <format>

template <>
struct std::formatter<Venera::Lexing::TokenType>
{
    constexpr auto parse(std::format_parse_context& ctx) {
        return ctx.begin();
    }

    auto format(Venera::Lexing::TokenType type, std::format_context& ctx) const {
        return std::format_to(ctx.out(), "{}", Venera::Lexing::ToString(type));
    }
};