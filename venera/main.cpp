#include <iostream>
#include <string>
#include <string_view>
#include <print>
#include <format>
#include <filesystem>
#include <array>
#include <fstream>
#include <optional>

#include <venera/Lexing/TokenType.h>
#include <venera/Lexing/Token.h>
#include <venera/File.h>
#include <venera/FileTracker.h>
#include <venera/Error.h>
#include <venera/Lexing/Tokeniser.h>
#include <venera/Parsing/Parser.h>
#include <venera/Analysis/Analyser.h>
#include <venera/CodeGeneration/IRGenerator.h>
#include <venera/Linker.h>
#include <venera/ANSI.h>

struct Options final
{
    std::string input;
    std::string output;
    bool dumpTokens = false;
    bool dumpAst = false;
    bool emitIr = false;
};

static void PrintUsage() {
    std::println("{}Usage{}: venera <file.vna> {}[-o|--output <output>] [--dump-tokens] [--dump-ast] [--emit-ir]{}",
        Venera::ANSI::Colours::Yellow,
        Venera::ANSI::Reset(),
        Venera::ANSI::Colours::Grey,
        Venera::ANSI::Reset()
    );
}

static void ReportArgError(std::string_view message) {
    std::println("{}Error{}: {}",
        Venera::ANSI::Colours::Red,
        Venera::ANSI::Reset(),
        message
    );
}

static std::optional<Options> ParseArgs(int argc, char** argv)
{
    Options options;

    for (int i = 1; i < argc; ++i)
    {
        std::string_view arg = argv[i];

        if (arg == "-o" || arg == "--output")
        {
            if (i + 1 >= argc)
            {
                ReportArgError(std::format("'{}' expects an output name", arg));
                return std::nullopt;
            }

            options.output = argv[++i];
        }
        else if (arg == "--dump-tokens")
            options.dumpTokens = true;
        else if (arg == "--dump-ast")
            options.dumpAst = true;
        else if (arg == "--emit-ir")
            options.emitIr = true;
        else if (arg.starts_with('-'))
        {
            ReportArgError(std::format("Unknown option '{}'", arg));
            return std::nullopt;
        }
        else if (options.input.empty())
            options.input = arg;
        else
        {
            ReportArgError(std::format("Only one input file is supported, but got '{}' and '{}'", options.input, arg));
            return std::nullopt;
        }
    }

    if (options.input.empty())
    {
        PrintUsage();
        return std::nullopt;
    }

    if (!options.input.ends_with(".vna"))
    {
        ReportArgError(std::format("Expected a .vna file, but got '{}'", options.input));
        return std::nullopt;
    }

    // Default to the input's name: hello.vna -> hello(.exe)
    if (options.output.empty())
        options.output = std::filesystem::path(options.input).stem().string();

#ifdef _WIN32
    if (!std::filesystem::path(options.output).has_extension())
        options.output += ".exe";
#endif

    return options;
}

static std::optional<std::string> ReadFile(const std::filesystem::path& path)
{
    std::ifstream stream(path, std::ios::binary);
    if (!stream)
        return std::nullopt;

    return std::string(
        std::istreambuf_iterator<char>(stream),
        std::istreambuf_iterator<char>());
}

int main(int argc, char** argv)
{
#ifdef VENERA_DEBUG
    std::array<const char*, 5> args = {
        argv[0],
        "demo.vna",
        "--dump-tokens",
        "--dump-ast",
        "--emit-ir"
    };

    if (argc == 1)
    {
#ifdef VENERA_DBG_DIR
        std::filesystem::current_path(VENERA_DBG_DIR);
#endif
        argc = (int)args.size();
        argv = const_cast<char**>(args.data());
    }
#endif

    std::optional<Options> options = ParseArgs(argc, argv);
    if (!options)
        return 1;

    if (!std::filesystem::is_regular_file(options->input))
    {
        ReportArgError(std::format("Could not find file '{}{}{}'", Venera::ANSI::Colours::Aqua, options->input, Venera::ANSI::Reset()));
        return 1;
    }

    std::optional<std::string> inputContents = ReadFile(options->input);
    if (!inputContents)
    {
        ReportArgError(std::format("Could not read file '{}{}{}'", Venera::ANSI::Colours::Aqua, options->input, Venera::ANSI::Reset()));
        return 1;
    }

    Venera::FileTracker::Clear();
    Venera::Error::Clear();

    Venera::Lexing::Tokeniser lexer(*inputContents, options->input);
    lexer.Tokenise();

    if (Venera::Error::Failed())
    {
        Venera::Error::ReportFailedFile();
        return 1;
    }

    if (options->dumpTokens)
    {
        for (const Venera::Lexing::Token& t : lexer.GetTokens())
            std::println("{}", t);
    }

    Venera::Parsing::Parser parser(lexer.GetTokens());
    std::shared_ptr<Venera::Parsing::Program> program = parser.Parse();

    if (Venera::Error::Failed() || !program)
    {
        Venera::Error::ReportFailedFile();
        return 2;
    }

    if (options->dumpAst)
        program->Dump(0);

    Venera::Analysis::Analyser analyser(program);
    analyser.Analyse();

    if (Venera::Error::Failed())
    {
        Venera::Error::ReportFailedFile();
        return 3;
    }

    Venera::CodeGeneration::IRGenerator irGen(program);
    irGen.Generate();

    if (Venera::Error::Failed())
    {
        Venera::Error::ReportFailedFile();
        return 4;
    }

    if (options->emitIr)
        irGen.PrintIR();

    std::filesystem::path outputPath = options->output;
    if (outputPath.has_parent_path())
        std::filesystem::create_directories(outputPath.parent_path());

    std::filesystem::path objectPath = outputPath;
    objectPath.replace_extension(".o");

    bool built = irGen.EmitObject(objectPath.string()) && Venera::Linker::Link(objectPath.string(), outputPath.string());

    std::error_code ignored;
    std::filesystem::remove(objectPath, ignored);

    if (!built)
    {
        Venera::Error::ReportFailedFile();
        return 5;
    }

    std::println("{}Built {}{}", Venera::ANSI::Colours::Green, outputPath.string(), Venera::ANSI::Reset());

    Venera::Error::ReportFailedFile();
    return 0;
}