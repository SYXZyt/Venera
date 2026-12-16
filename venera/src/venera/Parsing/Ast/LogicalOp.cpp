#include "LogicalOp.h"
#include <print>
#include <string>
#include <venera/Helpers.h>

void Venera::Parsing::LogicalOp::Dump(int indent)
{
    std::println("{}<LOGICAL OP {}>", std::string(indent, ' '), mOp.lexeme);
    mLhs->Dump(indent + 4);
    mRhs->Dump(indent + 4);
}