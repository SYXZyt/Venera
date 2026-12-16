#include "IRGenerator.h"
#include "IRGenerator.h"
#include "IRGenerator.h"
#include "IRGenerator.h"
#include <venera/Error.h>
#include <venera/FileTracker.h>
#include <llvm/IR/Verifier.h>
#include <llvm/Target/TargetMachine.h>
#include <llvm/Target/TargetOptions.h>
#include <llvm/TargetParser/Host.h>
#include <llvm/Support/TargetSelect.h>
#include <llvm/Support/FileSystem.h>
#include <llvm/IR/LegacyPassManager.h>
#include <llvm/MC/TargetRegistry.h>
#include <llvm/Config/llvm-config.h>

llvm::Type* Venera::CodeGeneration::IRGenerator::MapType(const LanguageType& type) const
{
    switch (type.kind)
    {
    case LanguageTypeKind::PRIMITIVE:
    {
        switch (type.primitiveType)
        {
        case Lexing::TokenType::TY_U8: return mBuilder->getInt8Ty();
        case Lexing::TokenType::TY_U16: return mBuilder->getInt16Ty();
        case Lexing::TokenType::TY_U32: return mBuilder->getInt32Ty();
        case Lexing::TokenType::TY_U64: return mBuilder->getInt64Ty();

        case Lexing::TokenType::TY_I8: return mBuilder->getInt8Ty();
        case Lexing::TokenType::TY_I16: return mBuilder->getInt16Ty();
        case Lexing::TokenType::TY_I32: return mBuilder->getInt32Ty();
        case Lexing::TokenType::TY_I64: return mBuilder->getInt64Ty();

        case Lexing::TokenType::TY_F32: return mBuilder->getFloatTy();
        case Lexing::TokenType::TY_F64: return mBuilder->getDoubleTy();

        case Lexing::TokenType::TY_BOOL: return mBuilder->getIntNTy(1);
        }

        break;
    }
    }

    return nullptr;
}

llvm::Value* Venera::CodeGeneration::IRGenerator::GenerateConversion(llvm::Value* v, const LanguageType& from, const LanguageType& to)
{
    llvm::Type* dst = MapType(to);
    if (from == to)
        return v;

    if (from.IsInteger() && to.IsInteger())
    {
        uint32 fw = from.BitWidth();
        uint32 tw = to.BitWidth();

        if (tw < fw)
            return mBuilder->CreateTrunc(v, dst);

        if (fw < tw)
            return from.IsUnsigned() ? mBuilder->CreateZExt(v, dst) : mBuilder->CreateSExt(v, dst);

        return v;
    }

    if (from.IsInteger() && to.IsFloating())
        return from.IsUnsigned() ? mBuilder->CreateUIToFP(v, dst) : mBuilder->CreateSIToFP(v, dst);

    if (from.IsFloating() && to.IsFloating())
        return to.BitWidth() > from.BitWidth() ? mBuilder->CreateFPExt(v, dst) : mBuilder->CreateFPTrunc(v, dst);

    if (from.IsFloating() && to.IsInteger())
    {
        llvm::Intrinsic::ID id = to.IsUnsigned() ? llvm::Intrinsic::fptoui_sat : llvm::Intrinsic::fptosi_sat;
        return mBuilder->CreateIntrinsic(id, { dst, v->getType() }, { v });
    }

    if (from.IsBoolean() && to.IsInteger())
        return mBuilder->CreateZExt(v, dst);

    if (from.IsInteger() && to.IsBoolean())
        return mBuilder->CreateICmpNE(v, llvm::ConstantInt::get(v->getType(), 0));

    Error::Report(std::format("Unknown conversion between types '{}' and '{}'", from.ToString(), to.ToString()), std::nullopt, ErrorCode::E0003_INTERNAL_COMPILER_ERROR);
    FileTracker::AddError(mAst->Token().file);
    return nullptr;
}

llvm::Constant* Venera::CodeGeneration::IRGenerator::GenerateInteger(const std::shared_ptr<Parsing::Integer>& integer)
{
    llvm::Type* type = MapType(integer->GetType());
    if (integer->GetType().IsFloating()) // Occurs if the integer has been coerced
        return llvm::ConstantFP::get(type, (double)integer->Value());

    return llvm::ConstantInt::get(type, integer->Value(), false);
}

llvm::Constant* Venera::CodeGeneration::IRGenerator::GenerateFloat(const std::shared_ptr<Parsing::Floating>& floating)
{
    llvm::Type* type = MapType(floating->GetType());
    return llvm::ConstantFP::get(type, floating->Value());
}

llvm::Value* Venera::CodeGeneration::IRGenerator::GenerateExpression(const std::shared_ptr<Parsing::Expression>& expr)
{
    if (std::shared_ptr integer = std::dynamic_pointer_cast<Parsing::Integer>(expr))
    {
        return GenerateInteger(integer);
    }
    else if (std::shared_ptr floating = std::dynamic_pointer_cast<Parsing::Floating>(expr))
    {
        return GenerateFloat(floating);
    }
    else if (std::shared_ptr binop = std::dynamic_pointer_cast<Parsing::BinaryOp>(expr))
    {
        return GenerateBinaryOperation(binop);
    }
    else if (std::shared_ptr logical = std::dynamic_pointer_cast<Parsing::LogicalOp>(expr))
    {
        return GenerateLogicalOperation(logical);
    }
    else if (std::shared_ptr unary = std::dynamic_pointer_cast<Parsing::UnaryOp>(expr))
    {
        return GenerateUnaryOperation(unary);
    }
    else if (std::shared_ptr boolean = std::dynamic_pointer_cast<Parsing::Boolean>(expr))
    {
        llvm::Type* type = MapType(expr->GetType());
        return llvm::ConstantInt::get(type, boolean->Value() ? 1 : 0);
    }
    else if (std::shared_ptr cast = std::dynamic_pointer_cast<Parsing::Cast>(expr))
    {
        llvm::Value* value = GenerateExpression(cast->Inner());
        if (!value)
            return nullptr;

        return GenerateConversion(value, cast->Inner()->GetType(), cast->GetType());
    }
    else
    {
        Error::Report("No generator for expression", expr->Token(), ErrorCode::E0003_INTERNAL_COMPILER_ERROR);
        FileTracker::AddError(expr->Token().file);
        return nullptr;
    }
}

llvm::Value* Venera::CodeGeneration::IRGenerator::GenerateBinaryOperation(const std::shared_ptr<Parsing::BinaryOp>& binop)
{
    llvm::Value* lhs = GenerateExpression(binop->Left());
    llvm::Value* rhs = GenerateExpression(binop->Right());

    if (!lhs || !rhs)
        return nullptr;

    LanguageType exprType = binop->GetType();

    if (exprType == LanguageType::Runtime)
    {
        Error::Report("Cannot generate expression", binop->Token(), ErrorCode::E0003_INTERNAL_COMPILER_ERROR);
        FileTracker::AddError(binop->Token().file);
        return nullptr;
    }

    LanguageType operandType = binop->Left()->GetType();
    bool isSigned = !operandType.IsUnsigned();
    bool isFloating = operandType.IsFloating();

    switch (binop->Operator().type)
    {
    case Lexing::TokenType::OP_ADD:
        if (isFloating)
            return mBuilder->CreateFAdd(lhs, rhs, "fadd");

        return mBuilder->CreateAdd(lhs, rhs, "add");

    case Lexing::TokenType::OP_SUB:
        if (isFloating)
            return mBuilder->CreateFSub(lhs, rhs, "fsub");

        return mBuilder->CreateSub(lhs, rhs, "sub");

    case Lexing::TokenType::OP_MUL:
        if (isFloating)
            return mBuilder->CreateFMul(lhs, rhs, "fmul");

        return mBuilder->CreateMul(lhs, rhs, "mul");

    case Lexing::TokenType::OP_DIV:
        return GenerateDivRem(lhs, rhs, operandType, false);

    case Lexing::TokenType::OP_MOD:
        return GenerateDivRem(lhs, rhs, operandType, true);

    case Lexing::TokenType::OP_EQ:
        if (isFloating)
            return mBuilder->CreateFCmpOEQ(lhs, rhs, "eq");

        return mBuilder->CreateICmpEQ(lhs, rhs, "eq");

    case Lexing::TokenType::OP_NEQ:
        if (isFloating)
            return mBuilder->CreateFCmpONE(lhs, rhs, "neq");

        return mBuilder->CreateICmpNE(lhs, rhs, "neq");

    case Lexing::TokenType::OP_LSS:
        if (isFloating)
            return mBuilder->CreateFCmpOLT(lhs, rhs, "lss");

        return isSigned
            ? mBuilder->CreateICmpSLT(lhs, rhs, "lss")
            : mBuilder->CreateICmpULT(lhs, rhs, "lss");

    case Lexing::TokenType::OP_GRT:
        if (isFloating)
            return mBuilder->CreateFCmpOGT(lhs, rhs, "lse");

        return isSigned
            ? mBuilder->CreateICmpSGT(lhs, rhs, "grt")
            : mBuilder->CreateICmpUGT(lhs, rhs, "grt");

    case Lexing::TokenType::OP_LSE:
        if (isFloating)
            return mBuilder->CreateFCmpOLE(lhs, rhs, "lse");

        return isSigned
            ? mBuilder->CreateICmpSLE(lhs, rhs, "lse")
            : mBuilder->CreateICmpULE(lhs, rhs, "lse");

    case Lexing::TokenType::OP_GRE:
        if (isFloating)
            return mBuilder->CreateFCmpOGE(lhs, rhs, "gre");

        return isSigned
            ? mBuilder->CreateICmpSGE(lhs, rhs, "gre")
            : mBuilder->CreateICmpUGE(lhs, rhs, "gre");

    case Lexing::TokenType::KW_SHL:
    case Lexing::TokenType::KW_SHR:
        return GenerateShift(lhs, rhs, binop->Left()->GetType(), binop->Right()->GetType(), binop->Operator().type == Lexing::TokenType::KW_SHL);

    case Lexing::TokenType::KW_BAND:
        return mBuilder->CreateAnd(lhs, rhs, "band");

    case Lexing::TokenType::KW_BOR:
        return mBuilder->CreateOr(lhs, rhs, "bor");

    case Lexing::TokenType::KW_BXOR:
        return mBuilder->CreateXor(lhs, rhs, "bxor");

    default:
        Error::Report("Unknown operator", binop->Token(), ErrorCode::E0003_INTERNAL_COMPILER_ERROR);
        FileTracker::AddError(binop->Token().file);
        return nullptr;
    }
}

llvm::Value* Venera::CodeGeneration::IRGenerator::GenerateLogicalOperation(const std::shared_ptr<Parsing::LogicalOp>& logical)
{
    bool isAnd = logical->Operator().type == Lexing::TokenType::KW_AND;

    llvm::Value* lhs = GenerateExpression(logical->Left());
    if (!lhs)
        return nullptr;

    llvm::BasicBlock* lhsEnd = mBuilder->GetInsertBlock();

    llvm::BasicBlock* rhsBB = llvm::BasicBlock::Create(*mContext, isAnd ? "and.rhs" : "or.rhs", mCurrentFunction);
    llvm::BasicBlock* endBB = llvm::BasicBlock::Create(*mContext, isAnd ? "and.end" : "or.end");

    if (isAnd)
        mBuilder->CreateCondBr(lhs, rhsBB, endBB);
    else
        mBuilder->CreateCondBr(lhs, endBB, rhsBB);

    mBuilder->SetInsertPoint(rhsBB);
    llvm::Value* rhs = GenerateExpression(logical->Right());

    endBB->insertInto(mCurrentFunction);
    if (!rhs)
        return nullptr;

    llvm::BasicBlock* rhsEnd = mBuilder->GetInsertBlock();
    mBuilder->CreateBr(endBB);

    mBuilder->SetInsertPoint(endBB);
    llvm::PHINode* phi = mBuilder->CreatePHI(mBuilder->getInt1Ty(), 2, isAnd ? "and" : "or");
    phi->addIncoming(mBuilder->getInt1(!isAnd), lhsEnd);
    phi->addIncoming(rhs, rhsEnd);
    return phi;
}

llvm::Value* Venera::CodeGeneration::IRGenerator::GenerateUnaryOperation(const std::shared_ptr<Parsing::UnaryOp>& unaryop)
{
    llvm::Value* expr = GenerateExpression(unaryop->GetExpression());
    if (!expr)
        return nullptr;

    switch (unaryop->Token().type)
    {
    case Lexing::TokenType::KW_NOT:
    case Lexing::TokenType::KW_BNOT:
        return mBuilder->CreateNot(expr, unaryop->Token().type == Lexing::TokenType::KW_NOT ? "not" : "bnot");
    case Lexing::TokenType::OP_SUB:
        return unaryop->GetType().IsFloating() ? mBuilder->CreateFNeg(expr, "fneg")
            : mBuilder->CreateNeg(expr, "neg");
    default:
        Error::Report("Unknown operator", unaryop->Token(), ErrorCode::E0003_INTERNAL_COMPILER_ERROR);
        FileTracker::AddError(unaryop->Token().file);
        return nullptr;
    }
}

llvm::Value* Venera::CodeGeneration::IRGenerator::GenerateDivRem(llvm::Value* l, llvm::Value* r, const LanguageType& type, bool isRem)
{
    if (type.IsFloating())
        return isRem ? nullptr /* rejected by analyser */ : mBuilder->CreateFDiv(l, r);

    /// @todo Emit a trap here for div by zero

    if (type.IsUnsigned())
        return isRem ? mBuilder->CreateURem(l, r) : mBuilder->CreateUDiv(l, r);

    // LLVM's sdiv/srem are undefined behaviour for MIN / -1 (the result overflows, and x86's idiv traps).
    // Venera defines it instead: MIN / -1 wraps to MIN, and MIN % -1 is 0.
    llvm::Type* ty = l->getType();
    llvm::Value* isMin = mBuilder->CreateICmpEQ(l, llvm::ConstantInt::get(ty, llvm::APInt::getSignedMinValue(ty->getIntegerBitWidth())));
    llvm::Value* isNegOne = mBuilder->CreateICmpEQ(r, llvm::ConstantInt::getSigned(ty, -1));
    llvm::Value* safeR = mBuilder->CreateSelect(mBuilder->CreateAnd(isMin, isNegOne), llvm::ConstantInt::get(ty, 1), r);

    return isRem ? mBuilder->CreateSRem(l, safeR) : mBuilder->CreateSDiv(l, safeR);
}

llvm::Value* Venera::CodeGeneration::IRGenerator::GenerateShift(llvm::Value* l, llvm::Value* r, const LanguageType& lt, const LanguageType& rt, bool left)
{
    uint32 width = lt.BitWidth();

    llvm::Value* r64 = rt.IsUnsigned() ? mBuilder->CreateZExt(r, mBuilder->getInt64Ty()) : mBuilder->CreateSExt(r, mBuilder->getInt64Ty());

    /// @todo: Trap for bad shift
    llvm::Value* amount = mBuilder->CreateZExtOrTrunc(r64, l->getType());

    if (left)
        return mBuilder->CreateShl(l, amount);

    return lt.IsUnsigned() ? mBuilder->CreateLShr(l, amount) : mBuilder->CreateAShr(l, amount);
}

void Venera::CodeGeneration::IRGenerator::GenerateStatements(const std::vector<std::shared_ptr<Parsing::Statement>>& stmts)
{
    for (const auto& stmt : stmts)
    {
        // If a return has been generated, no following statements will ever run so don't generate
        if (mBuilder->GetInsertBlock()->getTerminator())
            break;

        GenerateStatement(stmt);
    }
}

void Venera::CodeGeneration::IRGenerator::GenerateStatement(const std::shared_ptr<Parsing::Statement>& stmt)
{
    if (std::shared_ptr ret = std::dynamic_pointer_cast<Parsing::Return>(stmt))
    {
        std::shared_ptr<Parsing::Expression> returnExpr = ret->ReturnValue();

        if (returnExpr)
        {
            llvm::Value* value = GenerateExpression(ret->ReturnValue());
            mBuilder->CreateRet(value);
        }
        else
        {
            mBuilder->CreateRetVoid();
        }
    }
    else if (std::shared_ptr block = std::dynamic_pointer_cast<Parsing::Block>(stmt))
    {
        GenerateBlock(block);
    }
    else if (std::shared_ptr _if = std::dynamic_pointer_cast<Parsing::If>(stmt))
    {
        GenerateIf(_if);
    }
    else
    {
        Error::Report("No generator for statement", stmt->Token(), ErrorCode::E0003_INTERNAL_COMPILER_ERROR);
        FileTracker::AddError(stmt->Token().file);
    }
}

void Venera::CodeGeneration::IRGenerator::GenerateBlock(const std::shared_ptr<Parsing::Block>& block) {
    GenerateStatements(block->Statements());
}

void Venera::CodeGeneration::IRGenerator::GenerateIf(const std::shared_ptr<Parsing::If>& _if)
{
    llvm::BasicBlock* mergeBB = llvm::BasicBlock::Create(*mContext, "if.end");
    bool mergeReachable = false;

    auto branchToMerge = [&]()
        {
            if (!mBuilder->GetInsertBlock()->getTerminator())
            {
                mBuilder->CreateBr(mergeBB);
                mergeReachable = true;
            }
        };

    const auto& branches = _if->Branches();
    for (size_t i = 0; i < branches.size(); ++i)
    {
        llvm::Value* cond = GenerateExpression(branches[i]->Condition());
        if (!cond)
        {
            delete mergeBB;
            return;
        }

        llvm::BasicBlock* thenBB = llvm::BasicBlock::Create(*mContext, "if.then", mCurrentFunction);

        // Where control goes when this condition is false
        llvm::BasicBlock* nextBB;

        if (i + 1 < branches.size())
            nextBB = llvm::BasicBlock::Create(*mContext, "if.elif");
        else if (_if->ElseBranch())
            nextBB = llvm::BasicBlock::Create(*mContext, "if.else");
        else
        {
            nextBB = mergeBB;
            mergeReachable = true;
        }

        mBuilder->CreateCondBr(cond, thenBB, nextBB);

        mBuilder->SetInsertPoint(thenBB);
        GenerateStatements(branches[i]->Body());
        branchToMerge();

        if (nextBB != mergeBB)
        {
            nextBB->insertInto(mCurrentFunction);
            mBuilder->SetInsertPoint(nextBB);
        }
    }

    if (_if->ElseBranch())
    {
        GenerateStatements(*_if->ElseBranch());
        branchToMerge();
    }

    if (mergeReachable)
    {
        mergeBB->insertInto(mCurrentFunction);
        mBuilder->SetInsertPoint(mergeBB);
    }
    else
        delete mergeBB; // every path returned, so the block is unused
}

llvm::Function* Venera::CodeGeneration::IRGenerator::GenerateFunction(const std::shared_ptr<Parsing::FunctionDefinition>& func)
{
    std::vector<llvm::Type*> paramTypes;

    llvm::FunctionType* fnType = llvm::FunctionType::get(MapType(func->ReturnType()), paramTypes, false);
    // The C runtime calls 'main', so the language's 'Main' is emitted under that symbol
    std::string symbolName = func->Name().lexeme == "Main" ? "main" : std::string(func->Name().lexeme);
    llvm::Function* fn = llvm::Function::Create(fnType, llvm::Function::ExternalLinkage, symbolName, mModule.get());

    mCurrentFunction = fn;

    llvm::BasicBlock* entry = llvm::BasicBlock::Create(*mContext, "entry", fn);
    mBuilder->SetInsertPoint(entry);

    GenerateBlock(func->GetBlock());

    if (!mBuilder->GetInsertBlock()->getTerminator())
    {
        /// @todo: Add mBuilder->CreateRetVoid(); once VOID is implemented    
    }

    if (llvm::verifyFunction(*fn, &llvm::errs()))
    {
        fn->eraseFromParent();
        Error::Report(std::format("Invalid IR generator for '{}'", func->Name().lexeme), func->Name(), ErrorCode::E0003_INTERNAL_COMPILER_ERROR);
        FileTracker::AddError(func->Token().file);
        return nullptr;
    }

    return fn;
}

void Venera::CodeGeneration::IRGenerator::PrintIR() const
{
    mModule->print(llvm::outs(), nullptr);
}

void Venera::CodeGeneration::IRGenerator::Generate()
{
    for (const std::shared_ptr<Parsing::Statement>& stmt : mAst->Statements())
    {
        if (std::shared_ptr funcDef = std::dynamic_pointer_cast<Parsing::FunctionDefinition>(stmt))
        {
            GenerateFunction(funcDef);
        }
        else
        {
            Error::Report("Unknown top level statement", stmt->Token(), ErrorCode::E0003_INTERNAL_COMPILER_ERROR);
            FileTracker::AddError(stmt->Token().file);
        }
    }
}

bool Venera::CodeGeneration::IRGenerator::EmitObject(const std::string& path)
{
    llvm::InitializeNativeTarget();
    llvm::InitializeNativeTargetAsmPrinter();

    llvm::Triple tripleObj(llvm::sys::getDefaultTargetTriple());
    const std::string& triple = tripleObj.str();

    mModule->setTargetTriple(triple);

    std::string error;
    const llvm::Target* target = llvm::TargetRegistry::lookupTarget(triple, error);
    if (!target)
    {
        llvm::errs() << error << "\n";
        return false;
    }

    llvm::TargetOptions options;
    std::unique_ptr<llvm::TargetMachine> machine(target->createTargetMachine(triple, "generic", "", options, llvm::Reloc::PIC_));

    mModule->setDataLayout(machine->createDataLayout());

    std::error_code ec;
    llvm::raw_fd_ostream out(path, ec, llvm::sys::fs::OF_None);
    if (ec)
    {
        llvm::errs() << "Could not open file: " << ec.message() << "\n";
        return false;
    }

    llvm::legacy::PassManager pass;
    if (machine->addPassesToEmitFile(pass, out, nullptr, llvm::CodeGenFileType::ObjectFile))
    {
        llvm::errs() << "Target can't emit an object file\n";
        return false;
    }

    pass.run(*mModule);
    out.flush();
    return true;
}

Venera::CodeGeneration::IRGenerator::IRGenerator(std::shared_ptr<Parsing::Program> ast) :
    mAst(std::move(ast)),
    mContext(std::make_unique<llvm::LLVMContext>()),
    mModule(std::make_unique<llvm::Module>("<venera>", *mContext)),
    mBuilder(std::make_unique<llvm::IRBuilder<>>(*mContext)) {
}