// End-to-end tests: every .vna file under tests/ is compiled with the real compiler and,
// when it should build, run. Its leading comment lines say what must happen:
//
//     // expect: exit 7               compiles, and the program exits with 7
//     // expect: stdout "Hi!\n"       compiles, and the program prints exactly this (\n \t \\ \" escapes)
//     // expect: error E3010          compilation fails and reports E3010
//     // expect: warning W3000        compiles, and reports W3000
//     // expect: no warnings          compiles without any warning
//     // expect: trap T0001           compiles, and the program aborts with T0001 on stderr
//
// A test can have several expect lines (for example exit and stdout, or two errors).

#include <gtest/gtest.h>
#include <llvm/Support/Program.h>

#include <algorithm>
#include <filesystem>
#include <fstream>
#include <optional>
#include <regex>
#include <sstream>
#include <string>
#include <vector>

namespace fs = std::filesystem;

namespace
{
    constexpr unsigned TimeoutSeconds = 10;

    struct VnaCase
    {
        fs::path path;
        std::string name;   // gtest name: relative path with every non-alphanumeric character replaced by '_'
    };

    // Shown by gtest instead of a byte dump when a test fails
    void PrintTo(const VnaCase& c, std::ostream* os) {
        *os << c.path.string();
    }

    struct Expectations
    {
        std::optional<int> exitCode;
        std::optional<std::string> stdOut;
        std::vector<std::string> errors;
        std::vector<std::string> warnings;
        std::vector<std::string> traps;
        bool noWarnings = false;
    };

    struct ProcessResult
    {
        int exitCode = 0;
        bool timedOut = false;
        std::string stdOut;
        std::string stdErr;
    };

    std::string ReadFile(const fs::path& path)
    {
        std::ifstream stream(path, std::ios::binary);
        return std::string(std::istreambuf_iterator<char>(stream), std::istreambuf_iterator<char>());
    }

    std::string StripAnsi(const std::string& text) {
        static const std::regex ansi("\x1b\\[[0-9;]*m");
        return std::regex_replace(text, ansi, "");
    }

    std::string Unescape(const std::string& text)
    {
        std::string out;
        for (size_t i = 0; i < text.size(); ++i)
        {
            if (text[i] != '\\' || i + 1 == text.size())
            {
                out += text[i];
                continue;
            }

            switch (text[++i])
            {
                case 'n': out += '\n'; break;
                case 't': out += '\t'; break;
                case '"': out += '"'; break;
                case '\\': out += '\\'; break;
                default: out += '\\'; out += text[i]; break;
            }
        }
        return out;
    }

    // Reads the "// expect:" lines before the first line of code.
    Expectations ParseExpectations(const fs::path& path)
    {
        static const std::regex expectLine(R"(^\s*//\s*expect:\s*(\w+)\s*(.*?)\s*$)");

        Expectations e;
        bool found = false;

        std::istringstream lines(ReadFile(path));
        std::string line;
        while (std::getline(lines, line))
        {
            if (!line.empty() && line.back() == '\r')
                line.pop_back();

            std::smatch m;
            if (!std::regex_match(line, m, expectLine))
            {
                std::string trimmed = line.substr(std::min(line.find_first_not_of(" \t"), line.size()));
                if (trimmed.empty() || trimmed.starts_with("//"))
                    continue;
                break;   // expectations must come before the code
            }

            found = true;
            std::string kind = m[1];
            std::string value = m[2];

            if (kind == "exit")
                e.exitCode = std::stoi(value);
            else if (kind == "stdout")
            {
                if (value.size() >= 2 && value.front() == '"' && value.back() == '"')
                    value = value.substr(1, value.size() - 2);
                e.stdOut = Unescape(value);
            }
            else if (kind == "error")
                e.errors.push_back(value);
            else if (kind == "warning")
                e.warnings.push_back(value);
            else if (kind == "trap")
                e.traps.push_back(value);
            else if (kind == "no" && value == "warnings")
                e.noWarnings = true;
            else
                ADD_FAILURE() << "Unknown expectation '" << kind << "' in " << path.string();
        }

        if (!found)
            ADD_FAILURE() << "No '// expect:' line in " << path.string();

        return e;
    }

    ProcessResult RunProcess(const fs::path& program, const std::vector<std::string>& args, const fs::path& workDir)
    {
        fs::path outFile = workDir / "stdout.txt";
        fs::path errFile = workDir / "stderr.txt";

        std::string programStr = program.string();
        std::string outStr = outFile.string();
        std::string errStr = errFile.string();

        std::vector<llvm::StringRef> argv = { programStr };
        for (const std::string& a : args)
            argv.push_back(a);

        std::optional<llvm::StringRef> redirects[] = { llvm::StringRef(""), llvm::StringRef(outStr), llvm::StringRef(errStr) };

        std::string errorMessage;
        bool executionFailed = false;
        int code = llvm::sys::ExecuteAndWait(programStr, argv, std::nullopt, redirects, TimeoutSeconds, 0, &errorMessage, &executionFailed);

        ProcessResult result;
        result.exitCode = code;
        result.timedOut = code == -2 && errorMessage.find("timed out") != std::string::npos;
        result.stdOut = ReadFile(outFile);
        result.stdErr = ReadFile(errFile);

        if (executionFailed)
            result.stdErr += "\n[could not start " + programStr + ": " + errorMessage + "]";

        return result;
    }

    bool ContainsCode(const std::string& output, const std::string& code) {
        return std::regex_search(output, std::regex("\\b" + code + "\\b"));
    }

    std::string Indent(const std::string& text)
    {
        std::string out = "    | ";
        for (char c : text)
        {
            out += c;
            if (c == '\n')
                out += "    | ";
        }
        return out;
    }

    std::vector<VnaCase> FindCases()
    {
        std::vector<VnaCase> cases;
        fs::path root = VENERA_TESTS_DIR;

        for (const fs::directory_entry& entry : fs::recursive_directory_iterator(root))
        {
            if (!entry.is_regular_file() || entry.path().extension() != ".vna")
                continue;

            std::string name = fs::relative(entry.path(), root).replace_extension().generic_string();
            std::replace_if(name.begin(), name.end(), [](char c) { return !std::isalnum((unsigned char)c); }, '_');
            cases.push_back({ entry.path(), name });
        }

        std::sort(cases.begin(), cases.end(), [](const VnaCase& a, const VnaCase& b) { return a.name < b.name; });
        return cases;
    }
}

class VnaTest : public testing::TestWithParam<VnaCase>
{
protected:
    fs::path mWorkDir;

    void SetUp() override
    {
        mWorkDir = fs::temp_directory_path() / "venera-tests" / GetParam().name;
        fs::remove_all(mWorkDir);
        fs::create_directories(mWorkDir);
    }

    void TearDown() override
    {
        std::error_code ignored;
        fs::remove_all(mWorkDir, ignored);
    }
};

TEST_P(VnaTest, Compile)
{
    const VnaCase& test = GetParam();
    Expectations expect = ParseExpectations(test.path);

    fs::path exe = mWorkDir / "program.exe";
    ProcessResult compile = RunProcess(VENERA_COMPILER_PATH, { test.path.string(), "-o", exe.string() }, mWorkDir);
    std::string compileOutput = StripAnsi(compile.stdOut + compile.stdErr);

    // Shown with any failure below
    SCOPED_TRACE("compiler output:\n" + Indent(compileOutput));

    ASSERT_FALSE(compile.timedOut) << "the compiler timed out after " << TimeoutSeconds << "s";

    if (!expect.errors.empty())
    {
        EXPECT_NE(compile.exitCode, 0) << "compiled successfully, but errors were expected";
        for (const std::string& code : expect.errors)
            EXPECT_TRUE(ContainsCode(compileOutput, code)) << "expected error " << code << " was not reported";
    }
    else
    {
        ASSERT_EQ(compile.exitCode, 0) << "compilation failed";
    }

    for (const std::string& code : expect.warnings)
        EXPECT_TRUE(ContainsCode(compileOutput, code)) << "expected warning " << code << " was not reported";

    if (expect.noWarnings)
        EXPECT_EQ(compileOutput.find("Warning"), std::string::npos) << "expected no warnings";

    bool shouldRun = expect.exitCode || expect.stdOut || !expect.traps.empty();
    if (!shouldRun || !expect.errors.empty())
        return;

    ProcessResult run = RunProcess(exe, {}, mWorkDir);
    ASSERT_FALSE(run.timedOut) << "the program timed out after " << TimeoutSeconds << "s";

    if (expect.exitCode)
        EXPECT_EQ(run.exitCode, *expect.exitCode) << "wrong exit code";

    if (expect.stdOut)
    {
        std::string actual = std::regex_replace(run.stdOut, std::regex("\r\n"), "\n");
        EXPECT_EQ(actual, *expect.stdOut) << "wrong stdout";
    }

    for (const std::string& code : expect.traps)
    {
        EXPECT_NE(run.exitCode, 0) << "the program exited normally, but trap " << code << " was expected";
        EXPECT_TRUE(ContainsCode(run.stdErr, code)) << "stderr does not contain trap " << code << "\nstderr:\n" << Indent(run.stdErr);
    }
}

INSTANTIATE_TEST_SUITE_P(
    Vna,
    VnaTest,
    testing::ValuesIn(FindCases()),
    [](const testing::TestParamInfo<VnaCase>& info) { return info.param.name; });
