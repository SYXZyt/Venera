#include "Analyser.h"
#include <venera/Error.h>
#include <venera/FileTracker.h>
#include <format>

template<typename T>
T* As(const std::shared_ptr<Venera::Parsing::Expression>& e) {
    return dynamic_cast<T*>(e.get());
}

void Venera::Analysis::Analyser::ReportNotBool(const Lexing::Token& op, const Parsing::Expression& operand, const LanguageType& type)
{
    std::string name = type.kind == LanguageTypeKind::UNTYPED_INT ? "an integer" : type.ToString();
    Error::Report(std::format("Operand of '{}' must be a BOOL but got '{}'", op.lexeme, name), operand.Token(), ErrorCode::E3014_LOGICAL_NOT_BOOL);
    FileTracker::AddError(operand.Token().file);
}

bool Venera::Analysis::Analyser::Coerce(std::shared_ptr<Parsing::Expression>& slot, const LanguageType& target)
{
    // Copy this as we may be overwriting the slot
    LanguageType from = slot->GetType();

    if (from.kind == LanguageTypeKind::UNTYPED_INT)
    {
        if (!target.IsNumeric())
            return false;

        Finalise(slot, target);
        from = slot->GetType();

        if (from.kind != LanguageTypeKind::UNTYPED_INT && from != target)
            slot = std::make_shared<Parsing::Cast>(slot, target, false);

        return true;
    }

    if (from == target)
        return true;

    if (!from.IsNumeric() || !target.IsNumeric())
        return false;

    if (IsNarrowing(from, target))
    {
        Error::Report(std::format("Implicit narrowing conversion from {} to {}", from.ToString(), target.ToString()), slot->Token(), ErrorCode::W3000_IMPLICIT_NARROWING);
        FileTracker::AddWarning(slot->Token().file);
    }
    else if (!from.IsFloating() && !from.IsUnsigned() && target.IsUnsigned())
    {
        Error::Report(std::format("Implicit conversion from signed {} to unsigned {}", from.ToString(), target.ToString()), slot->Token(), ErrorCode::W3001_SIGN_CHANGE);
        FileTracker::AddWarning(slot->Token().file);
    }

    slot = std::make_shared<Parsing::Cast>(slot, target, false);
    return true;
}

bool Venera::Analysis::Analyser::IsNarrowing(const LanguageType& from, const LanguageType& to)
{
    // float -> int is always narrowing
    if (from.IsFloating() && !to.IsFloating())
        return true;

    // double to float is narrowing
    if (from.IsFloating() && to.IsFloating())
        return to.BitWidth() < from.BitWidth();

    // int -> float: exact up to 16 bit for float and 32 bit for double
    if (to.IsFloating())
        return from.BitWidth() > (to.BitWidth() == 32 ? 16u : 32u);

    // int -> smaller int always
    return to.BitWidth() < from.BitWidth();
}

Venera::LanguageType Venera::Analysis::Analyser::ContextFor(const LanguageType& other, const Parsing::Expression& untyped)
{
    if (other.IsNumeric())
        return other;

    return DefaultIntegerType(untyped);
}

Venera::LanguageType Venera::Analysis::Analyser::DefaultIntegerType(const Parsing::Expression& e) const {
    return FitsI32(e) ? LanguageType::Int32 : LanguageType::Int64;
}

bool Venera::Analysis::Analyser::FitsI32(const Parsing::Expression& e, bool negative) const
{
    if (auto* lit = dynamic_cast<const Parsing::Integer*>(&e))
        return negative ? lit->Value() <= 2147483648ull : lit->Value() <= 2147483647ull;
    else if (auto* un = dynamic_cast<const Parsing::UnaryOp*>(&e))
        return FitsI32(*un->GetExpression(), !negative);
    else if (auto* bin = dynamic_cast<const Parsing::BinaryOp*>(&e))
        return FitsI32(*bin->Left()) && FitsI32(*bin->Right());

    return true;
}

Venera::LanguageType Venera::Analysis::Analyser::CheckShift(Parsing::BinaryOp& shift)
{
    LanguageType lt = CheckExpression(shift.LeftSlot());
    LanguageType rt = CheckExpression(shift.RightSlot());
    if (lt == LanguageType::Runtime || rt == LanguageType::Runtime)
        return LanguageType::Runtime;

    if (lt == LanguageType::Boolean || rt == LanguageType::Boolean)
    {
        Error::Report("Cannot bit shift 'BOOL' types", shift.Operator(), ErrorCode::E3008_OPERATOR_ON_BOOL);
        FileTracker::AddError(shift.Operator().file);
        return LanguageType::Runtime;
    }

    if (lt.IsFloating() || rt.IsFloating())
    {
        Error::Report("Cannot bit shift floating point types", shift.Operator(), ErrorCode::E3015_INTEGER_OPERATOR_ON_FLOAT);
        FileTracker::AddError(shift.Operator().file);
        return LanguageType::Runtime;
    }

    if (!(lt.IsInteger() || lt.IsUntyped()) || !(rt.IsInteger() || rt.IsUntyped()))
    {
        Error::Report(std::format("Cannot bit shift with types '{}' and '{}'", lt.ToString(), rt.ToString()), shift.Operator(), ErrorCode::E3012_OPERATOR_TYPE_MISMATCH);
        FileTracker::AddError(shift.Operator().file);
        return LanguageType::Runtime;
    }

    if (rt.IsUntyped())
        Finalise(shift.RightSlot(), DefaultIntegerType(*shift.Right()));

    return lt;
}

Venera::LanguageType Venera::Analysis::Analyser::CheckCast(Parsing::Cast& cast)
{
    const LanguageType target = cast.GetType();

    // Implicit casts come from Coerce and were already check upon creation
    if (!cast.IsExplicit())
        return target;

    LanguageType t = CheckExpression(cast.InnerSlot(), &target);
    if (t == LanguageType::Runtime)
        return LanguageType::Runtime;

    if (t.kind == LanguageTypeKind::UNTYPED_INT)
    {
        Finalise(cast.InnerSlot(), DefaultIntegerType(*cast.Inner()));
        t = cast.Inner()->GetType();
    }

    if (!LanguageType::CastAllowed(t, target))
    {
        Error::Report(std::format("Cannot cast {} to {}", t.ToString(), target.ToString()), cast.Token(), ErrorCode::E3013_CANNOT_CAST);
        FileTracker::AddError(cast.Token().file);
        return LanguageType::Runtime;
    }

    return target;
}

Venera::LanguageType Venera::Analysis::Analyser::CheckLogical(Parsing::LogicalOp& logical)
{
    LanguageType lt = CheckExpression(logical.LeftSlot());
    LanguageType rt = CheckExpression(logical.RightSlot());

    if (lt == LanguageType::Runtime || rt == LanguageType::Runtime)
        return LanguageType::Runtime;

    bool ok = true;
    if (lt != LanguageType::Boolean)
    {
        ReportNotBool(logical.Operator(), *logical.Left(), lt);
        ok = false;
    }

    if (rt != LanguageType::Boolean)
    {
        ReportNotBool(logical.Operator(), *logical.Right(), rt);
        ok = false;
    }

    return ok ? LanguageType::Boolean : LanguageType::Runtime;
}

Venera::LanguageType Venera::Analysis::Analyser::CheckBinary(Parsing::BinaryOp& binary)
{
    if (binary.IsShift())
        return CheckShift(binary);

    LanguageType lt = CheckExpression(binary.LeftSlot());
    LanguageType rt = CheckExpression(binary.RightSlot());

    if (lt == LanguageType::Runtime || rt == LanguageType::Runtime)
        return LanguageType::Runtime;

    // An untyped side takes the other sides type
    if (lt.kind == LanguageTypeKind::UNTYPED_INT && rt.kind != LanguageTypeKind::UNTYPED_INT)
    {
        Coerce(binary.LeftSlot(), ContextFor(rt, *binary.Left()));
        lt = binary.Left()->GetType();
    }
    if (rt.kind == LanguageTypeKind::UNTYPED_INT && lt.kind != LanguageTypeKind::UNTYPED_INT)
    {
        Coerce(binary.RightSlot(), ContextFor(lt, *binary.Right()));
        rt = binary.Right()->GetType();
    }

    if (lt.kind == LanguageTypeKind::UNTYPED_INT && rt.kind == LanguageTypeKind::UNTYPED_INT)
    {
        if (!binary.IsComparison())
            return LanguageType::Untyped;

        LanguageType type = DefaultIntegerType(binary);
        Finalise(binary.LeftSlot(), type);
        Finalise(binary.RightSlot(), type);
        return LanguageType::Boolean;
    }

    if (binary.IsArithmetic() || binary.IsBitwise())
    {
        if (!lt.IsNumeric() || !rt.IsNumeric())
        {
            // If both are bools then we have a specific error
            if (lt == LanguageType::Boolean || rt == LanguageType::Boolean)
            {
                Error::Report("Cannot perform arithmetic on 'BOOL' type", binary.Operator(), ErrorCode::E3008_OPERATOR_ON_BOOL);
                FileTracker::AddError(binary.Operator().file);
                return LanguageType::Runtime;
            }
            else
            {
                Error::Report(std::format("Cannot perform arithmetic on types '{}' and '{}'", lt.ToString(), rt.ToString()), binary.Operator(), ErrorCode::E3012_OPERATOR_TYPE_MISMATCH);
                FileTracker::AddError(binary.Operator().file);
                return LanguageType::Runtime;
            }
        }

        LanguageType common = LanguageType::CommonNumericType(lt, rt);
        if (common == LanguageType::Runtime)
            return LanguageType::Runtime;

        bool integerOnly = binary.Operator().type == Lexing::TokenType::OP_MOD || binary.IsBitwise();
        if (common.IsFloating() && integerOnly)
        {
            Error::Report(std::format("Operator '{}' needs integer operands but got '{}'", binary.Operator().lexeme, common.ToString()), binary.Operator(), ErrorCode::E3015_INTEGER_OPERATOR_ON_FLOAT);
            FileTracker::AddError(binary.Operator().file);
            return LanguageType::Runtime;
        }

        Coerce(binary.LeftSlot(), common);
        Coerce(binary.RightSlot(), common);
        return common;
    }

    if (binary.IsComparison())
    {
        if (lt == LanguageType::Boolean && rt == LanguageType::Boolean)
        {
            if (binary.Operator().type != Lexing::TokenType::OP_EQ && binary.Operator().type != Lexing::TokenType::OP_NEQ)
            {
                Error::Report("Can only use '==' and '!=' on 'BOOL' operands", binary.Operator(), ErrorCode::E3008_OPERATOR_ON_BOOL);
                FileTracker::AddError(binary.Operator().file);
                return LanguageType::Runtime;
            }

            return LanguageType::Boolean;
        }

        if (lt.IsNumeric() && rt.IsNumeric())
        {
            LanguageType common = LanguageType::CommonNumericType(lt, rt);
            if (common == LanguageType::Runtime)
                return LanguageType::Runtime;

            Coerce(binary.LeftSlot(), common);
            Coerce(binary.RightSlot(), common);

            return LanguageType::Boolean;
        }

        Error::Report(std::format("Cannot compare types {} and {}", lt.ToString(), rt.ToString()), binary.Operator(), ErrorCode::E3009_CANNOT_COMPARE);
        FileTracker::AddError(binary.Operator().file);
        return LanguageType::Runtime;
    }

    Error::Report("Unhandled binary operation", binary.Token(), ErrorCode::E0003_INTERNAL_COMPILER_ERROR);
    FileTracker::AddError(binary.Token().file);

    return LanguageType::Runtime;
}

Venera::LanguageType Venera::Analysis::Analyser::CheckExpression(std::shared_ptr<Parsing::Expression>& slot, const LanguageType* expected)
{
    LanguageType type;
    if (Parsing::Integer* integer = As<Parsing::Integer>(slot))
    {
        type = integer->GetType();
    }
    else if (Parsing::UnaryOp* unary = As<Parsing::UnaryOp>(slot))
    {
        LanguageType t = CheckExpression(unary->GetSlot());
        if (t == LanguageType::Runtime)
            return LanguageType::Runtime;

        switch (unary->Token().type)
        {
            case Lexing::TokenType::KW_NOT:
            {
                if (t != LanguageType::Boolean)
                {
                    ReportNotBool(unary->Token(), *unary->GetExpression(), t);
                    return LanguageType::Runtime;
                }

                type = LanguageType::Boolean;
                break;
            }
            case Lexing::TokenType::KW_BNOT:
            {
                if (t == LanguageType::Boolean)
                {
                    Error::Report("Cannot perform operator 'BNOT' on 'BOOL'", unary->Token(), ErrorCode::E3007_INVALID_UNARY);
                    FileTracker::AddError(unary->Token().file);
                    return LanguageType::Runtime;
                }

                if (t.IsFloating())
                {
                    Error::Report(std::format("Cannot perform operator 'BNOT' on '{}'", t.ToString()), unary->Token(), ErrorCode::E3015_INTEGER_OPERATOR_ON_FLOAT);
                    FileTracker::AddError(unary->Token().file);
                    return LanguageType::Runtime;
                }

                type = t;
                break;
            }
            default:
            {
                if (t.kind == LanguageTypeKind::UNTYPED_INT)
                    type.kind = LanguageTypeKind::UNTYPED_INT;
                else if (t.IsNumeric())
                    type = t;
                else
                {
                    if (t == LanguageType::Boolean)
                    {
                        Error::Report(std::format("Cannot perform operator '{}' on BOOL", unary->Token()), slot->Token(), ErrorCode::E3007_INVALID_UNARY);
                        FileTracker::AddError(unary->Token().file);
                        return LanguageType::Runtime;
                    }
                }

                break;
            }
        }
    }
    else if (Parsing::BinaryOp* binop = As<Parsing::BinaryOp>(slot))
    {
        type = CheckBinary(*binop);
    }
    else if (Parsing::LogicalOp* logical = As<Parsing::LogicalOp>(slot))
    {
        type = CheckLogical(*logical);
    }
    else if (Parsing::Cast* cast = As<Parsing::Cast>(slot))
    {
        type = CheckCast(*cast);
    }
    else
    {
        return slot->GetType();
    }

    slot->SetType(type);

    if (expected && expected->IsNumeric() && type.kind == LanguageTypeKind::UNTYPED_INT)
        Coerce(slot, *expected);

    return slot->GetType();
}

void Venera::Analysis::Analyser::Finalise(std::shared_ptr<Parsing::Expression>& slot, const LanguageType& target)
{
    if (slot->GetType().kind != LanguageTypeKind::UNTYPED_INT)
        return;

    if (auto lit = As<Parsing::Integer>(slot))
    {
        if (target.IsFloating()) {}
        else if (!target.FitsLiteral(lit->Value(), false))
        {
            Error::Report(std::format("Literal '{}' does not fit in {}", lit->Token().lexeme, target.ToString()), lit->Token(), ErrorCode::E3004_LITERAL_DOES_NOT_FIT);
            FileTracker::AddError(lit->Token().file);
            return;
        }

        slot->SetType(target);
    }
    else if (auto un = As<Parsing::UnaryOp>(slot))
    {
        bool negate = un->Token().type == Lexing::TokenType::OP_SUB;

        // BNOT is integer-only so in a float context it's done as an integer
        LanguageType inner = target;
        if (!negate && target.IsFloating())
            inner = DefaultIntegerType(*un->GetExpression());

        if (auto lit = As<Parsing::Integer>(un->GetSlot()))
        {
            if (!inner.FitsLiteral(lit->Value(), negate))
            {
                Error::Report(std::format("Literal '{}' does not fit in {}", lit->Token().lexeme, inner.ToString()), lit->Token(), ErrorCode::E3004_LITERAL_DOES_NOT_FIT);
                FileTracker::AddError(lit->Token().file);
                return;
            }

            lit->SetType(inner);
        }
        else
        {
            Coerce(un->GetSlot(), inner);
        }

        slot->SetType(inner);
    }
    else if (auto bin = As<Parsing::BinaryOp>(slot))
    {
        // %, bitwise and shifts are integer-only
        LanguageType inner = target;
        if (bin->IsIntegerOnly() && target.IsFloating())
            inner = DefaultIntegerType(*bin);

        Coerce(bin->LeftSlot(), inner);
        Coerce(bin->RightSlot(), inner);
        slot->SetType(inner);
    }
}

void Venera::Analysis::Analyser::AnalyseFunction(std::shared_ptr<Parsing::FunctionDefinition> function)
{
    mCurrentFunction = function.get();
    if (!AnalyseBlock(function->GetBlock()))
    {
        Error::Report(std::format("Function '{}' does not return a value on all paths", function->Name().lexeme), function->Name(), ErrorCode::E3001_FUNCTION_NO_RETURN);
        FileTracker::AddError(function->Name().file);
    }

    mCurrentFunction = nullptr;
}

bool Venera::Analysis::Analyser::AnalyseBlock(std::shared_ptr<Parsing::Block> block)
{
    return AnalyseStatements(block->Statements());
}

bool Venera::Analysis::Analyser::AnalyseStatements(const std::vector<std::shared_ptr<Parsing::Statement>>& statements)
{
    bool returns = false;

    for (const std::shared_ptr<Parsing::Statement>& stmt : statements)
    {
        // Anything after a guaranteed return can never run, only report the first unreachable statement
        if (returns)
        {
            Error::Report("Unreachable code", stmt->Token(), ErrorCode::E3011_DEAD_CODE);
            FileTracker::AddError(stmt->Token().file);
            break;
        }

        if (std::shared_ptr ret = std::dynamic_pointer_cast<Parsing::Return>(stmt))
        {
            AnalyseReturn(ret);
            returns = true;
        }
        else if (std::shared_ptr inner = std::dynamic_pointer_cast<Parsing::Block>(stmt))
        {
            returns = AnalyseBlock(inner);
        }
        else if (std::shared_ptr _if = std::dynamic_pointer_cast<Parsing::If>(stmt))
        {
            returns = AnalyseIf(_if);
        }
    }

    return returns;
}

void Venera::Analysis::Analyser::AnalyseReturn(std::shared_ptr<Parsing::Return> ret)
{
    LanguageType t = CheckExpression(ret->ReturnSlot());
    if (t == LanguageType::Runtime)
        return;

    if (!Coerce(ret->ReturnSlot(), mCurrentFunction->ReturnType()))
    {
        Error::Report(std::format("Function '{}' returns {} but the return value is {}", mCurrentFunction->Name().lexeme, mCurrentFunction->ReturnType().ToString(), t.ToString()), ret->Token(), ErrorCode::E3002_RETURN_TYPE_MISMATCH);
        FileTracker::AddError(ret->Token().file);
    }
}

bool Venera::Analysis::Analyser::AnalyseIf(std::shared_ptr<Parsing::If> _if)
{
    bool allBranchesReturn = true;

    for (const std::shared_ptr<Parsing::IfBranch>& branch : _if->Branches())
    {
        LanguageType t = CheckExpression(branch->ConditionSlot());
        if (t.kind == LanguageTypeKind::UNTYPED_INT)
        {
            Finalise(branch->ConditionSlot(), DefaultIntegerType(*branch->Condition()));
            t = branch->Condition()->GetType();
        }

        if (t != LanguageType::Runtime && t != LanguageType::Boolean)
        {
            Error::Report(std::format("'IF' condition must be 'BOOL', but got '{}'", t.ToString()), branch->Token(), ErrorCode::E3010_IF_CONDITION_NOT_BOOL);
            FileTracker::AddError(branch->Token().file);
        }

        if (!AnalyseStatements(branch->Body()))
            allBranchesReturn = false;
    }

    const std::optional<std::vector<std::shared_ptr<Parsing::Statement>>>& elseBranch = _if->ElseBranch();
    if (!elseBranch)
        return false;

    return AnalyseStatements(*elseBranch) && allBranchesReturn;
}

void Venera::Analysis::Analyser::Analyse()
{
    std::shared_ptr<Parsing::FunctionDefinition> main;

    for (const std::shared_ptr<Parsing::Statement>& stmt : mAst->Statements())
    {
        std::shared_ptr function = std::dynamic_pointer_cast<Parsing::FunctionDefinition>(stmt);
        if (!function)
            continue;

        if (function->Name().lexeme == "main")
        {
            Error::Report("Function cannot have the name 'main'", function->Token(), ErrorCode::E3005_CANNOT_CALL_MAIN);
            FileTracker::AddError(function->Token().file);
            continue;
        }

        if (function->Name().lexeme == "Main")
            main = function;

        AnalyseFunction(function);
    }

    if (!main)
    {
        Error::Report("Program has no 'Main' function", mAst->Token(), ErrorCode::E3003_NO_MAIN);
        FileTracker::AddError(mAst->Token().file);
        return;
    }

    if (main->ReturnType() != LanguageType::Int32)
    {
        Error::Report(std::format("'Main' must return I32, not {}", main->ReturnType().ToString()), main->Name(), ErrorCode::E3000_MAIN_NOT_I32);
        FileTracker::AddError(main->Name().file);
    }
}

Venera::Analysis::Analyser::Analyser(std::shared_ptr<Parsing::Program> ast) :
    mAst(std::move(ast)) {
}