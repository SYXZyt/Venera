#include "Cast.h"
#include <print>

void Venera::Parsing::Cast::Dump(int indent)
{
    std::println("{}<CAST -> {}>", std::string(indent, ' '), mType.ToString());
    mInner->Dump(indent + 2);
}