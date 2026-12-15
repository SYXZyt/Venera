#include "IfBranch.h"
#include <print>

void Venera::Parsing::IfBranch::Dump(int indent)
{
    std::println("{}<IF BRANCH>", std::string(indent, ' '));

    for (const auto& stmt : mStatements)
        stmt->Dump(indent + 2);
}