#include "Write.h"
#include <print>

void Venera::Parsing::Write::Dump(int indent)
{
    std::println("{}<WRITE: {}>", std::string(indent, ' '), mOp.lexeme);
    mTarget->Dump(indent + 2);

    if (mValue)
        mValue->Dump(indent + 2);
}