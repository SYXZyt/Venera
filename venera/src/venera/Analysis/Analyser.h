#pragma once
#include <venera/Parsing/Ast.h>

namespace Venera::Analysis
{
    class Analyser final
    {
    private:
        std::shared_ptr<Parsing::Program> mAst;
        Parsing::FunctionDefinition* mCurrentFunction;

        void ReportNotBool(const Lexing::Token& op, const Parsing::Expression& operand, const LanguageType& type);

        bool Coerce(std::shared_ptr<Parsing::Expression>& slot, const LanguageType& target);

        bool IsNarrowing(const LanguageType& from, const LanguageType& to);

        LanguageType ContextFor(const LanguageType& other, const Parsing::Expression& untyped);

        LanguageType DefaultIntegerType(const Parsing::Expression& e) const;
        bool FitsI32(const Parsing::Expression& e, bool negative = false) const;

        LanguageType CheckShift(Parsing::BinaryOp& shift);
        LanguageType CheckCast(Parsing::Cast& cast);
        LanguageType CheckLogical(Parsing::LogicalOp& logical);
        LanguageType CheckBinary(Parsing::BinaryOp& binary);
        LanguageType CheckExpression(std::shared_ptr<Parsing::Expression>& slot, const LanguageType* expected = nullptr);

        // Resolve an untyped int
        void Finalise(std::shared_ptr<Parsing::Expression>& slot, const LanguageType& target);

        void AnalyseFunction(std::shared_ptr<Parsing::FunctionDefinition> function);

        bool AnalyseStatements(const std::vector<std::shared_ptr<Parsing::Statement>>& statements);
        bool AnalyseBlock(std::shared_ptr<Parsing::Block> block);
        void AnalyseReturn(std::shared_ptr<Parsing::Return> ret);
        bool AnalyseIf(std::shared_ptr<Parsing::If> _if);

    public:
        void Analyse();

        Analyser(std::shared_ptr<Parsing::Program> ast);
    };
}