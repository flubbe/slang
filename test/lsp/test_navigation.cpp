/**
 * slang - a simple scripting language.
 *
 * LSP navigation tests.
 *
 * \author Felix Lubbe
 * \copyright Copyright (c) 2026
 * \license Distributed under the MIT software license (see accompanying LICENSE.txt).
 */

#include <gtest/gtest.h>

#include <filesystem>
#include <fstream>
#include <print>
#include <sstream>

#include "../../src/lsp/navigation.h"

namespace
{

TEST(navigation, extract_document_symbols)
{
    const std::string source =
      "fn add(a: i32, b: i32) -> i32 {\n"
      "    let sum: i32 = a + b;\n"
      "    return sum;\n"
      "}\n"
      "struct Point { x: i32, y: i32 };\n"
      "const MAX_COUNT: i32 = 999;\n";

    const auto symbols =
      slang::lsp::compute_document_symbols(source);
    EXPECT_EQ(symbols.size(), 3U);

    // 1. Function 'add'
    EXPECT_EQ(symbols[0].name, "add");
    EXPECT_EQ(symbols[0].kind,
              slang::lsp::symbol_kind::function);
    EXPECT_EQ(symbols[0].children.size(), 3U);
    EXPECT_EQ(symbols[0].children[0].name, "a");
    EXPECT_EQ(symbols[0].children[0].kind,
              slang::lsp::symbol_kind::variable);
    EXPECT_EQ(symbols[0].children[1].name, "b");
    EXPECT_EQ(symbols[0].children[1].kind,
              slang::lsp::symbol_kind::variable);
    EXPECT_EQ(symbols[0].children[2].name, "sum");
    EXPECT_EQ(symbols[0].children[2].kind,
              slang::lsp::symbol_kind::variable);

    // 2. Struct 'Point'
    EXPECT_EQ(symbols[1].name, "Point");
    EXPECT_EQ(symbols[1].kind,
              slang::lsp::symbol_kind::struct_);
    EXPECT_EQ(symbols[1].children.size(), 2U);
    EXPECT_EQ(symbols[1].children[0].name, "x");
    EXPECT_EQ(symbols[1].children[0].kind,
              slang::lsp::symbol_kind::field);
    EXPECT_EQ(symbols[1].children[1].name, "y");
    EXPECT_EQ(symbols[1].children[1].kind,
              slang::lsp::symbol_kind::field);

    // 3. Constant 'MAX_COUNT'
    EXPECT_EQ(symbols[2].name, "MAX_COUNT");
    EXPECT_EQ(symbols[2].kind,
              slang::lsp::symbol_kind::constant);

    // Verify JSON serialization
    const std::string json =
      slang::lsp::format_document_symbols_result(symbols);
    EXPECT_TRUE(json.find("\"name\":\"add\"") != std::string::npos);
    EXPECT_TRUE(
      json.find("\"name\":\"Point\"") != std::string::npos);
    EXPECT_TRUE(
      json.find("\"name\":\"sum\"") != std::string::npos);
}

TEST(navigation, find_definition_basic)
{
    const std::string source =
      "fn helper(x: i32) -> i32 { return x * 2; }\n"
      "fn main() -> i32 { return helper(42); }\n";

    const std::string uri = "file:///workspace/test.sl";

    // Position on 'helper' call (line 1, char 28)
    slang::lsp::lsp_position call_pos{.line = 1,
                                      .character = 28};
    const auto def = slang::lsp::find_definition(
      uri, source, call_pos, {});

    EXPECT_TRUE(def.has_value());
    EXPECT_EQ(def->uri, uri);
    EXPECT_EQ(def->range.start.line, 0);
    EXPECT_EQ(def->range.start.character, 3);    // 'helper'
}

TEST(navigation, find_definition_after_non_bmp_character)
{
    const std::string source =
      "fn helper(x: i32) -> i32 { return x; }\n"
      "fn main() -> i32 { let s: str = \"\xf0\x9f\x98\x80\"; return helper(1); }\n";
    const auto offset = source.find("helper(1)");
    const auto pos = slang::lsp::offset_to_position(source, offset);

    const auto definition =
      slang::lsp::find_definition("file:///test.sl", source, pos, {});
    ASSERT_TRUE(definition.has_value());
    EXPECT_EQ(definition->range.start.line, 0U);
    EXPECT_EQ(definition->range.start.character, 3U);
}

TEST(navigation, document_symbol_range_after_non_bmp_character)
{
    const std::string source =
      "fn main() -> void { let s: str = \"\xf0\x9f\x98\x80\"; let value: i32 = 1; }\n";
    const auto symbols = slang::lsp::compute_document_symbols(source);
    ASSERT_EQ(symbols.size(), 1U);
    ASSERT_FALSE(symbols[0].children.empty());

    const auto expected = slang::lsp::offset_to_position(
      source,
      source.find("value:"));
    EXPECT_EQ(symbols[0].children.back().selection_range.start.line, expected.line);
    EXPECT_EQ(
      symbols[0].children.back().selection_range.start.character,
      expected.character);
}

TEST(navigation, find_definition_no_match)
{
    const std::string source =
      "fn helper(x: i32) -> i32 { return x * 2; }\n"
      "fn main() -> i32 { return helper(42); }\n";

    // Position on whitespace
    slang::lsp::lsp_position pos{.line = 1, .character = 0};
    const auto result =
      slang::lsp::find_definition("file:///test.sl", source,
                                  pos, {});
    EXPECT_FALSE(result.has_value());
}

TEST(navigation, find_definition_cross_file)
{
    const std::string source =
      "fn main() -> i32 { return helper(42); }\n";

    // Position on 'helper' in the call
    slang::lsp::lsp_position pos{.line = 0, .character = 25};

    // Empty search paths — should not find in external files.
    const auto result =
      slang::lsp::find_definition("file:///test.sl", source,
                                  pos, {});
    EXPECT_FALSE(result.has_value());
}

TEST(navigation, find_references_with_declaration)
{
    const std::string source =
      "fn compute(n: i32) -> i32 { return n + 1; }\n"
      "fn main() -> i32 {\n"
      "    let a: i32 = compute(10);\n"
      "    let b: i32 = compute(20);\n"
      "    return a + b;\n"
      "}\n";

    slang::lsp::lsp_position decl_pos{.line = 0,
                                      .character = 4};

    const auto refs = slang::lsp::find_references(
      "file:///workspace/test.sl", source, decl_pos,
      true);
    EXPECT_EQ(refs.size(), 3U);    // 1 def + 2 calls
}

TEST(navigation, find_references_without_declaration)
{
    const std::string source =
      "fn compute(n: i32) -> i32 { return n + 1; }\n"
      "fn main() -> i32 {\n"
      "    let a: i32 = compute(10);\n"
      "    let b: i32 = compute(20);\n"
      "    return a + b;\n"
      "}\n";

    slang::lsp::lsp_position decl_pos{.line = 0,
                                      .character = 4};

    const auto refs = slang::lsp::find_references(
      "file:///workspace/test.sl", source, decl_pos,
      false);
    EXPECT_EQ(refs.size(), 2U);    // 2 calls only
    for(const auto& r: refs)
    {
        EXPECT_NE(r.range.start.line, 0);
    }
}

TEST(navigation, reference_json_serialization)
{
    const std::string source =
      "fn compute(n: i32) -> i32 { return n + 1; }\n"
      "fn main() -> i32 { return compute(10); }\n";

    slang::lsp::lsp_position pos{.line = 0, .character = 4};
    const auto refs = slang::lsp::find_references(
      "file:///workspace/test.sl", source, pos, true);

    const std::string json =
      slang::lsp::format_references_result(refs);
    EXPECT_TRUE(json.find(
                  "file:///workspace/test.sl")
                != std::string::npos);
}

TEST(navigation, document_symbols_full_range_contains_selection_range)
{
    // The LSP requires selectionRange to be contained in range.
    // See DocumentSymbol in the LSP specification.
    const std::string source =
      "fn add(a: i32, b: i32) -> i32 {\n"
      "    let sum: i32 = a + b;\n"
      "    return sum;\n"
      "}\n"
      "struct Point { x: i32, y: i32 };\n"
      "const MAX_COUNT: i32 = 999;\n";

    const auto symbols =
      slang::lsp::compute_document_symbols(source);
    EXPECT_EQ(symbols.size(), 3U);

    constexpr auto check = [&](const slang::lsp::document_symbol& sym)
    {
        // range.start <= selectionRange.start
        EXPECT_LE(sym.range.start.line, sym.selection_range.start.line)
          << "range.start before selectionRange.start for '" << sym.name << "'";
        if(sym.range.start.line == sym.selection_range.start.line)
        {
            EXPECT_LE(sym.range.start.character, sym.selection_range.start.character)
              << "range.start before selectionRange.start for '" << sym.name << "'";
        }
        // selectionRange.end <= range.end
        EXPECT_LE(sym.selection_range.end.line, sym.range.end.line)
          << "selectionRange.end after range.end for '" << sym.name << "'";
        if(sym.selection_range.end.line == sym.range.end.line)
        {
            EXPECT_LE(sym.selection_range.end.character, sym.range.end.character)
              << "selectionRange.end after range.end for '" << sym.name << "'";
        }
    };

    for(const auto& sym: symbols)
    {
        check(sym);
        for(const auto& child: sym.children)
        {
            check(child);
        }
    }
}

TEST(navigation, find_definition_local_macro)
{
    const std::string source =
      "/** Double a number. */\n"
      "macro double! {\n"
      "    ($x: expr) => {\n"
      "        $x * 2;\n"
      "    };\n"
      "}\n"
      "fn main() -> i32 {\n"
      "    let value: i32 = double!(21);\n"
      "    return value;\n"
      "}\n";

    // Position on the 'double!' invocation on line 4.
    const auto invocation = source.find("double!", source.find("let value"));
    ASSERT_NE(invocation, std::string::npos);
    const auto pos = slang::lsp::offset_to_position(source, invocation);

    const auto def = slang::lsp::find_definition(
      "file:///workspace/test.sl", source, pos, {});

    ASSERT_TRUE(def.has_value());

    // The definition is the macro name token of the declaration.
    const auto decl = source.find("double!");
    ASSERT_NE(decl, std::string::npos);
    const auto expected = slang::lsp::offset_to_position(source, decl);
    EXPECT_EQ(def->range.start.line, expected.line);
    EXPECT_EQ(def->range.start.character, expected.character);
}

TEST(navigation, find_references_local_macro)
{
    const std::string source =
      "macro twice! {\n"
      "    ($x: expr) => {\n"
      "        $x + $x;\n"
      "    };\n"
      "}\n"
      "fn main() -> i32 {\n"
      "    let a: i32 = twice!(21);\n"
      "    return a;\n"
      "}\n";

    // Position on the 'twice!' invocation on line 5.
    const auto invocation = source.find("twice!", source.find("let a"));
    ASSERT_NE(invocation, std::string::npos);
    const auto pos = slang::lsp::offset_to_position(source, invocation);

    const auto refs_with_decl = slang::lsp::find_references(
      "file:///workspace/test.sl", source, pos, true);
    EXPECT_EQ(refs_with_decl.size(), 2U);    // declaration + invocation

    const auto refs_without_decl = slang::lsp::find_references(
      "file:///workspace/test.sl", source, pos, false);
    EXPECT_EQ(refs_without_decl.size(), 1U);    // invocation only
}

TEST(navigation, find_definition_imported_macro)
{
    const auto temp_dir =
      std::filesystem::temp_directory_path() / "slang_nav_macro_test";
    std::filesystem::create_directories(temp_dir);
    {
        std::ofstream out(temp_dir / "macromod.sl", std::ios::binary);
        out << "/**\n"
            << " * Double a number.\n"
            << " */\n"
            << "macro double! {\n"
            << "    ($x: expr) => {\n"
            << "        $x * 2;\n"
            << "    };\n"
            << "}\n";
    }

    const std::string source =
      "import macromod;\n"
      "fn main() -> i32 {\n"
      "    let value: i32 = macromod::double!(21);\n"
      "    return value;\n"
      "}\n";

    // Position on the 'double!' invocation on line 2.
    const auto invocation = source.find("double!");
    ASSERT_NE(invocation, std::string::npos);
    const auto pos = slang::lsp::offset_to_position(source, invocation);

    const auto def = slang::lsp::find_definition(
      "file:///workspace/test.sl", source, pos, {temp_dir.string()});

    ASSERT_TRUE(def.has_value());
    EXPECT_EQ(
      def->uri,
      slang::lsp::file_uri_from_path(temp_dir / "macromod.sl"));

    std::filesystem::remove_all(temp_dir);
}

TEST(navigation, find_definition_import_statement)
{
    const auto temp_dir =
      std::filesystem::temp_directory_path() / "slang_nav_import_stmt_test";
    std::filesystem::create_directories(temp_dir / "math");
    {
        std::ofstream out(temp_dir / "std.sl", std::ios::binary);
        out << "fn println(v: i32) -> void\n"
            << "{\n"
            << "    return;\n"
            << "}\n";
    }
    {
        std::ofstream out(temp_dir / "math" / "geom.sl", std::ios::binary);
        out << "struct Point { x: i32 }\n";
    }

    // Single-segment module: clicking the module name in 'import std;'
    // goes to the module's source file.
    {
        const std::string source =
          "import std;\n"
          "fn main() -> void {\n"
          "    std::println(1);\n"
          "}\n";

        const auto module_word = source.find("std;");
        ASSERT_NE(module_word, std::string::npos);
        const auto pos =
          slang::lsp::offset_to_position(source, module_word);

        const auto def = slang::lsp::find_definition(
          "file:///workspace/test.sl", source, pos, {temp_dir.string()});

        ASSERT_TRUE(def.has_value());
        EXPECT_EQ(
          def->uri,
          slang::lsp::file_uri_from_path(temp_dir / "std.sl"));
        EXPECT_EQ(def->range.start.line, 0U);
        EXPECT_EQ(def->range.start.character, 0U);
    }

    // Multi-segment module: any segment of the import path resolves to the
    // imported module's source file.
    {
        const std::string source =
          "import math::geom;\n"
          "fn main() -> void\n"
          "{\n"
          "    return;\n"
          "}\n";

        for(const std::size_t segment:
            {source.find("math"), source.find("geom")})
        {
            ASSERT_NE(segment, std::string::npos);
            const auto pos =
              slang::lsp::offset_to_position(source, segment);

            const auto def = slang::lsp::find_definition(
              "file:///workspace/test.sl", source, pos, {temp_dir.string()});

            ASSERT_TRUE(def.has_value());
            EXPECT_EQ(
              def->uri,
              slang::lsp::file_uri_from_path(
                temp_dir / "math" / "geom.sl"));
        }
    }

    std::filesystem::remove_all(temp_dir);
}

}    // namespace
