// Unit tests call the compiler's code directly (it's linked in through venera_core).
// Use these for rules that are easier to check in C++ than through a whole .vna program,
// for example the common-type table in Chapter 1 of the implementation guide.

#include <gtest/gtest.h>
#include <venera/LanguageType.h>

using Venera::LanguageType;

TEST(LanguageType, ToString)
{
    EXPECT_EQ(LanguageType::Int32.ToString(), "I32");
    EXPECT_EQ(LanguageType::UInt64.ToString(), "U64");
    EXPECT_EQ(LanguageType::Float32.ToString(), "F32");
    EXPECT_EQ(LanguageType::Boolean.ToString(), "BOOL");
}

TEST(LanguageType, Classification)
{
    EXPECT_TRUE(LanguageType::UInt32.IsUnsigned());
    EXPECT_FALSE(LanguageType::Int32.IsUnsigned());
    EXPECT_FALSE(LanguageType::Float64.IsUnsigned());

    EXPECT_TRUE(LanguageType::Int64.IsNumeric());
    EXPECT_TRUE(LanguageType::Float32.IsNumeric());
    EXPECT_FALSE(LanguageType::Boolean.IsNumeric());

    EXPECT_TRUE(LanguageType::Float64.IsFloating());
    EXPECT_FALSE(LanguageType::Int32.IsFloating());
}

TEST(LanguageType, FitsUnsignedValue)
{
    EXPECT_TRUE(LanguageType::Int32.FitsUnsignedValue(2147483647));
    EXPECT_FALSE(LanguageType::Int32.FitsUnsignedValue(2147483648));

    EXPECT_TRUE(LanguageType::UInt32.FitsUnsignedValue(4294967295));
    EXPECT_FALSE(LanguageType::UInt32.FitsUnsignedValue(4294967296));

    EXPECT_FALSE(LanguageType::Boolean.FitsUnsignedValue(0));
}

TEST(LanguageType, CommonNumericTypeOfSameType)
{
    EXPECT_EQ(LanguageType::CommonNumericType(LanguageType::Int32, LanguageType::Int32), LanguageType::Int32);
    EXPECT_EQ(LanguageType::CommonNumericType(LanguageType::Float64, LanguageType::Float64), LanguageType::Float64);
    EXPECT_EQ(LanguageType::CommonNumericType(LanguageType::Boolean, LanguageType::Boolean), LanguageType::Runtime);
}

// Chapter 1, spec 4.4. If CommonType moves into the analyser (so it can warn), move these with it.
TEST(LanguageType, CommonNumericTypeOfMixedTypes)
{
    // Different widths: the wider type wins
    EXPECT_EQ(LanguageType::CommonNumericType(LanguageType::Int64, LanguageType::UInt32), LanguageType::Int64);
    EXPECT_EQ(LanguageType::CommonNumericType(LanguageType::UInt32, LanguageType::Int64), LanguageType::Int64);
    EXPECT_EQ(LanguageType::CommonNumericType(LanguageType::Int32, LanguageType::UInt64), LanguageType::UInt64);

    // Same width, different signedness: unsigned wins
    EXPECT_EQ(LanguageType::CommonNumericType(LanguageType::Int32, LanguageType::UInt32), LanguageType::UInt32);
    EXPECT_EQ(LanguageType::CommonNumericType(LanguageType::UInt64, LanguageType::Int64), LanguageType::UInt64);

    // Any float wins over any integer; the wider float wins
    EXPECT_EQ(LanguageType::CommonNumericType(LanguageType::UInt64, LanguageType::Float32), LanguageType::Float32);
    EXPECT_EQ(LanguageType::CommonNumericType(LanguageType::Int32, LanguageType::Float64), LanguageType::Float64);
    EXPECT_EQ(LanguageType::CommonNumericType(LanguageType::Float32, LanguageType::Float64), LanguageType::Float64);
}
