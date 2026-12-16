#pragma once
#include <vector>
#include <optional>
#include <string_view>
#include <venera/ErrorCode.h>
#include <venera/Lexing/Token.h>

namespace Venera
{
    class Error final
    {
    private:
        Error() = delete;

        static inline std::vector<ErrorCode> sErrorCodes = {};
        static inline bool sFailed = false;

    public:
        static const std::vector<ErrorCode>& ErrorCodes() {
            return sErrorCodes;
        }

        static bool Failed() {
            return sFailed;
        }

        static void Clear();

        static void PrintErrorCodes();

        static void Report(std::string_view message, std::optional<Lexing::Token> token, ErrorCode code);
        static void ReportFailedFile();
    };
}