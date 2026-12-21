/**
 * slang - a simple scripting language.
 *
 * Parser tests.
 *
 * \author Felix Lubbe
 * \copyright Copyright (c) 2026
 * \license Distributed under the MIT software license (see accompanying LICENSE.txt).
 */

#include <string>
#include <utility>
#include <variant>
#include <vector>

#include <gtest/gtest.h>

#include "compiler/lexer.h"
#include "compiler/parser.h"

namespace
{

TEST(parser, parse_token_stream)
{
    const std::string test_input =
      "fn add(a: i32, b: i32) -> i32\n"
      "{\n"
      "    return a + b;\n"
      "}";

    slang::token_stream stream{
      slang::lexer::lex(test_input)};
    EXPECT_FALSE(stream.empty());

    slang::parser parser;
    EXPECT_NO_THROW(parser.parse(stream));
    EXPECT_NE(parser.get_ast(), nullptr);
}

TEST(parser, parse_expression_token_stream)
{
    auto expression = slang::parser::parse_expression(
      slang::lexer::lex("1 + 2"));
    EXPECT_NE(expression, nullptr);
}

TEST(parser, parse_expression_token_stream_requires_full_consumption)
{
    EXPECT_THROW(
      slang::parser::parse_expression(slang::lexer::lex("1 + 2 3")),
      slang::syntax_error);
}

TEST(parser, parse_expression_token_stream_rejects_empty_input)
{
    EXPECT_THROW(
      slang::parser::parse_expression(slang::token_stream{}),
      slang::parser_error);
}

TEST(parser, parse_expression_token_stream_rejects_block)
{
    EXPECT_THROW(
      slang::parser::parse_expression(slang::lexer::lex("{ 1; }")),
      slang::syntax_error);
}

TEST(parser, parse_block_expression_token_stream)
{
    auto block = slang::parser::parse_block_expression(
      slang::lexer::lex("{ 1; }"));
    EXPECT_NE(block, nullptr);
}

TEST(parser, parse_block_expression_token_stream_requires_full_consumption)
{
    EXPECT_THROW(
      slang::parser::parse_block_expression(
        slang::lexer::lex("{ 1; } { 2; }")),
      slang::syntax_error);
}

TEST(parser, import_statement)
{
    {
        const std::string test_input =
          "import std;";

        slang::parser parser;
        EXPECT_NO_THROW(parser.parse(
          slang::lexer::lex(test_input)));
    }
    {
        const std::string test_input =
          "import a::b::c;";

        slang::parser parser;
        EXPECT_NO_THROW(parser.parse(
          slang::lexer::lex(test_input)));
    }
    {
        const std::string test_input =
          "import a";

        slang::parser parser;
        EXPECT_THROW(parser.parse(
                       slang::lexer::lex(test_input)),
                     slang::syntax_error);
    }
    {
        const std::string test_input =
          "import a.b;";

        slang::parser parser;
        EXPECT_THROW(parser.parse(
                       slang::lexer::lex(test_input)),
                     slang::syntax_error);
    }
    {
        const std::string test_input =
          "import a + b;";

        slang::parser parser;
        EXPECT_THROW(parser.parse(
                       slang::lexer::lex(test_input)),
                     slang::syntax_error);
    }
}

TEST(parser, function)
{
    {
        const std::string test_input =
          "fn f(s: str) -> i32 {}";

        slang::parser parser;
        EXPECT_NO_THROW(parser.parse(
          slang::lexer::lex(test_input)));
    }
    {
        const std::string test_input =
          "fn f(s: str, i: i32, f: f32) -> i32 {}";

        slang::parser parser;
        EXPECT_NO_THROW(parser.parse(
          slang::lexer::lex(test_input)));
    }
    {
        const std::string test_input =
          "fn f(s: str) -> i32 {a = b; c;}";

        slang::parser parser;
        EXPECT_NO_THROW(parser.parse(
          slang::lexer::lex(test_input)));
    }
    {
        const std::string test_input =
          "fn f() -> void {}\n"
          "fn g() -> void {}";

        slang::parser parser;
        EXPECT_NO_THROW(parser.parse(
          slang::lexer::lex(test_input)));
    }
    {
        const std::string test_input =
          "fn f() -> void\n"
          "{\n"
          " let a: i32;\n"
          " a = -23;\n"
          "}";

        slang::parser parser;
        EXPECT_NO_THROW(parser.parse(
          slang::lexer::lex(test_input)));
    }
    {
        // test incomplete definition.
        const std::string test_input =
          "fn f(s: ";

        slang::parser parser;
        EXPECT_THROW(parser.parse(
                       slang::lexer::lex(test_input)),
                     slang::syntax_error);
    }
    {
        // test incomplete definition.
        const std::string test_input =
          "fn f(s: str)";

        slang::parser parser;
        EXPECT_THROW(parser.parse(
                       slang::lexer::lex(test_input)),
                     slang::syntax_error);
    }
    {
        // test missing return type.
        const std::string test_input =
          "fn f(s: str) {}";

        slang::parser parser;
        EXPECT_THROW(parser.parse(
                       slang::lexer::lex(test_input)),
                     slang::syntax_error);
    }
    {
        // test missing/incomplete return type.
        const std::string test_input =
          "fn f(s: str) -> {}";

        slang::parser parser;
        EXPECT_THROW(parser.parse(
                       slang::lexer::lex(test_input)),
                     slang::syntax_error);
    }
    {
        // test incomplete function body.
        const std::string test_input =
          "fn f(s: str) -> i32 {";

        slang::parser parser;
        EXPECT_THROW(parser.parse(
                       slang::lexer::lex(test_input)),
                     slang::syntax_error);
    }
    {
        // test nested function definitions.
        const std::string test_input =
          "fn f(s: str) -> i32 { fn g() -> void {} }";

        slang::parser parser;
        EXPECT_THROW(parser.parse(
                       slang::lexer::lex(test_input)),
                     slang::syntax_error);
    }
}

TEST(parser, return_statement)
{
    {
        const std::string test_input =
          "import std;\n"
          "\n"
          "fn main(args: str[]) -> i32\n"
          "{\n"
          "\treturn 0;\n"
          "}";

        slang::parser parser;
        EXPECT_NO_THROW(parser.parse(
          slang::lexer::lex(test_input)));
    }
    {
        const std::string test_input =
          "import std;\n"
          "\n"
          "fn main(args: str[]) -> i32\n"
          "{\n"
          "\treturn +1234.5;\n"
          "}";

        slang::parser parser;
        EXPECT_NO_THROW(parser.parse(
          slang::lexer::lex(test_input)));
    }
    {
        const std::string test_input =
          "import std;\n"
          "\n"
          "fn main(args: str[]) -> i32\n"
          "{\n"
          "\treturn -1+2*3;\n"
          "}";

        slang::parser parser;
        EXPECT_NO_THROW(parser.parse(
          slang::lexer::lex(test_input)));
    }
    {
        const std::string test_input =
          "import std;\n"
          "\n"
          "fn main(args: str[]) -> i32\n"
          "{\n"
          "\treturn \"Test\";\n"
          "}";

        slang::parser parser;
        EXPECT_NO_THROW(parser.parse(
          slang::lexer::lex(test_input)));
    }
    {
        const std::string test_input =
          "import std;\n"
          "\n"
          "fn main(args: str[]) -> i32\n"
          "{\n"
          "\treturn 0\n"
          "}";

        slang::parser parser;
        EXPECT_THROW(parser.parse(
                       slang::lexer::lex(test_input)),
                     slang::syntax_error);
    }
    {
        const std::string test_input =
          "import std;\n"
          "\n"
          "fn main(args: str[]) -> i32\n"
          "{"
          "return 0";

        slang::parser parser;
        EXPECT_THROW(parser.parse(
                       slang::lexer::lex(test_input)),
                     slang::syntax_error);
    }
}

TEST(parser, operators)
{
    {
        const std::string test_input =
          "fn test() -> void {\n"
          "\tlet a: i32 = 1 + 1;\n"
          "}";

        slang::parser parser;
        ASSERT_NO_THROW(parser.parse(
          slang::lexer::lex(test_input)));

        // clang-format off
        const std::string expected =
          "TranslationUnit("
            "decls=("
              "Function("
                "prototype=Prototype("
                  "name=test, "
                  "return_type=TypeExpression("
                    "name=void, "
                    "namespaces=(), "
                    "array=false"
                  "), "
                  "args=()"
                "), "
                "body=Block("
                  "exprs=("  
                    "VariableDeclaration("
                      "name=a, "
                      "type=TypeExpression("
                        "name=i32, "
                        "namespaces=(), "
                        "array=false"
                      "), "
                      "expr=Binary("
                        "op=\"+\", "
                        "lhs=IntLiteral("
                          "value=1"
                        "), "
                        "rhs=IntLiteral("
                          "value=1"
                        ")"
                      ")"
                    ")"
                  ")"
                ")"
              ")"
            ")"
          ")";
        // clang-format on

        EXPECT_EQ(parser.get_ast()->to_string(), expected);
    }
    {
        const std::string test_input =
          "fn test() -> void {\n"
          "\tlet a: i32 = 2 * 1 + 1;\n"
          "}";

        slang::parser parser;
        ASSERT_NO_THROW(parser.parse(
          slang::lexer::lex(test_input)));

        // clang-format off
        const std::string expected = 
          "TranslationUnit("
            "decls=("
              "Function("
                "prototype=Prototype("
                  "name=test, "
                  "return_type=TypeExpression("
                    "name=void, "
                    "namespaces=(), "
                    "array=false"
                  "), "
                  "args=()"
                "), "
                "body=Block("
                  "exprs=("  
                    "VariableDeclaration("
                      "name=a, "
                      "type=TypeExpression("
                        "name=i32, "
                        "namespaces=(), "
                        "array=false"
                      "), "
                      "expr=Binary("
                        "op=\"+\", "
                        "lhs=Binary("
                          "op=\"*\", "
                          "lhs=IntLiteral("
                            "value=2"
                          "), "
                          "rhs=IntLiteral("
                            "value=1"
                          ")"
                        "), "
                        "rhs=IntLiteral("
                          "value=1"
                        ")"
                      ")"
                    ")"
                  ")"
                ")"
              ")"
            ")"
          ")";
        // clang-format on
        EXPECT_EQ(parser.get_ast()->to_string(), expected);
    }
    {
        const std::string test_input =
          "fn test() -> void {\n"
          "\tlet a: i32 = 2 + 1 * 1;\n"
          "}";

        slang::parser parser;
        ASSERT_NO_THROW(parser.parse(
          slang::lexer::lex(test_input)));

        // clang-format off
        const std::string expected = 
          "TranslationUnit("
            "decls=("
              "Function("
                "prototype=Prototype("
                  "name=test, "
                  "return_type=TypeExpression("
                    "name=void, "
                    "namespaces=(), "
                    "array=false"
                  "), "
                  "args=()"
                "), "
                "body=Block("
                  "exprs=("  
                    "VariableDeclaration("
                      "name=a, "
                      "type=TypeExpression("
                        "name=i32, "
                        "namespaces=(), "
                        "array=false"
                      "), "
                      "expr=Binary("
                        "op=\"+\", "
                        "lhs=IntLiteral("
                          "value=2"
                        "), "
                        "rhs=Binary("
                          "op=\"*\", "
                          "lhs=IntLiteral("
                            "value=1"
                          "), "
                          "rhs=IntLiteral("
                            "value=1"
                          ")"
                        ")"
                      ")"
                    ")"
                  ")"
                ")"
              ")"
            ")"
          ")";
        // clang-format on
        EXPECT_EQ(parser.get_ast()->to_string(), expected);
    }
    {
        const std::string test_input =
          "fn test() -> void {\n"
          "\tlet a: i32 = b = c = 1;"
          "}";

        slang::parser parser;
        ASSERT_NO_THROW(parser.parse(
          slang::lexer::lex(test_input)));

        // clang-format off
        const std::string expected = 
          "TranslationUnit("
            "decls=("
              "Function("
                "prototype=Prototype("
                  "name=test, "
                  "return_type=TypeExpression("
                    "name=void, "
                    "namespaces=(), "
                    "array=false"
                  "), "
                  "args=()"
                "), "
                "body=Block("
                  "exprs=("  
                    "VariableDeclaration("
                      "name=a, "
                      "type=TypeExpression("
                        "name=i32, "
                        "namespaces=(), "
                        "array=false"
                      "), "
                      "expr=Assign("
                        "op=\"=\", "
                        "lhs=VariableReference("
                          "name=b"
                        "), "
                        "rhs=Assign("
                          "op=\"=\", "
                          "lhs=VariableReference("
                            "name=c"
                          "), "
                          "rhs=IntLiteral("
                            "value=1"
                          ")"
                        ")"
                      ")"
                    ")"
                  ")"
                ")"
              ")"
            ")"
          ")";
        // clang-format on
        EXPECT_EQ(parser.get_ast()->to_string(), expected);
    }
    {
        const std::string test_input =
          "fn test() -> void {\n"
          "\tlet a: i32 = 1 + b * (c = 3 = 4) / 5 & 6;"
          "}";

        slang::parser parser;
        EXPECT_NO_THROW(parser.parse(
          slang::lexer::lex(test_input)));
    }
    {
        const std::string test_input =
          "fn test() -> void {\n"
          "\tlet s: i32 = ++a * --b;\n"
          "\tlet t: i32 = a++ * b--;\n"
          "}";

        slang::parser parser;
        EXPECT_NO_THROW(parser.parse(
          slang::lexer::lex(test_input)));

        // clang-format off
        const std::string expected =
          "TranslationUnit("
            "decls=("
              "Function("
                "prototype=Prototype("
                  "name=test, "
                  "return_type=TypeExpression("
                    "name=void, "
                    "namespaces=(), "
                    "array=false"
                  "), "
                  "args=()"
                "), "
                "body=Block("
                  "exprs=("  
                    "VariableDeclaration("
                      "name=s, "
                      "type=TypeExpression("
                        "name=i32, "
                        "namespaces=(), "
                        "array=false"
                      "), "
                      "expr=Binary("
                        "op=\"*\", "
                        "lhs=Unary(op=\"++\", "
                        "operand=VariableReference("
                          "name=a"
                        ")"
                      "), "
                      "rhs=Unary("
                        "op=\"--\", "
                          "operand=VariableReference("
                            "name=b"
                          ")"
                        ")"
                      ")"
                    "), "
                    "VariableDeclaration("
                      "name=t, "
                      "type=TypeExpression("
                        "name=i32, "
                        "namespaces=(), "
                        "array=false"
                      "), "
                      "expr=Binary("
                        "op=\"*\", "
                        "lhs=Postfix("
                          "expr=VariableReference("
                            "name=a"
                          "), "
                          "op=\"++\""
                        "), "
                        "rhs=Postfix("
                          "expr=VariableReference("
                            "name=b"
                          "), "
                          "op=\"--\""
                        ")"
                      ")"
                    ")"
                  ")"
                ")"
              ")"
            ")"
          ")";
        // clang-format on

        EXPECT_EQ(parser.get_ast()->to_string(), expected);
    }
}

TEST(parser, hello_world)
{
    const std::string test_input =
      "import std;\n"
      "\n"
      "fn main(args: str[]) -> i32\n"
      "{\n"
      "\tstd::print(\"Hello, World!\\n\");\n"
      "}";

    slang::parser parser;
    EXPECT_NO_THROW(parser.parse(
      slang::lexer::lex(test_input)));
}

TEST(parser, function_call)
{
    {
        const std::string test_input =
          "fn main(args: str[]) -> i32\n"
          "{\n"
          " return add(+4, -5) + mul(-7, add(1,-2));\n"
          "}";

        slang::parser parser;
        EXPECT_NO_THROW(parser.parse(
          slang::lexer::lex(test_input)));
    }
    {
        const std::string test_input =
          "fn main(args: str[]) -> i32\n"
          "{\n"
          " return add(sub(2, 3+4.3), 5) + mul(7, add(1,2));\n"
          "}";

        slang::parser parser;
        EXPECT_NO_THROW(parser.parse(
          slang::lexer::lex(test_input)));
    }
    {
        const std::string test_input =
          "fn main(args: str[]) -> i32\n"
          "{\n"
          " return add(+4, *5) + mul(-7, add(1,-2));\n"
          "}";

        slang::parser parser;
        EXPECT_THROW(parser.parse(
                       slang::lexer::lex(test_input)),
                     slang::syntax_error);
    }
}

TEST(parser, if_statement)
{
    {
        const std::string test_input =
          "import std;\n"
          "\n"
          "fn main(args: str[]) -> i32\n"
          "{\n"
          " if 1 == 2\n"
          " {\n"
          "  std::print(\"Hello, World!\\n\");\n"
          " }\n"
          "}";

        slang::parser parser;
        EXPECT_NO_THROW(parser.parse(
          slang::lexer::lex(test_input)));
    }
    {
        const std::string test_input =
          "import std;\n"
          "\n"
          "fn main(args: str[]) -> i32\n"
          "{\n"
          " if 1 == 2\n"
          " {\n"
          "  std::print(\"Hello, World!\\n\");\n"
          " }\n"
          " let a: i32 = 0;\n"
          "}";

        slang::parser parser;
        EXPECT_NO_THROW(parser.parse(
          slang::lexer::lex(test_input)));
    }
}

TEST(parser, if_else_statement)
{
    const std::string test_input =
      "import std;\n"
      "\n"
      "fn main(args: str[]) -> i32\n"
      "{\n"
      " if 1 == 2\n"
      " {\n"
      "  std::print(\"Hello, World!\\n\");\n"
      " }\n"
      " else\n"
      " {\n"
      "  std::print(\"!dlroW ,olleH\\n\");\n"
      " }\n"
      "}";

    slang::parser parser;
    EXPECT_NO_THROW(parser.parse(
      slang::lexer::lex(test_input)));
}

TEST(parser, if_elseif_statement)
{
    const std::string test_input =
      "import std;\n"
      "\n"
      "fn main(args: str[]) -> i32\n"
      "{\n"
      " if 1 == 2 && 3 != 3\n"
      " {\n"
      "  std::print(\"Hello, World!\\n\");\n"
      " }\n"
      " else if 1 + 2 == 3\n"
      " {\n"
      "  std::print(\"!dlroW ,olleH\\n\");\n"
      " }\n"
      "}";

    slang::parser parser;
    EXPECT_NO_THROW(parser.parse(
      slang::lexer::lex(test_input)));
}

TEST(parser, while_statement)
{
    const std::string test_input =
      "import std;\n"
      "\n"
      "fn main(args: str[]) -> i32\n"
      "{\n"
      " while 1 == 2 || 3\n"
      " {\n"
      "  std::print(\"Hello, World!\\n\");\n"
      " }\n"
      "}";

    slang::parser parser;
    EXPECT_NO_THROW(parser.parse(
      slang::lexer::lex(test_input)));
}

TEST(parser, while_if_break_statement)
{
    const std::string test_input =
      "import std;\n"
      "\n"
      "fn main(args: str[]) -> i32\n"
      "{\n"
      " while 1 == 2 || 3\n"
      " {\n"
      "  if 0\n"
      "  {\n"
      "   break;\n"
      "  }\n"
      "  std::print(\"Hello, World!\\n\");\n"
      " }\n"
      "}";

    slang::parser parser;
    EXPECT_NO_THROW(parser.parse(
      slang::lexer::lex(test_input)));
}

TEST(parser, while_if_continue_statement)
{
    const std::string test_input =
      "import std;\n"
      "\n"
      "fn main(args: str[]) -> i32\n"
      "{\n"
      " while 1 == 2 || 3\n"
      " {\n"
      "  if 1 - 1\n"
      "  {\n"
      "   continue;\n"
      "  }\n"
      "  std::print(\"Hello, World!\\n\");\n"
      " }\n"
      "}";

    slang::parser parser;
    EXPECT_NO_THROW(parser.parse(
      slang::lexer::lex(test_input)));
}

TEST(parser, variable_declaration)
{
    {
        const std::string test_input =
          "import std;\n"
          "\n"
          "const k : i32 = 3;\n"
          "\n"
          "fn main(args: str[]) -> i32\n"
          "{\n"
          " let a : f32;\n"
          " let b : f32 = 2*a;"
          "}";

        slang::parser parser;
        EXPECT_NO_THROW(parser.parse(
          slang::lexer::lex(test_input)));
    }
    {
        const std::string test_input =
          "fn f() -> void\n"
          "{\n"
          " let b: i32[] = [1, 2];\n"
          "}";

        slang::parser parser;
        ASSERT_NO_THROW(parser.parse(
          slang::lexer::lex(test_input)));

        // clang-format off
        const std::string expected =
          "TranslationUnit("
            "decls=("
              "Function("
                "prototype=Prototype("
                  "name=f, "
                  "return_type=TypeExpression("
                    "name=void, "
                    "namespaces=(), "
                    "array=false"
                  "), "
                  "args=()"
                "), "
                "body=Block("
                  "exprs=("
                    "VariableDeclaration("
                      "name=b, "
                      "type=TypeExpression("
                        "name=i32, "
                        "namespaces=(), "
                        "array=true"
                      "), "
                      "expr=ArrayInitializer("
                        "exprs=("
                          "IntLiteral("
                            "value=1"
                          "), "
                          "IntLiteral("
                            "value=2"
                          ")"
                        ")"
                      ")"
                    ")"
                  ")"
                ")"
              ")"
            ")"
          ")";
        // clang-format on

        EXPECT_EQ(parser.get_ast()->to_string(), expected);
    }
    {
        const std::string test_input =
          "let 1: i32 = 2;";    // non-identifier as name.

        slang::parser parser;
        EXPECT_THROW(parser.parse(
                       slang::lexer::lex(test_input)),
                     slang::syntax_error);
    }
    {
        const std::string test_input =
          "let if: i32 = 2;";    // keyword as name.

        slang::parser parser;
        EXPECT_THROW(parser.parse(
                       slang::lexer::lex(test_input)),
                     slang::syntax_error);
    }
    {
        const std::string test_input =
          "let i: i32 = 2";    // missing semicolon.

        slang::parser parser;
        EXPECT_THROW(parser.parse(
                       slang::lexer::lex(test_input)),
                     slang::syntax_error);
    }
}

TEST(parser, explicit_cast)
{
    const std::string test_input =
      "fn test() -> void {\n"
      "\tlet k: i32 = 3.0 as i32;\n"
      "}";

    slang::parser parser;
    ASSERT_NO_THROW(parser.parse(
      slang::lexer::lex(test_input)));

    // clang-format off
    const std::string expected =
      "TranslationUnit("
        "decls=("
          "Function("
            "prototype=Prototype("
              "name=test, "
              "return_type=TypeExpression("
                "name=void, "
                "namespaces=(), "
                "array=false"
              "), "
              "args=()"
            "), "
            "body=Block("
              "exprs=("  
                "VariableDeclaration("
                  "name=k, "
                  "type=TypeExpression("
                    "name=i32, "
                    "namespaces=(), "
                    "array=false"
                  "), "
                  "expr=TypeCast("
                    "target_type=TypeExpression("
                     "name=i32, "
                     "namespaces=(), "
                     "array=false"
                    "), "
                    "expr=FloatLiteral("
                      "value=3"
                    ")"
                  ")"
                ")"
              ")"
            ")"
          ")"
        ")"
      ")";
    // clang-format on

    EXPECT_EQ(parser.get_ast()->to_string(), expected);
}

TEST(parser, struct_definition)
{
    {
        const std::string test_input =
          "struct S\n"
          "{\n"
          " a: i32,\n"
          " b: f32\n"
          "};";

        slang::parser parser;
        EXPECT_NO_THROW(parser.parse(
          slang::lexer::lex(test_input)));
    }
    {
        const std::string test_input =
          "struct S\n"
          "{\n"
          " a: i32,\n"
          " b: f32\n"
          "}";

        slang::parser parser;
        EXPECT_THROW(parser.parse(
                       slang::lexer::lex(test_input)),
                     slang::syntax_error);
    }
    {
        const std::string test_input =
          "struct S\n"
          "{\n"
          "};\n"
          "fn f() -> void\n"
          "{\n"
          "}";

        slang::parser parser;
        EXPECT_NO_THROW(parser.parse(
          slang::lexer::lex(test_input)));
    }
    {
        const std::string test_input =
          "fn f(i: f32) -> void\n"
          "{\n"
          " struct S{};\n"
          "}\n";

        slang::parser parser;
        EXPECT_THROW(parser.parse(
                       slang::lexer::lex(test_input)),
                     slang::syntax_error);
    }
}

TEST(parser, struct_initialization)
{
    {
        const std::string test_input =
          "struct S\n"
          "{\n"
          " a: i32\n"
          "};\n"
          "fn f() -> void {\n"
          " let s1: S = S{123};\n"
          " let s2: S = S{a: 124, b: 2};\n"
          "}";

        slang::parser parser;
        EXPECT_NO_THROW(parser.parse(
          slang::lexer::lex(test_input)));
    }
    {
        const std::string test_input =
          "struct S\n"
          "{\n"
          " a: i32\n"
          "};\n"
          "let s1: S = S{123, a: 2};\n";

        slang::parser parser;
        EXPECT_THROW(parser.parse(
                       slang::lexer::lex(test_input)),
                     slang::syntax_error);
    }
    {
        const std::string test_input =
          "struct S\n"
          "{\n"
          " a: i32\n"
          "};\n"
          "let s1: S = S{a: 123, 2};\n";

        slang::parser parser;
        EXPECT_THROW(parser.parse(
                       slang::lexer::lex(test_input)),
                     slang::syntax_error);
    }
}

TEST(parser, struct_member_access)
{
    {
        const std::string test_input =
          "fn test() -> void {\n"
          " let s1: i32 = s.a;\n"
          "}";

        slang::parser parser;
        ASSERT_NO_THROW(parser.parse(
          slang::lexer::lex(test_input)));

        // clang-format off
        const std::string expected =
          "TranslationUnit("
            "decls=("
              "Function("
                "prototype=Prototype("
                  "name=test, "
                  "return_type=TypeExpression("
                    "name=void, "
                    "namespaces=(), "
                    "array=false"
                  "), "
                  "args=()"
                "), "
                "body=Block("
                  "exprs=("  
                    "VariableDeclaration("
                      "name=s1, "
                      "type=TypeExpression("
                        "name=i32, "
                        "namespaces=(), "
                        "array=false"
                      "), "
                      "expr=Access("
                        "lhs=VariableReference("
                          "name=s"
                        "), "
                        "rhs=VariableReference("
                          "name=a"
                        ")"
                      ")"
                    ")"
                  ")"
                ")"
              ")"
            ")"
          ")";
        // clang-format on

        EXPECT_EQ(parser.get_ast()->to_string(), expected);
    }
    {
        const std::string test_input =
          "fn test() -> void {\n"
          " let s1: i32 = s.a.b;\n"
          "}";

        slang::parser parser;
        ASSERT_NO_THROW(parser.parse(
          slang::lexer::lex(test_input)));

        // clang-format off
        const std::string expected =
          "TranslationUnit("
            "decls=("
              "Function("
                "prototype=Prototype("
                  "name=test, "
                  "return_type=TypeExpression("
                    "name=void, "
                    "namespaces=(), "
                    "array=false"
                  "), "
                  "args=()"
                "), "
                "body=Block("
                  "exprs=("  
                    "VariableDeclaration("
                      "name=s1, "
                      "type=TypeExpression("
                        "name=i32, "
                        "namespaces=(), "
                        "array=false"
                      "), "
                      "expr=Access("
                        "lhs=Access("
                          "lhs=VariableReference("
                            "name=s"
                          "), "
                          "rhs=VariableReference("
                            "name=a"
                          ")"
                        "), "
                        "rhs=VariableReference("
                          "name=b"
                        ")"
                      ")"
                    ")"
                  ")"
                ")"
              ")"
            ")"
          ")";
        // clang-format on

        EXPECT_EQ(parser.get_ast()->to_string(), expected);
    }
    {
        const std::string test_input =
          "fn test() -> void {\n"
          " let s1: i32 = s.a.b + t.c;\n"
          "}";

        slang::parser parser;
        EXPECT_NO_THROW(parser.parse(
          slang::lexer::lex(test_input)));
    }
    {
        const std::string test_input =
          "let s1: i32 = s..c;";

        slang::parser parser;
        EXPECT_THROW(parser.parse(
                       slang::lexer::lex(test_input)),
                     slang::lexical_error);
    }
}

TEST(parser, parenthesized_member_access)
{
    {
        const std::string test_input =
          "fn test() -> void {\n"
          " let s1: i32 = (p).a;\n"
          "}";

        slang::parser parser;
        ASSERT_NO_THROW(parser.parse(
          slang::lexer::lex(test_input)));

        // clang-format off
        const std::string expected =
          "TranslationUnit("
            "decls=("
              "Function("
                "prototype=Prototype("
                  "name=test, "
                  "return_type=TypeExpression("
                    "name=void, "
                    "namespaces=(), "
                    "array=false"
                  "), "
                  "args=()"
                "), "
                "body=Block("
                  "exprs=("
                    "VariableDeclaration("
                      "name=s1, "
                      "type=TypeExpression("
                        "name=i32, "
                        "namespaces=(), "
                        "array=false"
                      "), "
                      "expr=Access("
                        "lhs=VariableReference("
                          "name=p"
                        "), "
                        "rhs=VariableReference("
                          "name=a"
                        ")"
                      ")"
                    ")"
                  ")"
                ")"
              ")"
            ")"
          ")";
        // clang-format on

        EXPECT_EQ(parser.get_ast()->to_string(), expected);
    }
    {
        const std::string test_input =
          "fn test() -> void {\n"
          " let s1: i32 = ((p)).a;\n"
          "}";

        slang::parser parser;
        ASSERT_NO_THROW(parser.parse(
          slang::lexer::lex(test_input)));

        // clang-format off
        const std::string expected =
          "TranslationUnit("
            "decls=("
              "Function("
                "prototype=Prototype("
                  "name=test, "
                  "return_type=TypeExpression("
                    "name=void, "
                    "namespaces=(), "
                    "array=false"
                  "), "
                  "args=()"
                "), "
                "body=Block("
                  "exprs=("
                    "VariableDeclaration("
                      "name=s1, "
                      "type=TypeExpression("
                        "name=i32, "
                        "namespaces=(), "
                        "array=false"
                      "), "
                      "expr=Access("
                        "lhs=VariableReference("
                          "name=p"
                        "), "
                        "rhs=VariableReference("
                          "name=a"
                        ")"
                      ")"
                    ")"
                  ")"
                ")"
              ")"
            ")"
          ")";
        // clang-format on

        EXPECT_EQ(parser.get_ast()->to_string(), expected);
    }
    {
        const std::string test_input =
          "fn test() -> void {\n"
          " (p).b = 13;\n"
          "}";

        slang::parser parser;
        ASSERT_NO_THROW(parser.parse(
          slang::lexer::lex(test_input)));

        // clang-format off
        const std::string expected =
          "TranslationUnit("
            "decls=("
              "Function("
                "prototype=Prototype("
                  "name=test, "
                  "return_type=TypeExpression("
                    "name=void, "
                    "namespaces=(), "
                    "array=false"
                  "), "
                  "args=()"
                "), "
                "body=Block("
                  "exprs=("
                    "ExpressionStatement("
                      "expr=Assign("
                        "op=\"=\", "
                        "lhs=Access("
                          "lhs=VariableReference("
                            "name=p"
                          "), "
                          "rhs=VariableReference("
                            "name=b"
                          ")"
                        "), "
                        "rhs=IntLiteral("
                          "value=13"
                        ")"
                      ")"
                    ")"
                  ")"
                ")"
              ")"
            ")"
          ")";
        // clang-format on

        EXPECT_EQ(parser.get_ast()->to_string(), expected);
    }
    {
        const std::string test_input =
          "fn test() -> void {\n"
          " ((p)).b = 13;\n"
          "}";

        slang::parser parser;
        ASSERT_NO_THROW(parser.parse(
          slang::lexer::lex(test_input)));

        // clang-format off
        const std::string expected =
          "TranslationUnit("
            "decls=("
              "Function("
                "prototype=Prototype("
                  "name=test, "
                  "return_type=TypeExpression("
                    "name=void, "
                    "namespaces=(), "
                    "array=false"
                  "), "
                  "args=()"
                "), "
                "body=Block("
                  "exprs=("
                    "ExpressionStatement("
                      "expr=Assign("
                        "op=\"=\", "
                        "lhs=Access("
                          "lhs=VariableReference("
                            "name=p"
                          "), "
                          "rhs=VariableReference("
                            "name=b"
                          ")"
                        "), "
                        "rhs=IntLiteral("
                          "value=13"
                        ")"
                      ")"
                    ")"
                  ")"
                ")"
              ")"
            ")"
          ")";
        // clang-format on

        EXPECT_EQ(parser.get_ast()->to_string(), expected);
    }
    {
        // The '{' of the block must not be misinterpreted as a struct
        // initializer for the member name.
        const std::string test_input =
          "fn test() -> void {\n"
          " if ((p)).a\n"
          " {\n"
          "  let x: i32 = 1;\n"
          " }\n"
          "}";

        slang::parser parser;
        EXPECT_NO_THROW(parser.parse(
          slang::lexer::lex(test_input)));
    }
    {
        const std::string test_input =
          "fn test() -> void {\n"
          " while ((p)).a\n"
          " {\n"
          "  break;\n"
          " }\n"
          "}";

        slang::parser parser;
        EXPECT_NO_THROW(parser.parse(
          slang::lexer::lex(test_input)));
    }
    {
        // The member of a parenthesized access must be an identifier.
        const std::string test_input =
          "fn test() -> void {\n"
          " (p).;\n"
          "}";

        slang::parser parser;
        EXPECT_THROW(parser.parse(
                       slang::lexer::lex(test_input)),
                     slang::syntax_error);
    }
    {
        // Subscripts chain onto parenthesized accesses, also inside
        // control-flow conditions.
        const std::string test_input =
          "fn test() -> void {\n"
          " if (p).a[0] > 0\n"
          " {\n"
          "  let x: i32 = 1;\n"
          " }\n"
          "}";

        slang::parser parser;
        EXPECT_NO_THROW(parser.parse(
          slang::lexer::lex(test_input)));
    }
}

TEST(parser, optional_condition_parentheses)
{
    {
        // A bare identifier condition: the '{' starts the block.
        const std::string test_input =
          "fn test() -> void {\n"
          " if x\n"
          " {\n"
          "  let y: i32 = 1;\n"
          " }\n"
          "}";

        slang::parser parser;
        ASSERT_NO_THROW(parser.parse(
          slang::lexer::lex(test_input)));

        // clang-format off
        const std::string expected =
          "TranslationUnit("
            "decls=("
              "Function("
                "prototype=Prototype("
                  "name=test, "
                  "return_type=TypeExpression("
                    "name=void, "
                    "namespaces=(), "
                    "array=false"
                  "), "
                  "args=()"
                "), "
                "body=Block("
                  "exprs=("
                    "If("
                      "condition=VariableReference("
                        "name=x"
                      "), "
                      "if_block=Block("
                        "exprs=("
                          "VariableDeclaration("
                            "name=y, "
                            "type=TypeExpression("
                              "name=i32, "
                              "namespaces=(), "
                              "array=false"
                            "), "
                            "expr=IntLiteral("
                              "value=1"
                            ")"
                          ")"
                        ")"
                      "), "
                      "else_block=<none>"
                    ")"
                  ")"
                ")"
              ")"
            ")"
          ")";
        // clang-format on

        EXPECT_EQ(parser.get_ast()->to_string(), expected);
    }
    {
        // Parentheses remain valid. They are transparent in the AST, so
        // `if (x)` must parse to the same AST as bare `if x`.
        const std::string test_input =
          "fn test() -> void {\n"
          " if (x)\n"
          " {\n"
          "  let y: i32 = 1;\n"
          " }\n"
          "}";

        slang::parser parser;
        ASSERT_NO_THROW(parser.parse(
          slang::lexer::lex(test_input)));

        // clang-format off
        const std::string expected =
          "TranslationUnit("
            "decls=("
              "Function("
                "prototype=Prototype("
                  "name=test, "
                  "return_type=TypeExpression("
                    "name=void, "
                    "namespaces=(), "
                    "array=false"
                  "), "
                  "args=()"
                "), "
                "body=Block("
                  "exprs=("
                    "If("
                      "condition=VariableReference("
                        "name=x"
                      "), "
                      "if_block=Block("
                        "exprs=("
                          "VariableDeclaration("
                            "name=y, "
                            "type=TypeExpression("
                              "name=i32, "
                              "namespaces=(), "
                              "array=false"
                            "), "
                            "expr=IntLiteral("
                              "value=1"
                            ")"
                          ")"
                        ")"
                      "), "
                      "else_block=<none>"
                    ")"
                  ")"
                ")"
              ")"
            ")"
          ")";
        // clang-format on

        EXPECT_EQ(parser.get_ast()->to_string(), expected);
    }
    {
        // A comparison condition without parentheses.
        const std::string test_input =
          "fn test() -> void {\n"
          " while x < n\n"
          " {\n"
          "  break;\n"
          " }\n"
          "}";

        slang::parser parser;
        EXPECT_NO_THROW(parser.parse(
          slang::lexer::lex(test_input)));
    }
    {
        // An else-if chain without parentheses.
        const std::string test_input =
          "fn test() -> void {\n"
          " if x\n"
          " {\n"
          "  let y: i32 = 1;\n"
          " }\n"
          " else if y\n"
          " {\n"
          "  let z: i32 = 2;\n"
          " }\n"
          " else\n"
          " {\n"
          "  let w: i32 = 3;\n"
          " }\n"
          "}";

        slang::parser parser;
        EXPECT_NO_THROW(parser.parse(
          slang::lexer::lex(test_input)));
    }
    {
        // A struct initializer at the top level of the condition is
        // rejected (it must be surrounded by parentheses).
        const std::string test_input =
          "fn test() -> void {\n"
          " if S { a: 1 }\n"
          " {\n"
          "  let y: i32 = 1;\n"
          " }\n"
          "}";

        slang::parser parser;
        EXPECT_THROW(parser.parse(
                       slang::lexer::lex(test_input)),
                     slang::syntax_error);
    }
    {
        // A struct initializer surrounded by parentheses is allowed.
        const std::string test_input =
          "fn test() -> void {\n"
          " if (S { a: 1 }).a > 0\n"
          " {\n"
          "  let y: i32 = 1;\n"
          " }\n"
          "}";

        slang::parser parser;
        EXPECT_NO_THROW(parser.parse(
          slang::lexer::lex(test_input)));
    }
}

// Postfix chains (member access, subscripts, postfix operators) on
// parenthesised primaries associate like those on identifier primaries.
TEST(parser, postfix_chain_association)
{
    // Each pair of inputs must produce the same AST.
    const std::vector<std::pair<std::string, std::string>> cases =
      {
        // Subscript on a parenthesised access chain.
        {"fn test() -> void {\n p.a[0] = 1;\n}",
         "fn test() -> void {\n (p).a[0] = 1;\n}"},
        // Field access binds tighter than unary `!`.
        {"fn test() -> void {\n let x: i32 = !q.a;\n}",
         "fn test() -> void {\n let x: i32 = !((q)).a;\n}"},
        // Postfix increment.
        {"fn test() -> void {\n p.a++;\n}",
         "fn test() -> void {\n (p).a++;\n}"},
        // Chain continues after a subscript.
        {"fn test() -> void {\n let x: i32 = x[0].a;\n}",
         "fn test() -> void {\n let x: i32 = (x)[0].a;\n}"},
    };

    for(const auto& [lhs, rhs]: cases)
    {
        slang::parser lhs_parser;
        ASSERT_NO_THROW(lhs_parser.parse(
          slang::lexer::lex(lhs)));
        slang::parser rhs_parser;
        ASSERT_NO_THROW(rhs_parser.parse(
          slang::lexer::lex(rhs)));

        EXPECT_EQ(lhs_parser.get_ast()->to_string(),
                  rhs_parser.get_ast()->to_string());
    }
}

// Keywords are rejected in expression position instead of becoming
// references to unresolvable variables.
TEST(parser, keyword_rejection)
{
    {
        // Keywords cannot start an expression.
        const std::vector<std::string> inputs =
          {
            "fn test() -> void {\n if return { }\n}",
            "fn test() -> void {\n let x: i32 = 1 + let;\n}",
            "fn test() -> void {\n let x: i32 = std::if;\n}",
        };

        for(const auto& input: inputs)
        {
            slang::parser parser;
            EXPECT_THROW(parser.parse(
                           slang::lexer::lex(input)),
                         slang::syntax_error);
        }
    }
    {
        // All builtin type names are keywords: they cannot be used as
        // identifiers.
        const std::vector<std::string> inputs =
          {
            "fn test() -> void {\n let i32: i32 = 1;\n}",
            "fn test() -> void {\n let i64: i64 = 1i64;\n}",
            "fn test() -> void {\n let f64: f64 = 1.0;\n}",
        };

        for(const auto& input: inputs)
        {
            slang::parser parser;
            EXPECT_THROW(parser.parse(
                           slang::lexer::lex(input)),
                         slang::syntax_error);
        }
    }
    {
        // ... but remain usable as types.
        const std::string test_input =
          "fn test() -> void {\n"
          " let x: i8 = 1i8;\n"
          " let y: i16 = 1i16;\n"
          " let z: f64 = 1.0;\n"
          "}";

        slang::parser parser;
        EXPECT_NO_THROW(parser.parse(
          slang::lexer::lex(test_input)));
    }
}

// `::` is namespace access, not a binary operator: `(expr)::name` is a
// syntax error.
TEST(parser, qualified_access_not_binop)
{
    const std::string test_input =
      "struct a {\n"
      " b: i32\n"
      "};\n"
      "fn test() -> void {\n"
      " let p: a = a { b: 1 };\n"
      " let x: i32 = (p.b)::c;\n"
      "}";

    slang::parser parser;
    EXPECT_THROW(parser.parse(
                   slang::lexer::lex(test_input)),
                 slang::syntax_error);
}

// An unterminated block reports the missing '}'.
TEST(parser, unterminated_block)
{
    const std::string test_input =
      "fn test() -> i32 {\n"
      " let x: i32 = 1;\n"
      " return x;\n";

    slang::parser parser;
    EXPECT_THROW(parser.parse(
                   slang::lexer::lex(test_input)),
                 slang::syntax_error);
}

// Empty array initializers '[]' and trailing commas parse.
TEST(parser, empty_array_initializer)
{
    {
        const std::string test_input =
          "fn test() -> void {\n"
          " let x: i32[] = [];\n"
          "}";

        slang::parser parser;
        EXPECT_NO_THROW(parser.parse(
          slang::lexer::lex(test_input)));
    }
    {
        const std::string test_input =
          "fn test() -> void {\n"
          " let x: i32[] = [1, 2, 3,];\n"
          "}";

        slang::parser parser;
        EXPECT_NO_THROW(parser.parse(
          slang::lexer::lex(test_input)));
    }
}

TEST(parser, trailing_commas)
{
    // Trailing commas are allowed in delimited lists (cf. Rust):
    // array literals, struct initializers, call arguments, function
    // parameter lists and struct definitions.
    const std::string test_input =
      "struct S {\n"
      " a: i32\n"
      "};\n"
      "fn test(a: i32, b: i32,) -> i32\n"
      "{\n"
      " let arr: i32[] = [1, 2, 3,];\n"
      " let s: S = S {\n"
      "  a: 1,\n"
      " };\n"
      " return test(1, 2,);\n"
      "}";

    slang::parser parser;
    EXPECT_NO_THROW(parser.parse(
      slang::lexer::lex(test_input)));
}

TEST(parser, struct_initializer_diagnostic_in_condition)
{
    {
        // A struct initializer at the top level of a condition gets
        // the dedicated diagnostic, also for anonymous initializers.
        const std::string test_input =
          "struct S {\n"
          " a: i32\n"
          "};\n"
          "fn test() -> void {\n"
          " if S { 1, 2 }.a > 0\n"
          " {\n"
          "  let x: i32 = 1;\n"
          " }\n"
          "}";

        slang::parser parser;
        EXPECT_THROW(
          parser.parse(slang::lexer::lex(test_input)),
          slang::syntax_error);
    }
    {
        // A block containing variable declarations must not be
        // mistaken for a struct initializer.
        const std::string test_input =
          "fn test() -> void {\n"
          " if true\n"
          " {\n"
          "  let x: i32 = 1;\n"
          " }\n"
          "}";

        slang::parser parser;
        EXPECT_NO_THROW(parser.parse(
          slang::lexer::lex(test_input)));
    }
}

TEST(parser, struct_cast)
{
    {
        const std::string test_input =
          "fn test() -> void\n"
          "{\n"
          "    (s as S).v = 12;\n"
          "}";

        slang::parser parser;
        ASSERT_NO_THROW(parser.parse(
          slang::lexer::lex(test_input)));

        // clang-format off
        const std::string expected =
          "TranslationUnit("
            "decls=("
              "Function("
                "prototype=Prototype("
                  "name=test, "
                  "return_type=TypeExpression("
                    "name=void, "
                    "namespaces=(), "
                    "array=false"
                  "), "
                  "args=()"
                "), "
                "body=Block("
                  "exprs=("
                    "ExpressionStatement("
                      "expr=Assign("
                        "op=\"=\", "
                        "lhs=Access("
                          "lhs=TypeCast("
                            "target_type=TypeExpression("
                              "name=S, "
                              "namespaces=(), "
                              "array=false"
                            "), "
                            "expr=VariableReference("
                              "name=s"
                            ")"
                          "), "
                          "rhs=VariableReference("
                            "name=v"
                          ")"
                        "), "
                        "rhs=IntLiteral("
                          "value=12"
                        ")"
                      ")"
                    ")"
                  ")"
                ")"
              ")"
            ")"
          ")";
        // clang-format on

        EXPECT_EQ(parser.get_ast()->to_string(), expected);
    }
}

TEST(parser, null)
{
    {
        const std::string test_input =
          "fn test() -> void {\n"
          " let s: S = null;\n"
          "}";

        slang::parser parser;
        ASSERT_NO_THROW(parser.parse(
          slang::lexer::lex(test_input)));
    }
    {
        const std::string test_input =
          "fn test() -> void\n"
          "{\n"
          " let null: i32 = 1;\n"
          "}\n";

        slang::parser parser;
        ASSERT_THROW(parser.parse(
                       slang::lexer::lex(test_input)),
                     slang::syntax_error);
    }
    {
        const std::string test_input =
          "struct null {\n"
          " i: i32\n"
          "}\n";

        slang::parser parser;
        ASSERT_THROW(parser.parse(
                       slang::lexer::lex(test_input)),
                     slang::syntax_error);
    }
}

TEST(parser, directives)
{
    {
        const std::string test_input =
          "#[native(lib=\"test\")]\n"
          "fn f() -> void {}";

        slang::parser parser;
        EXPECT_NO_THROW(parser.parse(
          slang::lexer::lex(test_input)));
    }
    {
        const std::string test_input =
          "#[test]\n"
          "fn f() -> void {}";

        slang::parser parser;
        EXPECT_NO_THROW(parser.parse(
          slang::lexer::lex(test_input)));
    }
    {
        const std::string test_input =
          "#[test()]\n"
          "fn f() -> void {}";

        slang::parser parser;
        EXPECT_NO_THROW(parser.parse(
          slang::lexer::lex(test_input)));
    }
    {
        const std::string test_input =
          "#[test(]\n"
          "fn f() -> void {}";

        slang::parser parser;
        EXPECT_THROW(parser.parse(
                       slang::lexer::lex(test_input)),
                     slang::syntax_error);
    }
    {
        const std::string test_input =
          "#[test()\n"
          "fn f() -> void {}";

        slang::parser parser;
        EXPECT_THROW(parser.parse(
                       slang::lexer::lex(test_input)),
                     slang::syntax_error);
    }
}

TEST(parser, array_return)
{
    {
        const std::string test_input =
          "fn f() -> i32[] { return [1, 2]; }";

        slang::parser parser;
        EXPECT_NO_THROW(parser.parse(
          slang::lexer::lex(test_input)));
    }
    {
        const std::string test_input =
          "fn f() -> void { let a: i32 = g()[0]; }";

        slang::parser parser;
        EXPECT_NO_THROW(parser.parse(
          slang::lexer::lex(test_input)));
    }
    {
        const std::string test_input =
          "fn f() -> i32 { return g()[0]; }";

        slang::parser parser;
        EXPECT_NO_THROW(parser.parse(
          slang::lexer::lex(test_input)));
    }
}

TEST(parser, struct_array_access)
{
    {
        const std::string test_input =
          "struct L{f: f32};\n"
          "fn f() -> i32[] {\n"
          " let l: L[] = new L[1];\n"
          " l[0].f = 123.0;\n"
          " return l[0].f as i32;\n"
          "}";

        slang::parser parser;
        ASSERT_NO_THROW(parser.parse(
          slang::lexer::lex(test_input)));

        // clang-format off
        const std::string expected =
        "TranslationUnit("
          "decls=("
            "Struct("
              "name=L, "
              "members=("
                "VariableDeclaration("
                  "name=f, "
                  "type=TypeExpression("
                    "name=f32, "
                    "namespaces=(), "
                    "array=false"
                  "), "
                  "expr=<none>"
                ")"
              ")"
            "), "
            "Function("
              "prototype=Prototype("
                "name=f, "
                "return_type=TypeExpression("
                  "name=i32, "
                  "namespaces=(), "
                  "array=true"
                "), "
                "args=()"
              "), "
              "body=Block("
                "exprs=("
                  "VariableDeclaration(name=l, "
                    "type=TypeExpression("
                      "name=L, "
                      "namespaces=(), "
                      "array=true"
                    "), "
                    "expr=NewExpression("
                      "type=TypeExpression("
                        "name=L, "
                        "namespaces=(), "
                        "array=false"
                      "), "
                      "expr=IntLiteral("
                        "value=1"
                      ")"
                    ")"
                  "), "
                  "ExpressionStatement("
                    "expr=Assign("
                      "op=\"=\", "
                      "lhs=Access("
                        "lhs=ArraySubscript("
                          "lhs=VariableReference("
                            "name=l"
                          "), "
                          "subscript_expr=IntLiteral("
                            "value=0"
                          ")"
                        "), "
                        "rhs=VariableReference("
                          "name=f"
                        ")"
                      "), "
                      "rhs=FloatLiteral("
                        "value=123"
                      ")"
                    ")"
                  "), "
                  "Return("
                    "expr=TypeCast("
                      "target_type=TypeExpression("
                        "name=i32, "
                        "namespaces=(), "
                        "array=false"
                      "), "
                      "expr=Access("
                        "lhs=ArraySubscript("
                          "lhs=VariableReference("
                            "name=l"
                          "), "
                          "subscript_expr=IntLiteral("
                            "value=0"
                          ")"
                        "), "
                        "rhs=VariableReference("
                          "name=f"
                        ")"
                      ")"
                    ")"
                  ")"
                ")"
              ")"
            ")"
          ")"
        ")";
        // clang-format on

        EXPECT_EQ(parser.get_ast()->to_string(), expected);
    }
}

TEST(parser, macro_definition)
{
    {
        const std::string test_input =
          "macro sum! {\n"
          "    () => {\n"
          "        return 0;\n"
          "    };\n"
          "    ($a: expr) => {\n"
          "       return $a;\n"
          "    };\n"
          "    ($a: expr, $b: expr...) => {\n"
          "        return $a + sum!($b);\n"
          "    };\n"
          "}";

        slang::parser parser;
        ASSERT_NO_THROW(parser.parse(
          slang::lexer::lex(test_input)));

        // clang-format off
        const std::string expected =
        "TranslationUnit("
          "decls=("
            "Macro("
              "name=sum!, "
              "branches=("
                "MacroBranch("
                  "args=(), "
                  "args_end_with_list=false, "
                  "body=Block("
                    "exprs=("
                      "Return("
                        "expr=IntLiteral("
                          "value=0"
                        ")"
                      ")"
                    ")"
                  ")"
                "), "
                "MacroBranch("
                  "args=("
                    "(name=$a, type=expr)"
                  "), "
                  "args_end_with_list=false, "
                  "body=Block("
                    "exprs=("
                      "Return("
                        "expr=VariableReference("
                          "name=$a"
                        ")"
                      ")"
                    ")"
                  ")"
                "), "
                "MacroBranch("
                  "args=("
                    "(name=$a, type=expr), "
                    "(name=$b, type=expr)"
                  "), "
                  "args_end_with_list=true, "
                  "body=Block("
                    "exprs=("
                      "Return("
                        "expr=Binary("
                          "op=\"+\", "
                          "lhs=VariableReference("
                            "name=$a"
                          "), "
                          "rhs=MacroInvocation("
                            "callee=sum!, "
                            "exprs=("
                              "VariableReference("
                                "name=$b"
                              ")"
                            ")"
                          ")"
                        ")"
                      ")"
                    ")"
                  ")"
                ")"
              ")"
            ")"
          ")"
        ")";
        // clang-format on

        EXPECT_EQ(parser.get_ast()->to_string(), expected);
    }
    {
        const std::string test_input =
          "macro test! {\n"
          "    ($a: expr..., $b: expr...) => {\n"    // two ellipses
          "    };\n"
          "}";

        slang::parser parser;
        ASSERT_THROW(parser.parse(
                       slang::lexer::lex(test_input)),
                     slang::syntax_error);
    }
    {
        const std::string test_input =
          "macro test! {\n"
          "    ($a: expr..., $b: expr) => {\n"    // ellipsis not on last argument
          "    };\n"
          "}";

        slang::parser parser;
        ASSERT_THROW(parser.parse(
                       slang::lexer::lex(test_input)),
                     slang::syntax_error);
    }
    {
        const std::string test_input =
          "macro sum! {\n"
          "    () => {\n"
          "        return 0;\n"
          "    }\n"    // missing semicolon
          "    ($a: expr) => {\n"
          "       return $a;\n"
          "    };\n"
          "    ($a: expr, $b: expr...) => {\n"
          "        return $a + sum!($b);\n"
          "    };\n"
          "}";

        slang::parser parser;
        ASSERT_THROW(parser.parse(
                       slang::lexer::lex(test_input)),
                     slang::syntax_error);
    }
    {
        const std::string test_input =
          "macro sum! {\n"
          "    () => {\n"
          "        return 0;\n"
          "    };\n"
          "    ($a: expr) => {\n"
          "       return $a;\n"
          "    };\n"
          "    ($a: expr, $b: expr...) {\n"    // missing "=>"
          "        return $a + sum!($b);\n"
          "    };\n"
          "}";

        slang::parser parser;
        ASSERT_THROW(parser.parse(
                       slang::lexer::lex(test_input)),
                     slang::syntax_error);
    }
}

TEST(parser, captures_macro_token_streams)
{
    const std::string test_input =
      "macro id! {\n"
      "    ($x: expr, $y: expr) => {\n"
      "        // branch body\n"
      "        return $x; // trailing body comment\n"
      "    };\n"
      "}\n"
      "fn test() -> i32 {\n"
      "    return id!(/* first argument */ 1 + 2, foo(3, 4));\n"
      "}";

    slang::parser parser;
    ASSERT_NO_THROW(parser.parse(slang::lexer::lex(test_input)));

    const auto declarations = parser.get_ast()->get_children();
    ASSERT_EQ(declarations.size(), 2);
    ASSERT_TRUE(declarations.front()->is_macro_expression());
    const auto* macro = declarations.front()->as_macro_expression();
    ASSERT_EQ(macro->get_children().size(), 1);

    const auto* branch = macro->get_children().front()->as_macro_rule();
    ASSERT_TRUE(branch->get_argument_opening_delimiter().has_value());
    ASSERT_TRUE(branch->get_argument_closing_delimiter().has_value());
    EXPECT_EQ(branch->get_argument_opening_delimiter()->s, "(");
    EXPECT_EQ(branch->get_argument_closing_delimiter()->s, ")");
    ASSERT_EQ(branch->get_argument_separators().size(), 1);
    EXPECT_EQ(branch->get_argument_separators().front().s, ",");

    ASSERT_TRUE(branch->get_body_tokens().has_value());
    ASSERT_TRUE(branch->get_body_opening_delimiter().has_value());
    ASSERT_TRUE(branch->get_body_closing_delimiter().has_value());
    EXPECT_EQ(branch->get_body_opening_delimiter()->s, "{");
    EXPECT_EQ(branch->get_body_closing_delimiter()->s, "}");

    const auto& body_tokens = branch->get_body_tokens().value();
    ASSERT_EQ(body_tokens.size(), 3);
    EXPECT_EQ(body_tokens[0].s, "return");
    EXPECT_EQ(body_tokens[1].s, "$x");
    EXPECT_EQ(body_tokens[1].type, slang::token_type::macro_identifier);
    EXPECT_EQ(body_tokens[2].s, ";");
    EXPECT_EQ(body_tokens[0].context, slang::root_syntax_context);
    // "return" starts on line 4, column 9 (byte offset 50).
    EXPECT_EQ(body_tokens[0].span, slang::source_span(73, 79));
    ASSERT_EQ(body_tokens[0].leading_comments.size(), 1);
    EXPECT_EQ(body_tokens[0].leading_comments.front().text, "// branch body");
    ASSERT_EQ(body_tokens[2].trailing_comments.size(), 1);
    EXPECT_EQ(
      body_tokens[2].trailing_comments.front().text,
      "// trailing body comment");

    const slang::ast::macro_invocation* invocation = nullptr;
    parser.get_ast()->visit_nodes(
      [&invocation](slang::ast::expression& expression)
      {
          if(expression.is_macro_invocation())
          {
              invocation = expression.as_macro_invocation();
          }
      },
      true);

    ASSERT_NE(invocation, nullptr);
    ASSERT_TRUE(invocation->get_argument_opening_delimiter().has_value());
    ASSERT_TRUE(invocation->get_argument_closing_delimiter().has_value());
    EXPECT_EQ(invocation->get_argument_opening_delimiter()->s, "(");
    EXPECT_EQ(invocation->get_argument_closing_delimiter()->s, ")");
    ASSERT_EQ(invocation->get_argument_separators().size(), 1);
    EXPECT_EQ(invocation->get_argument_separators().front().s, ",");

    const auto& argument_tokens = invocation->get_argument_tokens();
    ASSERT_EQ(argument_tokens.size(), 2);
    ASSERT_EQ(argument_tokens[0].size(), 3);
    EXPECT_EQ(argument_tokens[0][0].s, "1");
    ASSERT_EQ(
      invocation->get_argument_opening_delimiter()->trailing_comments.size(),
      1);
    EXPECT_EQ(
      invocation->get_argument_opening_delimiter()
        ->trailing_comments.front()
        .text,
      "/* first argument */");
    EXPECT_EQ(argument_tokens[0][1].s, "+");
    EXPECT_EQ(argument_tokens[0][2].s, "2");
    ASSERT_EQ(argument_tokens[1].size(), 6);
    EXPECT_EQ(argument_tokens[1][0].s, "foo");
    EXPECT_EQ(argument_tokens[1][1].s, "(");
    EXPECT_EQ(argument_tokens[1][2].s, "3");
    EXPECT_EQ(argument_tokens[1][3].s, ",");
    EXPECT_EQ(argument_tokens[1][4].s, "4");
    EXPECT_EQ(argument_tokens[1][5].s, ")");
}

}    // namespace
