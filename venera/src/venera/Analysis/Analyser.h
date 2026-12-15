#pragma once
#include <venera/Parsing/Ast.h>

namespace Venera::Analysis
{
    class Analyser final
    {
    private:
        std::shared_ptr<Parsing::Program> mAst;
        Parsing::FunctionDefinition* mCurrentFunction;

        void AnalyseExpression(std::shared_ptr<Parsing::Expression> expression);
        void AnalyseBinary(std::shared_ptr<Parsing::BinaryOp> binaryop);
        void AnalyseUnary(std::shared_ptr<Parsing::UnaryOp> unaryop);

        void AnalyseFunction(std::shared_ptr<Parsing::FunctionDefinition> function);

        bool AnalyseStatements(const std::vector<std::shared_ptr<Parsing::Statement>>& statements);
        bool AnalyseBlock(std::shared_ptr<Parsing::Block> block);
        void AnalyseReturn(std::shared_ptr<Parsing::Return> ret);
        bool AnalyseIf(std::shared_ptr<Parsing::If> _if);

        bool TryCoerceLiteral(const std::shared_ptr<Parsing::Expression>& value, const LanguageType& expected);

    public:
        void Analyse();

        Analyser(std::shared_ptr<Parsing::Program> ast);
    };
}