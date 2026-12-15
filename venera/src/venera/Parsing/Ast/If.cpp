#include "If.h"
#include <print>

void Venera::Parsing::If::Dump(int indent)
{
    std::println("{}<IF>", std::string(indent, ' '));

    for (const auto& branch : mBranches)
        branch->Dump(indent + 2);

    if (mElseBranch)
    {
        std::println("{}<ELSE>", std::string(indent + 2, ' '));

        for (const auto& stmt : *mElseBranch)
            stmt->Dump(indent + 4);
    }
}