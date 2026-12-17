#include "TokenType.h"

#define TOKEN(type) case TokenType::type: return #type

const char* Venera::Lexing::ToString(TokenType type)
{
    switch (type)
    {
        TOKEN(NONE);

        TOKEN(IDENTIFIER);

        TOKEN(L_PAREN);
        TOKEN(R_PAREN);

        TOKEN(COMMA);

        TOKEN(KW_PROGRAM);
        TOKEN(KW_DO);
        TOKEN(KW_END);
        TOKEN(KW_NAME);
        TOKEN(KW_RETURN);
        TOKEN(KW_IF);
        TOKEN(KW_ELSE);
        TOKEN(KW_CAST);
        TOKEN(KW_AS);
        TOKEN(KW_AND);
        TOKEN(KW_OR);
        TOKEN(KW_NOT);
        TOKEN(KW_BAND);
        TOKEN(KW_BOR);
        TOKEN(KW_BXOR);
        TOKEN(KW_BNOT);
        TOKEN(KW_SHL);
        TOKEN(KW_SHR);
        TOKEN(KW_WRITE);
        TOKEN(KW_INC);
        TOKEN(KW_DEC);

        TOKEN(CA_ADD);
        TOKEN(CA_SUB);
        TOKEN(CA_MUL);
        TOKEN(CA_DIV);
        TOKEN(CA_MOD);

        TOKEN(OP_ADD);
        TOKEN(OP_SUB);
        TOKEN(OP_MUL);
        TOKEN(OP_DIV);
        TOKEN(OP_MOD);

        TOKEN(OP_EQ);
        TOKEN(OP_NEQ);
        TOKEN(OP_GRT);
        TOKEN(OP_GRE);
        TOKEN(OP_LSS);
        TOKEN(OP_LSE);

        TOKEN(TY_U8);
        TOKEN(TY_U16);
        TOKEN(TY_U32);
        TOKEN(TY_U64);

        TOKEN(TY_I8);
        TOKEN(TY_I16);
        TOKEN(TY_I32);
        TOKEN(TY_I64);

        TOKEN(TY_F32);
        TOKEN(TY_F64);

        TOKEN(TY_BOOL);

        TOKEN(LIT_BASE10);
        TOKEN(LIT_BASE16);
        TOKEN(LIT_FLOATING);
        TOKEN(LIT_TRUE);
        TOKEN(LIT_FALSE);
    }

    return "UNKNOWN";
}