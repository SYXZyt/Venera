#include "Parser.h"
#include <venera/Error.h>
#include <venera/FileTracker.h>
#include <venera/Helpers.h>
#include <format>
#include <ranges>

const Venera::Lexing::Token& Venera::Parsing::Parser::Current() const
{
    if (mCurrent < mTokens.size())
        return mTokens.at(mCurrent);

    return mTokens.back();
}

const Venera::Lexing::Token& Venera::Parsing::Parser::Last() const
{
    if (mCurrent == 0)
        return mTokens.front();

    if (mCurrent - 1ull < mTokens.size())
        return mTokens.at(mCurrent - 1ull);

    return mTokens.back();
}

void Venera::Parsing::Parser::Sync()
{
    int scope = 0;

    while (mCurrent < mTokens.size())
    {
        if (Current().type == Lexing::TokenType::KW_DO)
            ++scope;

        if (Current().type == Lexing::TokenType::KW_END)
        {
            if (scope == 0)
            {
                ++mCurrent;
                return;
            }

            --scope;
        }

        ++mCurrent;
    }
}

bool Venera::Parsing::Parser::CheckEof(std::string_view customErrorMessage) const
{
    if (mCurrent >= mTokens.size())
    {
        Error::Report(customErrorMessage.size() == 0 ? "Unexpected end of file" : customErrorMessage, mTokens.back(), ErrorCode::E2000_UNEXPECTED_EOF);
        FileTracker::AddError(OwnFile());
        return false;
    }

    return true;
}

bool Venera::Parsing::Parser::Check(std::initializer_list<Lexing::TokenType> types) const
{
    if (mCurrent >= mTokens.size())
        return false;

    for (Lexing::TokenType type : types)
        if (Current().type == type)
            return true;

    return false;
}

bool Venera::Parsing::Parser::Accept(std::initializer_list<Lexing::TokenType> types)
{
    if (!Check(types))
        return false;

    ++mCurrent;
    return true;
}

bool Venera::Parsing::Parser::Expect(std::initializer_list<Lexing::TokenType> types, std::string_view errorMessage, ErrorCode errorCode)
{
    if (Accept(types))
        return true;

    Error::Report(errorMessage.size() ? errorMessage : "Unexpected token", Current(), errorCode);
    FileTracker::AddError(OwnFile());
    Sync();

    return false;
}

bool Venera::Parsing::Parser::CheckType()
{
    switch (Current().type)
    {
        case Lexing::TokenType::TY_U8:
        case Lexing::TokenType::TY_U16:
        case Lexing::TokenType::TY_U32:
        case Lexing::TokenType::TY_U64:
        case Lexing::TokenType::TY_I8:
        case Lexing::TokenType::TY_I16:
        case Lexing::TokenType::TY_I32:
        case Lexing::TokenType::TY_I64:

        case Lexing::TokenType::TY_F32:
        case Lexing::TokenType::TY_F64:

        case Lexing::TokenType::TY_BOOL:
            return true;

        default:
            return false;
    }
}

bool Venera::Parsing::Parser::ParseFunctionSig(Lexing::Token& outName, LanguageType& outReturnType)
{
    std::optional parsedReturnType = ParseType();
    if (!parsedReturnType)
        return false;

    outReturnType = *parsedReturnType;

    if (!Expect(Lexing::TokenType::IDENTIFIER, "Expected function name", ErrorCode::E2008_EXPECTED_IDENTIFIER))
        return false;

    outName = Last();

    return true;
}

std::vector<std::shared_ptr<Venera::Parsing::Statement>> Venera::Parsing::Parser::ParseStatementsUntil(std::initializer_list<Lexing::TokenType> terminators)
{
    std::vector<std::shared_ptr<Statement>> statements;

    while (mCurrent < mTokens.size() && std::ranges::find(terminators, Current().type) == terminators.end())
    {
        std::shared_ptr stmt = ParseStatement();
        if (!stmt)
            break;

        statements.emplace_back(std::move(stmt));
    }

    return statements;
}

std::tuple<std::string, bool, bool> Venera::Parsing::Parser::SplitIntegerSuffix(const std::string& lexeme)
{
    if (lexeme.ends_with("ul") || lexeme.ends_with("lu"))
        return { lexeme.substr(0, lexeme.size() - 2), true, true };

    if (lexeme.ends_with("u"))
        return { lexeme.substr(0, lexeme.size() - 1), true, false };

    if (lexeme.ends_with("l"))
        return { lexeme.substr(0, lexeme.size() - 1), false, true };

    return { lexeme, false, false };
}

std::shared_ptr<Venera::Parsing::Integer> Venera::Parsing::Parser::ParseBaseX(size_t base)
{
    Lexing::Token token = Last();
    auto [digits, isUnsigned, isLong] = SplitIntegerSuffix(token.lexeme);

    uint64 raw;
    if (!TryParse(digits, raw, base))
    {
        Error::Report(std::format("Integer literal '{}' is out of range", token.lexeme), token, ErrorCode::E2006_LITERAL_OUT_OF_RANGE);
        FileTracker::AddError(token.file);
        Sync();

        return nullptr;
    }

    if (isUnsigned)
    {
        LanguageType type = isLong || raw > UINT32_MAX ? LanguageType::UInt64 : LanguageType::UInt32;
        return std::make_shared<Integer>(token, raw, type);
    }

    if (isLong && raw > INT64_MAX)
    {
        Error::Report(std::format("Integer literal '{}' is out of range", token.lexeme), token, ErrorCode::E2006_LITERAL_OUT_OF_RANGE);
        FileTracker::AddError(token.file);
        Sync();

        return nullptr;
    }

    return std::make_shared<Integer>(token, raw, isLong ? LanguageType::Int64 : LanguageType::Untyped);
}

std::shared_ptr<Venera::Parsing::Floating> Venera::Parsing::Parser::ParseFloating()
{
    Lexing::Token token = Last();
    bool isFloat = token.lexeme.ends_with('f');
    if (isFloat)
        token.lexeme = token.lexeme.substr(0, token.lexeme.size() - 1);

    double raw;
    if (!TryParse(token.lexeme, raw))
    {
        Error::Report(std::format("Floating point literal '{}' is out of range", token.lexeme), token, ErrorCode::E2006_LITERAL_OUT_OF_RANGE);
        FileTracker::AddError(token.file);
        Sync();

        return nullptr;
    }

    return std::make_shared<Floating>(token, raw, isFloat ? LanguageType::Float32 : LanguageType::Float64);
}

std::shared_ptr<Venera::Parsing::Expression> Venera::Parsing::Parser::ParsePrimary()
{
    if (Accept(Lexing::TokenType::LIT_BASE10))
        return ParseBaseX(10);
    else if (Accept(Lexing::TokenType::LIT_BASE16))
        return ParseBaseX(16);
    else if (Accept(Lexing::TokenType::LIT_FLOATING))
        return ParseFloating();
    else if (Accept({ Lexing::TokenType::LIT_TRUE, Lexing::TokenType::LIT_FALSE }))
    {
        bool value = Last().type == Lexing::TokenType::LIT_TRUE;
        return std::make_shared<Boolean>(Last(), value);
    }
    else if (Accept(Lexing::TokenType::IDENTIFIER))
        return std::make_shared<Identifier>(Last());

    Error::Report("Expected expression", Current(), ErrorCode::E2005_EXPECTED_EXPRESSION);
    FileTracker::AddError(Current().file);
    Sync();
    return nullptr;
}

std::shared_ptr<Venera::Parsing::Expression> Venera::Parsing::Parser::ParseFactor()
{
    if (Accept(Lexing::TokenType::L_PAREN))
    {
        std::shared_ptr expr = ParseExpression();
        if (!Expect(Lexing::TokenType::R_PAREN, "Expected ')'", ErrorCode::E2010_EXPECTED_CLOSED_PARENTHESIS))
            return nullptr;

        return expr;
    }

    return ParsePrimary();
}

std::shared_ptr<Venera::Parsing::Expression> Venera::Parsing::Parser::ParseUnary()
{
    if (Accept({ Lexing::TokenType::OP_SUB, Lexing::TokenType::KW_BNOT }))
    {
        Lexing::Token t = Last();
        std::shared_ptr expr = ParseUnary();
        if (!expr)
            return nullptr;

        return std::make_shared<UnaryOp>(t, expr);
    }
    else if (Accept(Lexing::TokenType::KW_CAST))
    {
        std::shared_ptr expr = ParseUnary();
        if (!expr)
            return nullptr;

        if (!Expect(Lexing::TokenType::KW_AS, "Expected 'AS' after cast expression", ErrorCode::E2013_EXPECTED_AS))
            return nullptr;

        std::optional type = ParseType();
        if (!type)
            return nullptr;

        return std::make_shared<Cast>(expr, *type, true);
    }

    return ParsePostfix();
}

std::shared_ptr<Venera::Parsing::Expression> Venera::Parsing::Parser::ParsePostfix()
{
    return ParseFactor();
}

std::shared_ptr<Venera::Parsing::Expression> Venera::Parsing::Parser::ParseMul()
{
    Lexing::Token t = Current();
    std::shared_ptr left = ParseUnary();

    while (Accept({ Lexing::TokenType::OP_MUL, Lexing::TokenType::OP_DIV, Lexing::TokenType::OP_MOD }))
    {
        Lexing::Token op = Last();

        std::shared_ptr right = ParseUnary();
        if (!right)
            return nullptr;

        left = std::make_shared<BinaryOp>(t, left, right, op);
    }

    return left;
}

std::shared_ptr<Venera::Parsing::Expression> Venera::Parsing::Parser::ParseAdd()
{
    Lexing::Token t = Current();
    std::shared_ptr left = ParseMul();

    while (Accept({ Lexing::TokenType::OP_ADD, Lexing::TokenType::OP_SUB }))
    {
        Lexing::Token op = Last();

        std::shared_ptr right = ParseMul();
        if (!right)
            return nullptr;

        left = std::make_shared<BinaryOp>(t, left, right, op);
    }

    return left;
}

std::shared_ptr<Venera::Parsing::Expression> Venera::Parsing::Parser::ParseComparison()
{
    Lexing::Token t = Current();
    std::shared_ptr left = ParseBitOr();

    if (Accept({ Lexing::TokenType::OP_EQ, Lexing::TokenType::OP_NEQ,
        Lexing::TokenType::OP_LSS, Lexing::TokenType::OP_LSE,
        Lexing::TokenType::OP_GRT, Lexing::TokenType::OP_GRE }))
    {
        Lexing::Token op = Last();

        std::shared_ptr right = ParseBitOr();
        if (!right)
            return nullptr;

        left = std::make_shared<BinaryOp>(t, left, right, op);

        if (Check({ Lexing::TokenType::OP_EQ, Lexing::TokenType::OP_NEQ,
        Lexing::TokenType::OP_LSS, Lexing::TokenType::OP_LSE,
        Lexing::TokenType::OP_GRT, Lexing::TokenType::OP_GRE }))
        {
            Error::Report("Comparisons cannot be chained", Current(), ErrorCode::E2012_CHAINED_COMPARISON);
            FileTracker::AddError(Current().file);
            Sync();
            return nullptr;
        }
    }

    return left;
}

std::shared_ptr<Venera::Parsing::Expression> Venera::Parsing::Parser::ParseBitOr()
{
    Lexing::Token t = Current();

    std::shared_ptr left = ParseBitXor();
    if (!left)
        return nullptr;

    while (Accept(Lexing::TokenType::KW_BOR))
    {
        Lexing::Token op = Last();

        std::shared_ptr right = ParseBitXor();
        if (!right)
            return nullptr;

        left = std::make_shared<BinaryOp>(t, left, right, op);
    }

    return left;
}

std::shared_ptr<Venera::Parsing::Expression> Venera::Parsing::Parser::ParseBitXor()
{
    Lexing::Token t = Current();

    std::shared_ptr left = ParseBitAnd();
    if (!left)
        return nullptr;

    while (Accept(Lexing::TokenType::KW_BXOR))
    {
        Lexing::Token op = Last();

        std::shared_ptr right = ParseBitAnd();
        if (!right)
            return nullptr;

        left = std::make_shared<BinaryOp>(t, left, right, op);
    }

    return left;
}

std::shared_ptr<Venera::Parsing::Expression> Venera::Parsing::Parser::ParseBitAnd()
{
    Lexing::Token t = Current();

    std::shared_ptr left = ParseShift();
    if (!left)
        return nullptr;

    while (Accept(Lexing::TokenType::KW_BAND))
    {
        Lexing::Token op = Last();

        std::shared_ptr right = ParseShift();
        if (!right)
            return nullptr;

        left = std::make_shared<BinaryOp>(t, left, right, op);
    }

    return left;
}

std::shared_ptr<Venera::Parsing::Expression> Venera::Parsing::Parser::ParseShift()
{
    Lexing::Token t = Current();

    std::shared_ptr left = ParseAdd();
    if (!left)
        return nullptr;

    while (Accept({ Lexing::TokenType::KW_SHL, Lexing::TokenType::KW_SHR }))
    {
        Lexing::Token op = Last();

        std::shared_ptr right = ParseAdd();
        if (!right)
            return nullptr;

        left = std::make_shared<BinaryOp>(t, left, right, op);
    }

    return left;
}

std::shared_ptr<Venera::Parsing::Expression> Venera::Parsing::Parser::ParseExpression()
{
    return ParseOr();
}

std::shared_ptr<Venera::Parsing::Expression> Venera::Parsing::Parser::ParseOr()
{
    Lexing::Token t = Current();
    std::shared_ptr left = ParseAnd();
    if (!left)
        return nullptr;

    while (Accept(Lexing::TokenType::KW_OR))
    {
        Lexing::Token op = Last();

        std::shared_ptr right = ParseAnd();
        if (!right)
            return nullptr;

        left = std::make_shared<LogicalOp>(t, left, right, op);
    }

    return left;
}

std::shared_ptr<Venera::Parsing::Expression> Venera::Parsing::Parser::ParseAnd()
{
    Lexing::Token t = Current();
    std::shared_ptr left = ParseNot();
    if (!left)
        return nullptr;

    while (Accept(Lexing::TokenType::KW_AND))
    {
        Lexing::Token op = Last();

        std::shared_ptr right = ParseNot();
        if (!right)
            return nullptr;

        left = std::make_shared<LogicalOp>(t, left, right, op);
    }

    return left;
}

std::shared_ptr<Venera::Parsing::Expression> Venera::Parsing::Parser::ParseNot()
{
    if (Accept(Lexing::TokenType::KW_NOT))
    {
        Lexing::Token op = Last();

        std::shared_ptr expr = ParseNot();
        if (!expr)
            return nullptr;

        return std::make_shared<UnaryOp>(op, expr);
    }

    return ParseComparison();
}

std::optional<Venera::LanguageType> Venera::Parsing::Parser::ParseType()
{
    if (!CheckType())
    {
        Error::Report("Expected type", Current(), ErrorCode::E2007_EXPECTED_TYPE);
        FileTracker::AddError(Current().file);
        Sync();
        return std::nullopt;
    }

    LanguageType type;

    if (Current().type == Lexing::TokenType::IDENTIFIER)
    {
        Error::Report("Expected type", Current(), ErrorCode::E2007_EXPECTED_TYPE);
        FileTracker::AddError(Current().file);
        Sync();
        return std::nullopt;
    }
    else
    {
        ++mCurrent;

        LanguageTypeKind kind = LanguageTypeKind::PRIMITIVE;
        type = LanguageType
        {
            .kind = kind,
            .primitiveType = Last().type,
            .ptr = 0,
        };
    }

    if (mCurrent >= mTokens.size())
        return type;

    return type;
}

std::shared_ptr<Venera::Parsing::Write> Venera::Parsing::Parser::ParseWrite()
{
    Lexing::Token t = Last();

    /// @todo Make this a qualified name once that is added
    std::shared_ptr target = ParsePrimary();
    if (!target)
        return nullptr;

    if (!std::dynamic_pointer_cast<Identifier>(target))
    {
        Error::Report("Expected variable name", target->Token(), ErrorCode::E2008_EXPECTED_IDENTIFIER);
        FileTracker::AddError(target->Token().file);
        Sync();
        return nullptr;
    }

    Lexing::Token op = Current();

    if (Accept({
        Lexing::TokenType::CA_ADD,
        Lexing::TokenType::CA_SUB,
        Lexing::TokenType::CA_MUL,
        Lexing::TokenType::CA_DIV,
        Lexing::TokenType::CA_MOD,
        Lexing::TokenType::KW_WRITE,
        }))
    {
        std::shared_ptr expr = ParseExpression();
        if (!expr)
            return nullptr;

        return std::make_shared<Write>(t, op, target, expr);
    }
    else if (Accept({ Lexing::TokenType::KW_INC, Lexing::TokenType::KW_DEC }))
    {
        return std::make_shared<Write>(t, op, target, nullptr);
    }

    Error::Report("Expected 'WRITE'", op, ErrorCode::E2016_EXPECTED_WRITE);
    FileTracker::AddError(op.file);
    Sync();
    return nullptr;
}

std::shared_ptr<Venera::Parsing::If> Venera::Parsing::Parser::ParseIf()
{
    auto TryParseBranch = [&](std::shared_ptr<IfBranch>& branch) -> bool
        {
            Lexing::Token branchToken = Current();
            std::shared_ptr cond = ParseExpression();

            if (!cond)
                return false;

            if (!Expect(Lexing::TokenType::KW_DO, "Expected 'DO'", ErrorCode::E2003_EXPECTED_BLOCK))
                return false;

            branch = std::make_shared<IfBranch>(std::move(branchToken), std::move(cond), std::move(ParseStatementsUntil({ Lexing::TokenType::KW_END, Lexing::TokenType::KW_ELSE })));
            return true;
        };

    Lexing::Token ifToken = Last();

    std::vector<std::shared_ptr<IfBranch>> branches;
    std::optional<std::vector<std::shared_ptr<Statement>>> elseBody;

    std::shared_ptr<IfBranch> first;
    if (!TryParseBranch(first))
        return nullptr;

    branches.push_back(first);

    while (Accept(Lexing::TokenType::KW_ELSE))
    {
        if (Accept(Lexing::TokenType::KW_IF))
        {
            std::shared_ptr<IfBranch> next;
            if (!TryParseBranch(next))
                return nullptr;

            branches.push_back(next);
        }
        else
        {
            if (!Expect(Lexing::TokenType::KW_DO, "Expected 'DO'", ErrorCode::E2003_EXPECTED_BLOCK))
                return nullptr;

            elseBody = ParseStatementsUntil({ Lexing::TokenType::KW_END });
            break;
        }
    }

    if (!Expect(Lexing::TokenType::KW_END, "Expected 'END'", ErrorCode::E2003_EXPECTED_BLOCK))
        return nullptr;

    return std::make_shared<If>(std::move(ifToken), std::move(branches), std::move(elseBody));
}

std::shared_ptr<Venera::Parsing::Block> Venera::Parsing::Parser::ParseBlock()
{
    if (!Expect(Lexing::TokenType::KW_DO, "Expected 'DO'", ErrorCode::E2003_EXPECTED_BLOCK))
        return nullptr;

    Lexing::Token blockBegin = Current();

    std::vector<std::shared_ptr<VariableDeclaration>> names;
    if (Check(Lexing::TokenType::KW_NAME))
    {
        std::optional name = ParseNameBlock();
        if (!name)
            return nullptr;

        names = std::move(*name);
    }

    std::vector<std::shared_ptr<Statement>> statements;
    while (mCurrent <= mTokens.size() && Current().type != Lexing::TokenType::KW_END)
    {
        std::shared_ptr stmt = ParseStatement();
        if (!stmt)
            return nullptr;

        statements.push_back(std::move(stmt));
    }

    if (!Expect(Lexing::TokenType::KW_END, "Expected 'END'", ErrorCode::E2003_EXPECTED_BLOCK))
        return nullptr;

    return std::make_shared<Block>(blockBegin, std::move(statements), names);
}

std::optional<std::vector<std::shared_ptr<Venera::Parsing::VariableDeclaration>>> Venera::Parsing::Parser::ParseNameBlock()
{
    if (!Expect(Lexing::TokenType::KW_NAME, "Expected 'NAME'", ErrorCode::E2014_EXPECTED_NAME))
        return std::nullopt;

    if (!Expect(Lexing::TokenType::KW_DO, "Expected 'DO' after 'NAME'", ErrorCode::E2002_NO_DO))
        return std::nullopt;

    std::vector<std::shared_ptr<VariableDeclaration>> vars;

    while (!Check(Lexing::TokenType::KW_END))
    {
        if (!CheckEof("Expected 'END'"))
            return std::nullopt;

        std::optional type = ParseType();
        if (!type)
            return std::nullopt;

        std::vector<Lexing::Token> identifiers;

        // Check we have atleast one
        if (!Expect(Lexing::TokenType::IDENTIFIER, "Expected variable name", ErrorCode::E2008_EXPECTED_IDENTIFIER))
            return std::nullopt;

        --mCurrent;

        while (true)
        {
            if (!Accept(Lexing::TokenType::IDENTIFIER))
                break;

            identifiers.push_back(Last());

            if (!Accept(Lexing::TokenType::COMMA))
                break;

            if (!Expect(Lexing::TokenType::IDENTIFIER, "Expected variable name after comma", ErrorCode::E2008_EXPECTED_IDENTIFIER))
                return std::nullopt;

            --mCurrent;
        }

        for (const Lexing::Token& name : identifiers)
            vars.push_back(std::make_shared<VariableDeclaration>(name, *type));
    }

    // Move past the end
    Accept(Lexing::TokenType::KW_END);

    return vars;
}

std::shared_ptr<Venera::Parsing::Statement> Venera::Parsing::Parser::ParseStatement()
{
    if (Accept(Lexing::TokenType::KW_RETURN))
    {
        Lexing::Token returnToken = Last();
        std::shared_ptr returnValue = ParseExpression();
        if (!returnValue)
            return nullptr;

        return std::make_shared<Return>(returnValue, returnToken);
    }
    else if (Check(Lexing::TokenType::KW_DO))
    {
        return ParseBlock();
    }
    else if (Accept(Lexing::TokenType::KW_IF))
    {
        return ParseIf();
    }
    else if (Check(Lexing::TokenType::KW_ELSE))
    {
        Error::Report("'ELSE' cannot appear outside of 'IF' block", Current(), ErrorCode::E2011_ELSE_OUTSIDE_OF_IF);
        FileTracker::AddError(Current().file);
        Sync();
        return nullptr;
    }
    else if (Check(Lexing::TokenType::KW_NAME))
    {
        Error::Report("'NAME' must appear at the start of a block", Current(), ErrorCode::E2015_UNEXPECTED_NAME);
        FileTracker::AddError(Current().file);
        Sync();
        return nullptr;
    }
    else if (Check(Lexing::TokenType::IDENTIFIER))
        return ParseWrite();
    else if (!CheckEof())
    {
        return nullptr;
    }
    else
    {
        Error::Report("Expected statement", Current(), ErrorCode::E2004_EXPECTED_STATEMENT);
        FileTracker::AddError(Current().file);
        Sync();
        return nullptr;
    }
}

std::shared_ptr<Venera::Parsing::FunctionDefinition> Venera::Parsing::Parser::ParseFunctionDef()
{
    Lexing::Token def = Current();
    ++mCurrent;

    Lexing::Token funcName;
    LanguageType returnType;

    if (!ParseFunctionSig(funcName, returnType))
        return nullptr;

    std::shared_ptr block = ParseBlock();
    if (!block)
        return nullptr;

    return std::make_shared<FunctionDefinition>(block, returnType, funcName, def);
}

std::shared_ptr<Venera::Parsing::Program> Venera::Parsing::Parser::Parse()
{
    if (!Expect(Lexing::TokenType::KW_PROGRAM, "Expected 'PROGRAM'", ErrorCode::E2001_NO_PROGRAM))
        return nullptr;

    std::vector<std::shared_ptr<Statement>> programCode;

    Lexing::Token program = Last();
    std::optional<Lexing::Token> name;

    if (Accept(Lexing::TokenType::IDENTIFIER))
        name = Last();

    if (!Expect(Lexing::TokenType::KW_DO, "Expected 'DO'", ErrorCode::E2002_NO_DO))
        return nullptr;

    std::vector<std::shared_ptr<VariableDeclaration>> names;
    if (Check(Lexing::TokenType::KW_NAME))
    {
        std::optional name = ParseNameBlock();
        if (!name)
            return nullptr;

        names = std::move(*name);
    }

    while (mCurrent < mTokens.size() && Current().type != Lexing::TokenType::KW_END)
    {
        if (Check(Lexing::TokenType::KW_NAME))
        {
            Error::Report("'NAME' must appear at the start of a block", Current(), ErrorCode::E2015_UNEXPECTED_NAME);
            FileTracker::AddError(Current().file);
            Sync();
            return nullptr;
        }

        std::shared_ptr declaration = ParseFunctionDef();
        if (!declaration)
            return nullptr;

        programCode.push_back(declaration);
    }

    if (!Expect(Lexing::TokenType::KW_END, "Expected 'END'", ErrorCode::E2009_EXPECTED_END))
        return nullptr;

    return std::make_shared<Program>(programCode, name, program, names);
}

Venera::Parsing::Parser::Parser(std::vector<Lexing::Token> tokens) :
    mTokens(std::move(tokens)),
    mCurrent(0) {
}