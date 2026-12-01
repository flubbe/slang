/**
 * slang - a simple scripting language.
 *
 * LSP diagnostics bridge and serialization.
 *
 * \author Felix Lubbe
 * \copyright Copyright (c) 2026
 * \license Distributed under the MIT software license (see accompanying LICENSE.txt).
 */

#pragma once

#include <cstddef>
#include <string>
#include <string_view>
#include <vector>

#include "compiler/diagnostics.h"

namespace slang::lsp
{

/** 0-based position in an LSP text document. */
struct lsp_position
{
    std::size_t line{0};
    std::size_t character{0};
};

/** 0-based range in an LSP text document. */
struct lsp_range
{
    lsp_position start;
    lsp_position end;
};

/** LSP Location (URI and range). */
struct lsp_location
{
    std::string uri;
    lsp_range range;
};

/** Standard LSP diagnostic severities. */
enum class lsp_diagnostic_severity : int
{
    error = 1,
    warning = 2,
    information = 3,
    hint = 4
};

/** An LSP diagnostic. */
struct lsp_diagnostic
{
    lsp_range range;
    lsp_diagnostic_severity severity{lsp_diagnostic_severity::error};
    std::string message;
    std::string source{"slang"};
};

/** Convert compiler diagnostic severity to LSP severity. */
lsp_diagnostic_severity to_lsp_severity(slang::compiler::diagnostics::severity s);

/** Convert compiler source_span to LSP range. */
lsp_range to_lsp_range(
  const slang::compiler::diagnostics::source_span& span,
  std::string_view source);

/** Return the number of UTF-16 code units in a UTF-8 string. */
std::size_t utf16_length(std::string_view text);

/** Convert an LSP position to a UTF-8 byte offset in source. */
std::size_t position_to_offset(
  std::string_view source,
  lsp_position pos);

/** Convert a UTF-8 byte offset to an LSP position. */
lsp_position offset_to_position(
  std::string_view source,
  std::size_t offset);

/** Convert a compiler source location to an LSP position. */
lsp_position to_lsp_position(
  std::string_view source,
  slang::source_location location);

/**
 * Run compiler front-end passes on document source text and return the
 * resulting LSP diagnostics.
 *
 * @param uri Document URI.
 * @param source Document source code.
 * @param search_paths Additional directories used to resolve imports.
 * @return List of LSP diagnostics.
 */
std::vector<lsp_diagnostic> compute_diagnostics(
  const std::string& uri,
  const std::string& source,
  const std::vector<std::string>& search_paths = {});

/**
 * Format a `textDocument/publishDiagnostics` notification for sending to the client.
 *
 * @param uri Document URI.
 * @param diagnostics List of diagnostics (empty list clears existing diagnostics).
 * @return Serialized JSON-RPC notification.
 */
std::string format_publish_diagnostics(
  const std::string& uri,
  const std::vector<lsp_diagnostic>& diagnostics);

}    // namespace slang::lsp
