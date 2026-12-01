/**
 * slang - a simple scripting language.
 *
 * LSP diagnostics bridge and serialization.
 *
 * \author Felix Lubbe
 * \copyright Copyright (c) 2026
 * \license Distributed under the MIT software license (see accompanying LICENSE.txt).
 */

#include <algorithm>
#include <cstdint>
#include <format>

#include "compiler/ast/ast.h"
#include "compiler/collect.h"
#include "compiler/codegen/codegen.h"
#include "compiler/constant.h"
#include "compiler/diagnostics.h"
#include "compiler/errors.h"
#include "compiler/lexer.h"
#include "compiler/loader.h"
#include "compiler/macro.h"
#include "compiler/parser.h"
#include "compiler/resolve.h"
#include "compiler/sema.h"
#include "compiler/typing.h"
#include "compiler/lowering.h"
#include "filemanager.h"
#include "lsp/diagnostics.h"
#include "lsp/json_rpc.h"
#include "lsp/navigation.h"

namespace ast = slang::ast;
namespace co = slang::collect;
namespace const_ = slang::const_;
namespace cg = slang::codegen;
namespace diag = slang::compiler::diagnostics;
namespace ld = slang::loader;
namespace macro = slang::macro;
namespace rs = slang::resolve;
namespace sema = slang::sema;
namespace ty = slang::typing;
namespace tl = slang::lowering;

namespace slang::lsp
{
namespace
{

std::size_t utf8_sequence_length(std::string_view text, std::size_t offset)
{
    const unsigned char lead = static_cast<unsigned char>(text[offset]);
    std::size_t length = 1;
    if((lead & 0xE0) == 0xC0)
    {
        length = 2;
    }
    else if((lead & 0xF0) == 0xE0)
    {
        length = 3;
    }
    else if((lead & 0xF8) == 0xF0)
    {
        length = 4;
    }

    if(offset + length > text.size())
    {
        return 1;
    }
    for(std::size_t i = 1; i < length; ++i)
    {
        if((static_cast<unsigned char>(text[offset + i]) & 0xC0) != 0x80)
        {
            return 1;
        }
    }
    return length;
}

std::size_t utf16_units_for_sequence(std::string_view text, std::size_t offset)
{
    const auto length = utf8_sequence_length(text, offset);
    if(length < 4)
    {
        return 1;
    }

    const unsigned char lead = static_cast<unsigned char>(text[offset]);
    const std::uint32_t code_point =
      (static_cast<std::uint32_t>(lead & 0x07) << 18)
      | (static_cast<std::uint32_t>(
           static_cast<unsigned char>(text[offset + 1]) & 0x3F)
         << 12)
      | (static_cast<std::uint32_t>(
           static_cast<unsigned char>(text[offset + 2]) & 0x3F)
         << 6)
      | static_cast<std::uint32_t>(
        static_cast<unsigned char>(text[offset + 3]) & 0x3F);
    return code_point > 0xFFFF ? 2 : 1;
}

std::size_t compiler_location_to_offset(
  std::string_view source,
  slang::source_location location)
{
    std::size_t line = 1;
    std::size_t offset = 0;
    while(line < location.line && offset < source.size())
    {
        if(source[offset++] == '\n')
        {
            ++line;
        }
    }

    std::size_t visual_column = 0;
    const std::size_t target_column =
      location.col > 0 ? location.col - 1 : 0;
    while(offset < source.size()
          && source[offset] != '\n'
          && source[offset] != '\r'
          && visual_column < target_column)
    {
        const std::size_t width = source[offset] == '\t' ? 4 : 1;
        if(visual_column + width > target_column)
        {
            break;
        }
        visual_column += width;
        ++offset;
    }
    return offset;
}

}    // namespace

lsp_diagnostic_severity to_lsp_severity(slang::compiler::diagnostics::severity s)
{
    switch(s)
    {
    case slang::compiler::diagnostics::severity::error:
        return lsp_diagnostic_severity::error;
    case slang::compiler::diagnostics::severity::warning:
        return lsp_diagnostic_severity::warning;
    case slang::compiler::diagnostics::severity::note:
        return lsp_diagnostic_severity::information;
    case slang::compiler::diagnostics::severity::help:
        return lsp_diagnostic_severity::hint;
    }
    return lsp_diagnostic_severity::error;
}

std::size_t utf16_length(std::string_view text)
{
    std::size_t length = 0;
    for(std::size_t offset = 0; offset < text.size();)
    {
        length += utf16_units_for_sequence(text, offset);
        offset += utf8_sequence_length(text, offset);
    }
    return length;
}

std::size_t position_to_offset(
  std::string_view source,
  lsp_position pos)
{
    std::size_t line = 0;
    std::size_t offset = 0;
    while(offset < source.size() && line < pos.line)
    {
        if(source[offset++] == '\n')
        {
            ++line;
        }
    }
    if(line != pos.line)
    {
        return source.size();
    }

    std::size_t character = 0;
    while(offset < source.size()
          && source[offset] != '\n'
          && source[offset] != '\r'
          && character < pos.character)
    {
        const auto units = utf16_units_for_sequence(source, offset);
        if(character + units > pos.character)
        {
            break;
        }
        character += units;
        offset += utf8_sequence_length(source, offset);
    }
    return offset;
}

lsp_position offset_to_position(
  std::string_view source,
  std::size_t offset)
{
    offset = std::min(offset, source.size());
    lsp_position pos;
    for(std::size_t i = 0; i < offset;)
    {
        if(source[i] == '\n')
        {
            ++pos.line;
            pos.character = 0;
            ++i;
            continue;
        }
        if(source[i] == '\r')
        {
            ++i;
            continue;
        }

        pos.character += utf16_units_for_sequence(source, i);
        i += utf8_sequence_length(source, i);
    }
    return pos;
}

lsp_position to_lsp_position(
  std::string_view source,
  slang::source_location location)
{
    return offset_to_position(
      source,
      compiler_location_to_offset(source, location));
}

lsp_range to_lsp_range(
  const slang::compiler::diagnostics::source_span& span,
  std::string_view source)
{
    const std::size_t start_offset =
      compiler_location_to_offset(source, span.location);
    const std::size_t end_offset =
      std::min(start_offset + std::max<std::size_t>(span.length, 1), source.size());

    return lsp_range{
      .start = offset_to_position(source, start_offset),
      .end = offset_to_position(source, end_offset)};
}

std::vector<lsp_diagnostic> compute_diagnostics(
  const std::string& uri,
  const std::string& source,
  const std::vector<std::string>& search_paths)
{
    std::vector<lsp_diagnostic> result;

    if(source.empty())
    {
        return result;
    }

    diag::context diag_ctx;
    diag_ctx.register_file(uri, source);

    auto report_source_error = [&](const slang::source_error& error)
    {
        std::size_t length = 1;
        if(error.text.has_value() && !error.text->empty())
        {
            length = error.text->size();
        }
        diag_ctx.report_error(
          uri,
          diag::source_span{error.location, length},
          error.message);
    };

    std::shared_ptr<ast::expression> root;
    try
    {
        auto tokens = slang::lexer::lex(source);
        slang::parser parser;
        parser.parse(std::move(tokens));
        root = parser.get_ast();
    }
    catch(const slang::source_error& error)
    {
        report_source_error(error);
    }
    catch(const std::exception& error)
    {
        diag_ctx.report_error(
          uri,
          slang::compiler::diagnostics::source_span{{1, 1}, 1},
          error.what());
    }

    if(root && !diag_ctx.has_errors())
    {
        try
        {
            slang::file_manager file_manager;
            configure_search_paths(file_manager, uri, search_paths);

            ld::context loader{file_manager};
            sema::env environment;
            const_::env constants;
            macro::env macros;
            ty::context type_context{diag_ctx, uri};
            tl::context lowering_context{type_context};
            cg::context codegen_context{
              environment,
              constants,
              lowering_context,
              diag_ctx,
              uri};
            co::context collector{environment};
            rs::context resolver{
              environment,
              constants,
              macros,
              type_context,
              diag_ctx,
              uri};

            root->collect_names(collector);
            root->collect_attributes(environment);
            resolver.resolve_imports(loader);
            root->resolve_names(resolver);
            if(diag_ctx.has_errors())
            {
                throw diag::diagnostic_error{};
            }

            root->collect_macros(environment, macros);
            do
            {
                resolver.resolve_imports(loader);
            } while(root->expand_macros(
              collector,
              resolver,
              codegen_context,
              macros,
              environment.syntax_contexts));

            root->resolve_names(resolver);
            if(diag_ctx.has_errors())
            {
                throw diag::diagnostic_error{};
            }

            root->declare_types(type_context, environment);
            root->define_types(type_context);
            root->declare_functions(type_context, environment);
            root->bind_constant_declarations(environment, constants);
            root->type_check(type_context, environment);
        }
        catch(const slang::source_error& error)
        {
            report_source_error(error);
        }
        catch(const std::exception& error)
        {
            if(!diag_ctx.has_errors())
            {
                diag_ctx.report_error(
                  uri,
                  std::nullopt,
                  error.what());
            }
        }
    }

    for(const auto& diag: diag_ctx.get_diagnostics())
    {
        if(diag.filename.has_value() && *diag.filename != uri)
        {
            continue;
        }

        lsp_range range{
          .start = {.line = 0, .character = 0},
          .end = {.line = 0, .character = 1}};

        if(diag.span.has_value())
        {
            range = to_lsp_range(*diag.span, source);
        }

        std::string full_message = diag.message;
        if(diag.label.has_value())
        {
            full_message += std::format(" ({})", *diag.label);
        }

        result.push_back(lsp_diagnostic{
          .range = range,
          .severity = to_lsp_severity(diag.sev),
          .message = std::move(full_message),
          .source = "slang"});
    }

    return result;
}

std::string format_publish_diagnostics(
  const std::string& uri,
  const std::vector<lsp_diagnostic>& diagnostics)
{
    std::string diags_json = "[";
    for(std::size_t i = 0; i < diagnostics.size(); ++i)
    {
        if(i > 0)
        {
            diags_json += ",";
        }

        const auto& d = diagnostics[i];
        diags_json += std::format(
          "{{\"range\":{{\"start\":{{\"line\":{},\"character\":{}}},\"end\":{{\"line\":{},\"character\":{}}}}},\"severity\":{},\"message\":\"{}\",\"source\":\"{}\"}}",
          d.range.start.line,
          d.range.start.character,
          d.range.end.line,
          d.range.end.character,
          static_cast<int>(d.severity),
          escape_json_string(d.message),
          escape_json_string(d.source));
    }
    diags_json += "]";

    std::string params_json = std::format(
      "{{\"uri\":\"{}\",\"diagnostics\":{}}}",
      escape_json_string(uri),
      diags_json);

    return make_notification("textDocument/publishDiagnostics", params_json);
}

}    // namespace slang::lsp
