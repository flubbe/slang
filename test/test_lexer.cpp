/**
 * slang - a simple scripting language.
 *
 * Lexer tests.
 *
 * \author Felix Lubbe
 * \copyright Copyright (c) 2025
 * \license Distributed under the MIT software license (see accompanying LICENSE.txt).
 */

#include <variant>

#include <gtest/gtest.h>

#include "compiler/lexer.h"

namespace
{

TEST(lexer, tokenize_whitespaces_identifiers)
{
    constexpr auto TOKEN_COUNT = 8;    // tokens count in the following string.
    const std::string test_string =
      "a a_b! $_b _AB\t_12ab\nh\ru_789\vt";

    slang::lexer lexer{test_string};

    std::vector<slang::token> tokens;
    std::optional<slang::token> t;

    while((t = lexer.next()).has_value())
    {
        tokens.push_back(*t);
    }
    EXPECT_TRUE(lexer.eof());

    EXPECT_EQ(tokens.size(), TOKEN_COUNT);
    if(tokens.size() != TOKEN_COUNT)
    {
        GTEST_SKIP();
    }

    EXPECT_EQ(tokens[0].s, "a");
    EXPECT_EQ(tokens[0].type, slang::token_type::identifier);
    EXPECT_EQ(tokens[0].span, slang::source_span(0, 1));

    EXPECT_EQ(tokens[1].s, "a_b!");
    EXPECT_EQ(tokens[1].type, slang::token_type::macro_name);
    EXPECT_EQ(tokens[1].span, slang::source_span(2, 6));

    EXPECT_EQ(tokens[2].s, "$_b");
    EXPECT_EQ(tokens[2].type, slang::token_type::macro_identifier);
    EXPECT_EQ(tokens[2].span, slang::source_span(7, 10));

    EXPECT_EQ(tokens[3].s, "_AB");
    EXPECT_EQ(tokens[3].type, slang::token_type::identifier);
    EXPECT_EQ(tokens[3].span, slang::source_span(11, 14));

    EXPECT_EQ(tokens[4].s, "_12ab");
    EXPECT_EQ(tokens[4].type, slang::token_type::identifier);
    EXPECT_EQ(tokens[4].span, slang::source_span(15, 20));

    EXPECT_EQ(tokens[5].s, "h");
    EXPECT_EQ(tokens[5].type, slang::token_type::identifier);
    EXPECT_EQ(tokens[5].span, slang::source_span(21, 22));

    EXPECT_EQ(tokens[6].s, "u_789");
    EXPECT_EQ(tokens[6].type, slang::token_type::identifier);
    EXPECT_EQ(tokens[6].span, slang::source_span(23, 28));

    EXPECT_EQ(tokens[7].s, "t");
    EXPECT_EQ(tokens[7].type, slang::token_type::identifier);
    EXPECT_EQ(tokens[7].span, slang::source_span(29, 30));
}

TEST(lexer, single_line_comment)
{
    const std::string test_string =
      "// This is a single-line comment\n"
      "a b cde // More comment";

    slang::lexer lexer{test_string};
    std::vector<slang::token> tokens;

    std::optional<slang::token> t;
    while((t = lexer.next()).has_value())
    {
        tokens.push_back(*t);
    }
    EXPECT_TRUE(lexer.eof());

    EXPECT_EQ(tokens.size(), 3);
    if(tokens.size() != 3)
    {
        GTEST_SKIP();
    }

    EXPECT_EQ(tokens[0].s, "a");
    EXPECT_EQ(tokens[0].type, slang::token_type::identifier);

    EXPECT_EQ(tokens[1].s, "b");
    EXPECT_EQ(tokens[1].type, slang::token_type::identifier);

    EXPECT_EQ(tokens[2].s, "cde");
    EXPECT_EQ(tokens[2].type, slang::token_type::identifier);
}

TEST(lexer, multi_line_comment)
{
    const std::string test_string =
      "/* This is a multi-line comment */\n"
      "cde /* More comment\n"
      "that continues here */ f gh";

    slang::lexer lexer{test_string};
    std::vector<slang::token> tokens;

    std::optional<slang::token> t;
    while((t = lexer.next()).has_value())
    {
        tokens.push_back(*t);
    }
    EXPECT_TRUE(lexer.eof());

    EXPECT_EQ(tokens.size(), 3);
    if(tokens.size() != 3)
    {
        GTEST_SKIP();
    }

    EXPECT_EQ(tokens[0].s, "cde");
    EXPECT_EQ(tokens[0].type, slang::token_type::identifier);

    EXPECT_EQ(tokens[1].s, "f");
    EXPECT_EQ(tokens[1].type, slang::token_type::identifier);

    EXPECT_EQ(tokens[2].s, "gh");
    EXPECT_EQ(tokens[2].type, slang::token_type::identifier);
}

TEST(lexer, attaches_leading_and_trailing_comments)
{
    const std::string test_string =
      "/* leading block */ // leading line\n"
      "a // trailing line\n"
      "/* leading block 2 */ b /* trailing block */";

    slang::lexer lexer{test_string};
    std::vector<slang::token> tokens;

    std::optional<slang::token> t;
    while((t = lexer.next()).has_value())
    {
        tokens.push_back(*t);
    }

    ASSERT_EQ(tokens.size(), 2);

    EXPECT_EQ(tokens[0].s, "a");
    ASSERT_EQ(tokens[0].leading_comments.size(), 2);
    EXPECT_EQ(tokens[0].leading_comments[0].text, "/* leading block */");
    EXPECT_TRUE(tokens[0].leading_comments[0].is_block);
    EXPECT_EQ(tokens[0].leading_comments[1].text, "// leading line");
    EXPECT_FALSE(tokens[0].leading_comments[1].is_block);

    ASSERT_EQ(tokens[0].trailing_comments.size(), 1);
    EXPECT_EQ(tokens[0].trailing_comments[0].text, "// trailing line");
    EXPECT_FALSE(tokens[0].trailing_comments[0].is_block);

    EXPECT_EQ(tokens[1].s, "b");
    ASSERT_EQ(tokens[1].leading_comments.size(), 1);
    EXPECT_EQ(tokens[1].leading_comments[0].text, "/* leading block 2 */");
    EXPECT_TRUE(tokens[1].leading_comments[0].is_block);

    ASSERT_EQ(tokens[1].trailing_comments.size(), 1);
    EXPECT_EQ(tokens[1].trailing_comments[0].text, "/* trailing block */");
    EXPECT_TRUE(tokens[1].trailing_comments[0].is_block);
}

TEST(lexer, operators)
{
    constexpr auto TOKEN_COUNT = 20;    // token count in the following string.
    const std::string test_string =
      "+++++ --- <<< <> <<=+ > !%& + - %::=";

    slang::lexer lexer{test_string};
    std::vector<slang::token> tokens;

    std::optional<slang::token> t;
    while((t = lexer.next()).has_value())
    {
        tokens.push_back(*t);
    }
    EXPECT_TRUE(lexer.eof());

    EXPECT_EQ(tokens.size(), TOKEN_COUNT);
    if(tokens.size() != TOKEN_COUNT)
    {
        GTEST_SKIP();
    }

    EXPECT_EQ(tokens[0].s, "++");
    EXPECT_EQ(tokens[1].s, "++");
    EXPECT_EQ(tokens[2].s, "+");

    EXPECT_EQ(tokens[3].s, "--");
    EXPECT_EQ(tokens[4].s, "-");

    EXPECT_EQ(tokens[5].s, "<<");
    EXPECT_EQ(tokens[6].s, "<");

    EXPECT_EQ(tokens[7].s, "<");
    EXPECT_EQ(tokens[8].s, ">");

    EXPECT_EQ(tokens[9].s, "<<=");
    EXPECT_EQ(tokens[10].s, "+");

    EXPECT_EQ(tokens[11].s, ">");

    EXPECT_EQ(tokens[12].s, "!");
    EXPECT_EQ(tokens[13].s, "%");
    EXPECT_EQ(tokens[14].s, "&");

    EXPECT_EQ(tokens[15].s, "+");
    EXPECT_EQ(tokens[16].s, "-");

    EXPECT_EQ(tokens[17].s, "%");
    EXPECT_EQ(tokens[18].s, "::");
    EXPECT_EQ(tokens[19].s, "=");
}

TEST(lexer, delimiter_types)
{
    // Operators and punctuation carry the delimiter type, while
    // identifiers and literals keep their specific types.
    const std::string test_string = "let x: i32 = a + (b) [c];";

    slang::lexer lexer{test_string};
    std::vector<slang::token> tokens;

    std::optional<slang::token> t;
    while((t = lexer.next()).has_value())
    {
        tokens.push_back(*t);
    }
    EXPECT_TRUE(lexer.eof());

    // clang-format off
    const std::vector<std::pair<std::string_view, slang::token_type>> expected = {
      {"let", slang::token_type::identifier},
      {"x",   slang::token_type::identifier},
      {":",   slang::token_type::delimiter},
      {"i32", slang::token_type::identifier},
      {"=",   slang::token_type::delimiter},
      {"a",   slang::token_type::identifier},
      {"+",   slang::token_type::delimiter},
      {"(",   slang::token_type::delimiter},
      {"b",   slang::token_type::identifier},
      {")",   slang::token_type::delimiter},
      {"[",   slang::token_type::delimiter},
      {"c",   slang::token_type::identifier},
      {"]",   slang::token_type::delimiter},
      {";",   slang::token_type::delimiter}};
    // clang-format on

    ASSERT_EQ(tokens.size(), expected.size());
    if(tokens.size() != expected.size())
    {
        GTEST_SKIP();
    }

    for(std::size_t i = 0; i < tokens.size(); ++i)
    {
        EXPECT_EQ(tokens[i].s, std::string{expected[i].first})
          << "token " << i;
        EXPECT_EQ(tokens[i].type, expected[i].second)
          << "token " << i;
    }
}

TEST(lexer, int_literals)
{
    constexpr auto TOKEN_COUNT = 5;    // token count in the following string.
    const std::string test_string =
      "1 2 123 0x12 0xab34";    // NOTE integer literals are always unsigned.

    slang::lexer lexer{test_string};
    std::vector<slang::token> tokens;

    std::optional<slang::token> t;
    while((t = lexer.next()).has_value())
    {
        tokens.push_back(*t);
    }
    EXPECT_TRUE(lexer.eof());

    EXPECT_EQ(tokens.size(), TOKEN_COUNT);
    if(tokens.size() != TOKEN_COUNT)
    {
        GTEST_SKIP();
    }

    EXPECT_EQ(tokens[0].s, "1");
    EXPECT_EQ(tokens[0].type, slang::token_type::int_literal);
    EXPECT_TRUE(tokens[0].value.has_value());
    if(tokens[0].value)
    {
        EXPECT_EQ(std::get<std::int64_t>(tokens[0].value.value()), 1);    // NOLINT(bugprone-unchecked-optional-access)
    }

    EXPECT_EQ(tokens[1].s, "2");
    EXPECT_EQ(tokens[1].type, slang::token_type::int_literal);
    EXPECT_TRUE(tokens[1].value.has_value());
    if(tokens[1].value)
    {
        EXPECT_EQ(std::get<std::int64_t>(tokens[1].value.value()), 2);    // NOLINT(bugprone-unchecked-optional-access)
    }

    EXPECT_EQ(tokens[2].s, "123");
    EXPECT_EQ(tokens[2].type, slang::token_type::int_literal);
    EXPECT_TRUE(tokens[2].value.has_value());
    if(tokens[2].value)
    {
        EXPECT_EQ(std::get<std::int64_t>(tokens[2].value.value()), 123);    // NOLINT(bugprone-unchecked-optional-access)
    }

    EXPECT_EQ(tokens[3].s, "0x12");
    EXPECT_EQ(tokens[3].type, slang::token_type::int_literal);
    EXPECT_TRUE(tokens[3].value.has_value());
    if(tokens[3].value)
    {
        EXPECT_EQ(std::get<std::int64_t>(tokens[3].value.value()), 0x12);    // NOLINT(bugprone-unchecked-optional-access)
    }

    EXPECT_EQ(tokens[4].s, "0xab34");
    EXPECT_EQ(tokens[4].type, slang::token_type::int_literal);
    EXPECT_TRUE(tokens[4].value.has_value());
    if(tokens[4].value)
    {
        EXPECT_EQ(std::get<std::int64_t>(tokens[4].value.value()), 0xab34);    // NOLINT(bugprone-unchecked-optional-access)
    }
}

TEST(lexer, fp_literals)
{
    constexpr auto TOKEN_COUNT = 9;    // token count in the following string.
    const std::string test_string =
      "1. 2.23 12.3 12e7 12e-3 1.3E5 1.2e-8 1.2f32 3.141e-0f64";    // NOTE integer literals are always unsigned.

    slang::lexer lexer{test_string};
    std::vector<slang::token> tokens;

    std::optional<slang::token> t;
    while((t = lexer.next()).has_value())
    {
        tokens.push_back(*t);
    }
    EXPECT_TRUE(lexer.eof());

    EXPECT_EQ(tokens.size(), TOKEN_COUNT);
    if(tokens.size() != TOKEN_COUNT)
    {
        GTEST_SKIP();
    }

    EXPECT_EQ(tokens[0].s, "1.");
    EXPECT_EQ(tokens[0].type, slang::token_type::fp_literal);
    EXPECT_TRUE(tokens[0].value.has_value());
    if(tokens[0].value.has_value())
    {
        EXPECT_NEAR(std::get<double>(tokens[0].value.value()), 1., 1e-6);    // NOLINT(bugprone-unchecked-optional-access)
    }

    EXPECT_EQ(tokens[1].s, "2.23");
    EXPECT_EQ(tokens[1].type, slang::token_type::fp_literal);
    EXPECT_TRUE(tokens[1].value.has_value());
    if(tokens[1].value.has_value())
    {
        EXPECT_NEAR(std::get<double>(tokens[1].value.value()), 2.23, 1e-6);    // NOLINT(bugprone-unchecked-optional-access)
    }

    EXPECT_EQ(tokens[2].s, "12.3");
    EXPECT_EQ(tokens[2].type, slang::token_type::fp_literal);
    EXPECT_TRUE(tokens[2].value.has_value());
    if(tokens[2].value.has_value())
    {
        EXPECT_NEAR(std::get<double>(tokens[2].value.value()), 12.3, 1e-6);    // NOLINT(bugprone-unchecked-optional-access)
    }

    EXPECT_EQ(tokens[3].s, "12e7");
    EXPECT_EQ(tokens[3].type, slang::token_type::fp_literal);
    EXPECT_TRUE(tokens[3].value.has_value());
    if(tokens[3].value.has_value())
    {
        EXPECT_NEAR(std::get<double>(tokens[3].value.value()), 12e7, 1e-6);    // NOLINT(bugprone-unchecked-optional-access)
    }

    EXPECT_EQ(tokens[4].s, "12e-3");
    EXPECT_EQ(tokens[4].type, slang::token_type::fp_literal);
    EXPECT_TRUE(tokens[4].value.has_value());
    if(tokens[4].value.has_value())
    {
        EXPECT_NEAR(std::get<double>(tokens[4].value.value()), 12e-3, 1e-6);    // NOLINT(bugprone-unchecked-optional-access)
    }

    EXPECT_EQ(tokens[5].s, "1.3E5");
    EXPECT_EQ(tokens[5].type, slang::token_type::fp_literal);
    EXPECT_TRUE(tokens[5].value.has_value());
    if(tokens[5].value.has_value())    // NOLINT(readability-magic-numbers)
    {
        EXPECT_NEAR(std::get<double>(tokens[5].value.value()), 1.3E5, 1e-6);    // NOLINT(bugprone-unchecked-optional-access)
    }

    EXPECT_EQ(tokens[6].s, "1.2e-8");
    EXPECT_EQ(tokens[6].type, slang::token_type::fp_literal);
    EXPECT_TRUE(tokens[6].value.has_value());
    if(tokens[6].value.has_value())    // NOLINT(readability-magic-numbers)
    {
        EXPECT_NEAR(std::get<double>(tokens[6].value.value()), 1.2e-8, 1e-6);    // NOLINT(bugprone-unchecked-optional-access)
    }

    EXPECT_EQ(tokens[7].s, "1.2f32");
    EXPECT_EQ(tokens[7].type, slang::token_type::fp_literal);
    EXPECT_TRUE(tokens[7].value.has_value());
    if(tokens[7].value.has_value())    // NOLINT(readability-magic-numbers)
    {
        EXPECT_NEAR(std::get<double>(tokens[7].value.value()), 1.2, 1e-6);    // NOLINT(bugprone-unchecked-optional-access)
    }

    EXPECT_EQ(tokens[8].s, "3.141e-0f64");
    EXPECT_EQ(tokens[8].type, slang::token_type::fp_literal);
    EXPECT_TRUE(tokens[8].value.has_value());
    if(tokens[8].value.has_value())    // NOLINT(readability-magic-numbers)
    {
        EXPECT_NEAR(std::get<double>(tokens[8].value.value()), 3.141, 1e-6);    // NOLINT(bugprone-unchecked-optional-access)
    }
}

TEST(lexer, numeric_suffixes)
{
    constexpr auto TOKEN_COUNT = 3;    // token count in the following string.
    const std::string test_string =
      "1i8 2.2f32 12.3i16";    // NOTE integer literals are always unsigned.

    slang::lexer lexer{test_string};
    std::vector<slang::token> tokens;

    std::optional<slang::token> t;
    while((t = lexer.next()).has_value())
    {
        tokens.push_back(*t);
    }
    EXPECT_TRUE(lexer.eof());

    EXPECT_EQ(tokens.size(), TOKEN_COUNT);
    if(tokens.size() != TOKEN_COUNT)
    {
        GTEST_SKIP();
    }

    EXPECT_EQ(tokens[0].s, "1i8");
    EXPECT_EQ(tokens[0].type, slang::token_type::int_literal);
    EXPECT_TRUE(tokens[0].value.has_value());
    if(tokens[0].value.has_value())
    {
        EXPECT_EQ(std::get<std::int64_t>(tokens[0].value.value()), 1);    // NOLINT(bugprone-unchecked-optional-access)
        ASSERT_TRUE(tokens[0].suffix.has_value());
        EXPECT_EQ(tokens[0].suffix.value().ty, slang::suffix_type::integer);
        EXPECT_EQ(tokens[0].suffix.value().width, 8);
    }

    EXPECT_EQ(tokens[1].s, "2.2f32");
    EXPECT_EQ(tokens[1].type, slang::token_type::fp_literal);
    EXPECT_TRUE(tokens[1].value.has_value());
    if(tokens[1].value.has_value())
    {
        EXPECT_NEAR(std::get<double>(tokens[1].value.value()), 2.2, 1e-6);    // NOLINT(bugprone-unchecked-optional-access)
        ASSERT_TRUE(tokens[1].suffix.has_value());
        EXPECT_EQ(tokens[1].suffix.value().ty, slang::suffix_type::floating_point);
        EXPECT_EQ(tokens[1].suffix.value().width, 32);
    }

    EXPECT_EQ(tokens[2].s, "12.3i16");
    EXPECT_EQ(tokens[2].type, slang::token_type::fp_literal);
    EXPECT_TRUE(tokens[2].value.has_value());
    if(tokens[2].value.has_value())
    {
        EXPECT_NEAR(std::get<double>(tokens[2].value.value()), 12.3, 1e-6);    // NOLINT(bugprone-unchecked-optional-access)
        ASSERT_TRUE(tokens[2].suffix.has_value());
        EXPECT_EQ(tokens[2].suffix.value().ty, slang::suffix_type::integer);
        EXPECT_EQ(tokens[2].suffix.value().width, 16);
    }
}

TEST(lexer, invalid_numeric_suffixes)
{
    {
        const std::string test_string =
          "1i7";    // NOTE integer literals are always unsigned.

        slang::lexer lexer{test_string};
        std::vector<slang::token> tokens;

        EXPECT_THROW(lexer.next(), slang::lexical_error);
    }
    {
        const std::string test_string =
          "1f7";    // NOTE integer literals are always unsigned.

        slang::lexer lexer{test_string};
        std::vector<slang::token> tokens;

        EXPECT_THROW(lexer.next(), slang::lexical_error);
    }
    {
        const std::string test_string =
          "1f-";    // NOTE integer literals are always unsigned.

        slang::lexer lexer{test_string};
        std::vector<slang::token> tokens;

        EXPECT_THROW(lexer.next(), slang::lexical_error);
    }
    {
        const std::string test_string =
          "1fa";    // NOTE integer literals are always unsigned.

        slang::lexer lexer{test_string};
        std::vector<slang::token> tokens;

        EXPECT_THROW(lexer.next(), slang::lexical_error);
    }
    {
        const std::string test_string =
          "1f";    // NOTE integer literals are always unsigned.

        slang::lexer lexer{test_string};
        std::vector<slang::token> tokens;

        EXPECT_THROW(lexer.next(), slang::lexical_error);
    }
}

TEST(lexer, string_literals)
{
    constexpr auto TOKEN_COUNT = 6;    // token count in the following string.
    const std::string test_string =
      R"(a b "s t r i n g" "1.23" "123" c)";

    slang::lexer lexer{test_string};
    std::vector<slang::token> tokens;

    std::optional<slang::token> t;
    while((t = lexer.next()).has_value())
    {
        tokens.push_back(*t);
    }
    EXPECT_TRUE(lexer.eof());

    EXPECT_EQ(tokens.size(), TOKEN_COUNT);
    if(tokens.size() != TOKEN_COUNT)
    {
        GTEST_SKIP();
    }

    EXPECT_EQ(tokens[0].s, "a");
    EXPECT_EQ(tokens[0].type, slang::token_type::identifier);

    EXPECT_EQ(tokens[1].s, "b");
    EXPECT_EQ(tokens[1].type, slang::token_type::identifier);

    EXPECT_EQ(tokens[2].s, "\"s t r i n g\"");
    EXPECT_EQ(tokens[2].type, slang::token_type::str_literal);
    EXPECT_TRUE(tokens[2].value);
    if(tokens[2].value.has_value())
    {
        EXPECT_EQ(std::get<std::string>(tokens[2].value.value()), "s t r i n g");    // NOLINT(bugprone-unchecked-optional-access)
    }

    EXPECT_EQ(tokens[3].s, "\"1.23\"");
    EXPECT_EQ(tokens[3].type, slang::token_type::str_literal);
    EXPECT_TRUE(tokens[3].value);
    if(tokens[3].value.has_value())
    {
        EXPECT_EQ(std::get<std::string>(tokens[3].value.value()), "1.23");    // NOLINT(bugprone-unchecked-optional-access)
    }

    EXPECT_EQ(tokens[4].s, "\"123\"");
    EXPECT_EQ(tokens[4].type, slang::token_type::str_literal);
    EXPECT_TRUE(tokens[4].value);
    if(tokens[4].value.has_value())
    {
        EXPECT_EQ(std::get<std::string>(tokens[4].value.value()), "123");    // NOLINT(bugprone-unchecked-optional-access)
    }

    EXPECT_EQ(tokens[5].s, "c");
    EXPECT_EQ(tokens[5].type, slang::token_type::identifier);
}

TEST(lexer, fail_literals)
{
    slang::lexer lexer;
    std::vector<slang::token> tokens;
    std::optional<slang::token> t;

    // no tokens parsed.
    EXPECT_EQ(lexer.next(), std::nullopt);
    EXPECT_TRUE(lexer.eof());

    // invalid suffix
    lexer.set_input("1a");
    EXPECT_THROW(lexer.next(), slang::lexical_error);

    // invalid suffix
    lexer.set_input("1.2b");
    EXPECT_THROW(lexer.next(), slang::lexical_error);

    // missing terminating quote
    lexer.set_input("\"missing quote\n");
    EXPECT_THROW(lexer.next(), slang::lexical_error);

    // invalid suffix
    lexer.set_input("\"string\"s");
    EXPECT_THROW(lexer.next(), slang::lexical_error);
}

TEST(lexer, example_program)
{
    auto run = []()
    {
        const std::string test_string =
          "import std;\n"
          "\n"
          "fn main(args: str[]) -> i32\n"
          "{\n"
          "\tstd::print(\"Hello, World!\\n\");\n"
          "}";

        slang::lexer lexer{test_string};

        while(lexer.next().has_value())
        {
        }

        EXPECT_TRUE(lexer.eof());
    };

    EXPECT_NO_THROW(run());
}

}    // namespace
