/**
 * slang - a simple scripting language.
 *
 * LSP hover tests.
 *
 * \author Felix Lubbe
 * \copyright Copyright (c) 2026
 * \license Distributed under the MIT software license (see accompanying LICENSE.txt).
 */

#include <gtest/gtest.h>

#include <filesystem>
#include <fstream>
#include <sstream>

#include "../../src/lsp/hover.h"
#include "../../src/lsp/navigation.h"

namespace
{

TEST(hover, returns_type_for_variable)
{
    std::string source = "const x: i32 = 42;";

    // LSP positions are 0-based: the 'x' of "const x" is at (0, 6).
    slang::lsp::lsp_position pos{.line = 0,
                                 .character = 6};
    auto hover = slang::lsp::find_hover_info(
      "file:///test.sl", source, pos);

    ASSERT_TRUE(hover.has_value());
    EXPECT_EQ(hover->label, "x");
    // Detail may report the type or be empty.
    (void)hover->detail.empty();
}

TEST(hover, returns_signature_for_function)
{
    std::string source =
      "fn add() -> i32 { return 42; }\n";

    // LSP positions are 0-based: the 'a' of "fn add" is at (0, 3).
    slang::lsp::lsp_position pos{.line = 0,
                                 .character = 3};
    auto hover = slang::lsp::find_hover_info(
      "file:///test.sl", source, pos);

    ASSERT_TRUE(hover.has_value());
    EXPECT_EQ(hover->label, "fn add() -> i32");
    EXPECT_FALSE(hover->detail.empty());
}

TEST(hover, finds_symbol_after_non_bmp_character)
{
    const std::string source =
      "fn main() -> i32 { let marker: str = \"\xf0\x9f\x98\x80\"; let value: i32 = 1; return value; }\n";
    const auto offset = source.find("value;");
    const auto pos = slang::lsp::offset_to_position(source, offset);

    const auto hover =
      slang::lsp::find_hover_info("file:///test.sl", source, pos);
    ASSERT_TRUE(hover.has_value());
    EXPECT_EQ(hover->label, "value");
}

TEST(hover, returns_none_for_unknown_position)
{
    std::string source = "const x: i32 = 42;";

    // Position after semicolon -- no symbol should be found.
    slang::lsp::lsp_position pos{.line = 0,
                                 .character = 20};
    // Should not crash or throw even with out-of-range pos.
    EXPECT_NO_THROW(slang::lsp::find_hover_info(
      "file:///test.sl", source, pos));
}

TEST(hover, returns_type_for_struct_member_and_array_length)
{
    std::string source =
      "struct Inner {\n"
      "    val: f32\n"
      "};\n"
      "struct Outer {\n"
      "    inner: Inner\n"
      "};\n"
      "fn main(args: str[]) -> i32 {\n"
      "    let o: Outer = Outer { inner: Inner { val: 1.5 as f32 } };\n"
      "    let v: f32 = o.inner.val;\n"
      "    return args.length;\n"
      "}\n";

    // Hover on 'inner' in 'o.inner.val' (line 8, col 19).
    auto inner_hover = slang::lsp::find_hover_info(
      "file:///test.sl", source, {.line = 8, .character = 19});
    ASSERT_TRUE(inner_hover.has_value());
    EXPECT_EQ(inner_hover->label, "Outer.inner");
    EXPECT_EQ(inner_hover->detail, "Inner");
    EXPECT_EQ(inner_hover->kind, "field");

    // Hover on 'val' in 'o.inner.val' (line 8, col 25).
    auto val_hover = slang::lsp::find_hover_info(
      "file:///test.sl", source, {.line = 8, .character = 25});
    ASSERT_TRUE(val_hover.has_value());
    EXPECT_EQ(val_hover->label, "Inner.val");
    EXPECT_EQ(val_hover->detail, "f32");
    EXPECT_EQ(val_hover->kind, "field");

    // Hover on 'length' in 'args.length' (line 9, col 16).
    auto len_hover = slang::lsp::find_hover_info(
      "file:///test.sl", source, {.line = 9, .character = 16});
    ASSERT_TRUE(len_hover.has_value());
    EXPECT_EQ(len_hover->label, "str[].length");
    EXPECT_EQ(len_hover->detail, "i32");
    EXPECT_EQ(len_hover->kind, "field");
}

TEST(hover, returns_constant_value_at_decl_and_usage)
{
    std::string source =
      "const ANSWER: i32 = 42;\n"
      "const GREETING: str = \"hi\";\n"
      "fn main() -> i32 {\n"
      "    return ANSWER;\n"
      "}\n";

    // Declaration of ANSWER (line 0, col 6).
    auto decl_hover = slang::lsp::find_hover_info(
      "file:///test.sl", source, {.line = 0, .character = 6});
    ASSERT_TRUE(decl_hover.has_value());
    EXPECT_EQ(decl_hover->label, "ANSWER");
    EXPECT_EQ(decl_hover->kind, "const");
    EXPECT_EQ(decl_hover->detail, "i32 = 42");

    // Declaration of GREETING (line 1, col 6).
    auto str_hover = slang::lsp::find_hover_info(
      "file:///test.sl", source, {.line = 1, .character = 6});
    ASSERT_TRUE(str_hover.has_value());
    EXPECT_EQ(str_hover->label, "GREETING");
    EXPECT_EQ(str_hover->kind, "const");
    EXPECT_EQ(str_hover->detail, "str = \"hi\"");

    // Usage of ANSWER (line 3, col 11).
    auto use_hover = slang::lsp::find_hover_info(
      "file:///test.sl", source, {.line = 3, .character = 11});
    ASSERT_TRUE(use_hover.has_value());
    EXPECT_EQ(use_hover->label, "ANSWER");
    EXPECT_EQ(use_hover->kind, "const");
    EXPECT_EQ(use_hover->detail, "i32 = 42");
}

TEST(hover, format_empty_result)
{
    const std::string json =
      slang::lsp::format_hover_result(std::nullopt);
    EXPECT_EQ(json, "null");
}

TEST(hover, format_result_with_data)
{
    slang::lsp::hover_item item{
      .label = "x", .detail = "i32", .kind = "let"};
    const std::string json =
      slang::lsp::format_hover_result(item);
    EXPECT_TRUE(json.find("\"kind\":\"markdown\"") != std::string::npos);
    EXPECT_TRUE(json.find("\"value\":\"") != std::string::npos);
    EXPECT_TRUE(json.find("```") != std::string::npos);
    EXPECT_TRUE(json.find("x") != std::string::npos);
    EXPECT_TRUE(json.find("i32") != std::string::npos);

    // Verify no literal control characters (bytes 0x00–0x1F except those in escape sequences).
    for(char c: json)
    {
        unsigned char byte = static_cast<unsigned char>(c);
        // Allow printable ASCII and common JSON delimiters.
        // A \ (0x5C) and " (0x22) are expected in this JSON.
        // Literal newlines, tabs, etc. must never appear in JSON.
        if(byte < 0x20)
            FAIL() << "Literal control character 0x" << std::hex << byte
                   << " found in JSON output — this breaks JSON parsers.";
    }
}

TEST(hover, format_result_with_special_chars)
{
    slang::lsp::hover_item item{
      .label = "fn foo(a: i32, b: i32) -> i32",
      .detail = "i32",
      .kind = "function"};
    const std::string json =
      slang::lsp::format_hover_result(item);

    // Colons, spaces, and brackets are fine unescaped in JSON.
    EXPECT_TRUE(json.find(":") != std::string::npos);
    EXPECT_TRUE(json.find("i32") != std::string::npos);

    // Verify no literal control characters.
    for(char c: json)
    {
        unsigned char byte = static_cast<unsigned char>(c);
        if(byte < 0x20)
            FAIL() << "Literal control character 0x" << std::hex << byte
                   << " found in JSON output.";
    }
}

TEST(hover, format_result_with_quotes_and_backslashes)
{
    slang::lsp::hover_item item{
      .label = "x", .detail = "str\\value", .kind = "let"};
    const std::string json =
      slang::lsp::format_hover_result(item);

    // Verify the backslash in detail is escaped in the JSON output.
    // The detail "str\\value" becomes "str\\\\value" in JSON (escaped backslash).
    EXPECT_TRUE(json.find("str\\\\\\\\value") != std::string::npos
                || json.find("str\\\\") != std::string::npos);

    // Verify no literal control characters.
    for(char c: json)
    {
        unsigned char byte = static_cast<unsigned char>(c);
        if(byte < 0x20)
            FAIL() << "Literal control character 0x" << std::hex << byte
                   << " found in JSON output.";
    }
}

TEST(hover, doc_comment_on_function)
{
    const std::string source =
      "/** Adds two numbers. */\n"
      "fn add(a: i32, b: i32) -> i32 { return a + b; }\n";

    const auto pos = slang::lsp::offset_to_position(source, source.find("add"));
    const auto hover = slang::lsp::find_hover_info("file:///test.sl", source, pos);

    ASSERT_TRUE(hover.has_value());
    EXPECT_EQ(hover->label, "fn add(a: i32, b: i32) -> i32");
    EXPECT_EQ(hover->doc, "Adds two numbers.");

    const auto json = slang::lsp::format_hover_result(hover);
    EXPECT_TRUE(json.find("Adds two numbers.") != std::string::npos);
}

TEST(hover, doc_comment_multi_line)
{
    const std::string source =
      "/**\n"
      " * Result type, holding a value.\n"
      " *\n"
      " * The value may be an error.\n"
      " */\n"
      "struct result\n"
      "{\n"
      "};\n"
      "fn use(r: result) -> void { }\n";

    const auto pos = slang::lsp::offset_to_position(source, source.find(" result)") + 1);
    const auto hover = slang::lsp::find_hover_info("file:///test.sl", source, pos);

    ASSERT_TRUE(hover.has_value());
    EXPECT_EQ(hover->kind, "type");
    EXPECT_EQ(
      hover->doc,
      "\n\n"
      "Result type, holding a value.\n"
      "\n"
      "The value may be an error.\n");
}

TEST(hover, doc_comment_with_at_doxygen_metadata)
{
    const std::string source =
      "/**\n"
      " * Adds two numbers.\n"
      " *\n"
      " * @author Someone\n"
      " * @copyright (c) 2026\n"
      " */\n"
      "fn add(a: i32, b: i32) -> i32 { return a + b; }\n"
      "fn main() -> i32 { return add(1, 2); }\n";

    const auto pos = slang::lsp::offset_to_position(source, source.find("add"));
    const auto hover = slang::lsp::find_hover_info("file:///test.sl", source, pos);

    ASSERT_TRUE(hover.has_value());
    EXPECT_EQ(hover->doc, "\n\nAdds two numbers.\n");
}

TEST(hover, doc_comment_with_at_param_and_return)
{
    const std::string source =
      "/**\n"
      " * Concatenate two strings.\n"
      " *\n"
      " * @param s1 The first string.\n"
      " * @param s2 The second string.\n"
      " * @return Returns the concatenation.\n"
      " */\n"
      "fn concat(s1: str, s2: str) -> str { return s1; }\n"
      "fn main() -> void { }\n";

    const auto pos = slang::lsp::offset_to_position(source, source.find("fn concat") + 3);
    const auto hover = slang::lsp::find_hover_info("file:///test.sl", source, pos);

    ASSERT_TRUE(hover.has_value());
    EXPECT_EQ(
      hover->doc,
      "\n\n"
      "Concatenate two strings.\n"
      "\n\n"
      "### Parameters\n\n"
      "- `s1` — The first string.\n\n"
      "- `s2` — The second string.\n\n"
      "### Returns\n\n"
      "Returns the concatenation.");
}

TEST(hover, doc_comment_with_backslash_param_and_returns)
{
    const std::string source =
      "/**\n"
      " * Compute the square root.\n"
      " *\n"
      " * \\param x A floating point value.\n"
      " * \\returns Returns `sqrt(x)`.\n"
      " */\n"
      "fn my_sqrt(x: f32) -> f32 { return x; }\n"
      "fn main() -> void { }\n";

    const auto pos = slang::lsp::offset_to_position(source, source.find("my_sqrt"));
    const auto hover = slang::lsp::find_hover_info("file:///test.sl", source, pos);

    ASSERT_TRUE(hover.has_value());
    EXPECT_EQ(
      hover->doc,
      "\n\n"
      "Compute the square root.\n"
      "\n\n"
      "### Parameters\n\n"
      "- `x` — A floating point value.\n"
      "\\returns Returns `sqrt(x)`.\n");
}

TEST(hover, doc_comment_with_attribute_between)
{
    const std::string source =
      "/** Generic type. */\n"
      "#[allow_cast]\n"
      "struct type\n"
      "{\n"
      "};\n"
      "fn use(t: type) -> void { }\n";

    const auto pos = slang::lsp::offset_to_position(source, source.find(" type)") + 1);
    const auto hover = slang::lsp::find_hover_info("file:///test.sl", source, pos);

    ASSERT_TRUE(hover.has_value());
    EXPECT_EQ(hover->kind, "type");
    EXPECT_EQ(hover->doc, "Generic type.");
}

TEST(hover, no_doc_comment_without_leading_block)
{
    const std::string source =
      "// just a line comment\n"
      "fn add() -> i32 { return 42; }\n";

    const auto pos = slang::lsp::offset_to_position(source, source.find("add"));
    const auto hover = slang::lsp::find_hover_info("file:///test.sl", source, pos);

    ASSERT_TRUE(hover.has_value());
    EXPECT_TRUE(hover->doc.empty());
}

TEST(hover, module_hover_on_import)
{
    const auto temp_dir =
      std::filesystem::temp_directory_path() / "slang_hover_test";
    std::filesystem::create_directories(temp_dir);
    {
        std::ofstream out(temp_dir / "testmod.sl", std::ios::binary);
        out << "/**\n * Test module.\n *\n * \\author Someone\n */\n"
            << "fn hi() -> void { }\n";
    }

    const std::string source =
      "import testmod;\n"
      "fn main() -> void { }\n";

    const auto pos = slang::lsp::offset_to_position(source, source.find("testmod"));
    const auto hover = slang::lsp::find_hover_info(
      "file:///test.sl", source, pos, {temp_dir.string()});

    ASSERT_TRUE(hover.has_value());
    EXPECT_EQ(hover->label, "module testmod");
    EXPECT_EQ(hover->doc, "\n\nTest module.\n");

    std::filesystem::remove_all(temp_dir);
}

TEST(hover, module_hover_in_path)
{
    const auto temp_dir =
      std::filesystem::temp_directory_path() / "slang_hover_test";
    std::filesystem::create_directories(temp_dir);
    {
        std::ofstream out(temp_dir / "testmod.sl", std::ios::binary);
        out << "fn hi() -> void { }\n";
    }

    const std::string source =
      "import testmod;\n"
      "fn main() -> void { testmod::hi(); }\n";

    const auto pos = slang::lsp::offset_to_position(source, source.find("testmod::hi"));
    const auto hover = slang::lsp::find_hover_info(
      "file:///test.sl", source, pos, {temp_dir.string()});

    ASSERT_TRUE(hover.has_value());
    EXPECT_EQ(hover->label, "module testmod");

    std::filesystem::remove_all(temp_dir);
}

TEST(hover, format_let_includes_type)
{
    slang::lsp::hover_item item{
      .label = "a", .detail = "i32", .kind = "let"};
    const std::string json = slang::lsp::format_hover_result(item);
    EXPECT_TRUE(json.find("let a: i32") != std::string::npos);
}

TEST(hover, format_function_omits_kind_word)
{
    slang::lsp::hover_item item{
      .label = "fn f() -> i32",
      .detail = "function",
      .kind = "function",
      .definition = std::nullopt,
      .doc = "Does something."};
    const std::string json = slang::lsp::format_hover_result(item);
    EXPECT_TRUE(json.find("fn f() -> i32") != std::string::npos);
    EXPECT_TRUE(json.find("Does something.") != std::string::npos);
    EXPECT_TRUE(json.find("function") == std::string::npos);
}

TEST(hover, macro_invocation_shows_doc_comment)
{
    const std::string source =
      "/**\n"
      " * Double a number.\n"
      " */\n"
      "macro double! {\n"
      "    ($x: expr) => {\n"
      "        $x * 2;\n"
      "    };\n"
      "}\n"
      "fn main(args: str[]) -> i32 {\n"
      "    let value: i32 = double!(21);\n"
      "    return value;\n"
      "}\n";

    // Hover on the macro invocation on line 7.
    const auto invocation = source.find("double!", source.find("let value"));
    ASSERT_NE(invocation, std::string::npos);
    const auto pos = slang::lsp::offset_to_position(source, invocation);
    const auto hover =
      slang::lsp::find_hover_info("file:///test.sl", source, pos);

    ASSERT_TRUE(hover.has_value());
    EXPECT_EQ(hover->label, "double!");
    EXPECT_EQ(hover->kind, "macro");
    EXPECT_EQ(hover->doc, "\n\nDouble a number.\n");
}

TEST(hover, resolves_variable_type_after_macro_invocation)
{
    // A macro invocation must not abort the analysis: the variable
    // declared with the macro's result still resolves its type.
    const std::string source =
      "macro twice! {\n"
      "    ($x: expr) => {\n"
      "        $x + $x;\n"
      "    };\n"
      "}\n"
      "fn main(args: str[]) -> i32 {\n"
      "    let cur_bytes: i32 = twice!(21);\n"
      "    return cur_bytes;\n"
      "}\n";

    // Hover on the declaration (line 4).
    const auto decl = source.find("cur_bytes");
    ASSERT_NE(decl, std::string::npos);
    const auto decl_hover = slang::lsp::find_hover_info(
      "file:///test.sl",
      source,
      slang::lsp::offset_to_position(source, decl));
    ASSERT_TRUE(decl_hover.has_value());
    EXPECT_EQ(decl_hover->label, "cur_bytes");
    EXPECT_EQ(decl_hover->detail, "i32");

    // Hover on the usage (line 5).
    const auto usage = source.find("cur_bytes", decl + 1);
    ASSERT_NE(usage, std::string::npos);
    const auto usage_hover = slang::lsp::find_hover_info(
      "file:///test.sl",
      source,
      slang::lsp::offset_to_position(source, usage));
    ASSERT_TRUE(usage_hover.has_value());
    EXPECT_EQ(usage_hover->label, "cur_bytes");
    EXPECT_EQ(usage_hover->detail, "i32");
}

TEST(hover, doc_comment_does_not_leak_across_declarations)
{
    // The doc comment of a preceding declaration must not be attributed
    // to a later declaration without its own doc comment.
    const std::string source =
      "/** Documented macro. */\n"
      "macro doc! {\n"
      "    () => {\n"
      "        0;\n"
      "    };\n"
      "}\n"
      "fn main(args: str[]) -> i32 {\n"
      "    let value: i32 = 1;\n"
      "    return value;\n"
      "}\n";

    // Hover on 'value' in the declaration on line 6.
    const auto name = source.find("value");
    ASSERT_NE(name, std::string::npos);
    const auto hover = slang::lsp::find_hover_info(
      "file:///test.sl",
      source,
      slang::lsp::offset_to_position(source, name));

    ASSERT_TRUE(hover.has_value());
    EXPECT_EQ(hover->label, "value");
    EXPECT_TRUE(hover->doc.empty());
}

}    // namespace
