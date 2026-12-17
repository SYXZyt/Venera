#include "Identifier.h"
#include <print>

void Venera::Parsing::Identifier::Dump(int indent) {
    std::println("{}<IDENTIFIER: {}>", std::string(indent, ' '), mToken.lexeme);
}