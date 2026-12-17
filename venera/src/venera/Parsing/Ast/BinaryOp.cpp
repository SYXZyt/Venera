#include "BinaryOp.h"
#include <print>
#include <string>
#include <venera/Helpers.h>

bool Venera::Parsing::BinaryOp::IsComparison() const
{
    return IsOneOf(mOp.type,
        Lexing::TokenType::OP_EQ, Lexing::TokenType::OP_NEQ,
        Lexing::TokenType::OP_GRT, Lexing::TokenType::OP_GRE,
        Lexing::TokenType::OP_LSS, Lexing::TokenType::OP_LSE);
}

bool Venera::Parsing::BinaryOp::IsArithmetic() const
{
    return IsOneOf(mOp.type,
        Lexing::TokenType::OP_ADD,
        Lexing::TokenType::OP_SUB,
        Lexing::TokenType::OP_MUL,
        Lexing::TokenType::OP_DIV,
        Lexing::TokenType::OP_MOD);
}

bool Venera::Parsing::BinaryOp::IsShift() const {
    return IsOneOf(mOp.type,
        Lexing::TokenType::KW_SHL,
        Lexing::TokenType::KW_SHR);
}

bool Venera::Parsing::BinaryOp::IsBitwise() const
{
    return IsOneOf(mOp.type,
        Lexing::TokenType::KW_BAND,
        Lexing::TokenType::KW_BOR,
        Lexing::TokenType::KW_BXOR);
}

bool Venera::Parsing::BinaryOp::IsIntegerOnly() const {
    return mOp.type == Lexing::TokenType::OP_MOD || IsBitwise() || IsShift();
}

void Venera::Parsing::BinaryOp::Dump(int indent)
{
    std::println("{}<BINARY OP {}>", std::string(indent, ' '), mOp.lexeme);
    mLhs->Dump(indent + 4);
    mRhs->Dump(indent + 4);
}