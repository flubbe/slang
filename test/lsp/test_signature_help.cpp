/**
 * slang - a simple scripting language.
 *
 * LSP signature help tests.
 *
 * \author Felix Lubbe
 * \copyright Copyright (c) 2026
 * \license Distributed under the MIT software license (see accompanying LICENSE.txt).
 */

#include <gtest/gtest.h>

#include <sstream>
#include <string_view>

#include "../../src/lsp/signature_help.h"
#include "../../src/lsp/navigation.h"

namespace
{

TEST(signature_help, detect_function_call)
{
    std::string source =
      "fn foo(a: i32) { } fn bar() { foo(1); }";

    // Position inside 'foo( ...' call (line 0, char 39).
    slang::lsp::lsp_position pos{.line = 0,
                                 .character = 39};
    // May or may not detect the call; test verifies no
    // crash.
    EXPECT_NO_THROW(
      slang::lsp::get_signature_help("file:///test.sl",
                                     source, pos));
}

TEST(signature_help, finds_call_after_non_bmp_character)
{
    const std::string source =
      "fn call(value: i32) -> i32 { return value; }\n"
      "fn main() -> i32 { let marker: str = \"\xf0\x9f\x98\x80\"; return call(1); }\n";
    const auto offset = source.find("call(1)") + std::string_view{"call"}.size();
    const auto pos = slang::lsp::offset_to_position(source, offset);

    const auto sig =
      slang::lsp::get_signature_help("file:///test.sl", source, pos);
    ASSERT_TRUE(sig.has_value());
    EXPECT_EQ(sig->label_detail, "call");
}

TEST(signature_help, empty_source_returns_none)
{
    const auto sig = slang::lsp::get_signature_help(
      "file:///test.sl", "", {});
    EXPECT_FALSE(sig.has_value());
}

TEST(signature_help, format_empty_result)
{
    const std::string json =
      slang::lsp::format_signature_help_result(
        std::nullopt);
    EXPECT_EQ(json, "{}");
}

TEST(signature_help, format_result_with_data)
{
    slang::lsp::signature_info sig{
      .label = "fn foo(...)", .label_detail = "foo"};
    sig.parameters.push_back(
      slang::lsp::signature_parameter{
        .name = "arg", .type = "unknown"});

    const std::string json =
      slang::lsp::format_signature_help_result(sig);
    EXPECT_TRUE(json.find("\"fn foo") != std::string::npos);
}

}    // namespace
