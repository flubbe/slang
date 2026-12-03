/**
 * slang - a simple scripting language.
 *
 * Compiler error types.
 *
 * \author Felix Lubbe
 * \copyright Copyright (c) 2026
 * \license Distributed under the MIT software license (see accompanying LICENSE.txt).
 */

#pragma once

#include <format>
#include <optional>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

#include "shared/location.h"

namespace slang
{

/**
 * Base for compiler front-end errors that carry a source span.
 *
 * The span is stored on the exception so that a recovery point (e.g. the
 * command line) can turn the error into a rich diagnostic without
 * string-parsing the message.
 */
struct source_error : public std::runtime_error
{
    /** Source span where the error occurred. */
    source_span span{};

    /**
     * An optional secondary span related to the error, e.g. the original
     * declaration for a redefinition. Rendered as a note by the reporting
     * site.
     */
    std::optional<source_span> related_span{};

    /** Label for the related span, e.g. "previous definition". */
    std::optional<std::string> related_label{};

    /**
     * The human-readable message.
     *
     * `what()` carries the message for contexts that print the exception
     * directly; `message` holds the same text for the diagnostics, which
     * render the span separately.
     */
    std::string message{};

    /**
     * An optional "did you mean" suggestion, e.g. the closest matching
     * identifier when the offending name is a typo. Recovered by the
     * diagnostic reporting site and emitted as a help sub-diagnostic.
     */
    std::optional<std::string> did_you_mean{};

    /** Optional span underline label, e.g. "unexpected token", "type mismatch". */
    std::optional<std::string> label{};

    /** Additional secondary notes. */
    std::vector<std::string> notes{};

    /** Additional help messages. */
    std::vector<std::string> help{};

    template<typename Self>
    Self&& with_label(this Self&& self, std::string l)
    {
        self.label = std::move(l);
        return std::forward<Self>(self);
    }

    template<typename Self>
    Self&& with_note(this Self&& self, std::string n)
    {
        self.notes.push_back(std::move(n));
        return std::forward<Self>(self);
    }

    template<typename Self>
    Self&& with_help(this Self&& self, std::string h)
    {
        self.help.push_back(std::move(h));
        return std::forward<Self>(self);
    }

    template<typename Self>
    Self&& with_did_you_mean(this Self&& self, std::string dym)
    {
        self.did_you_mean = std::move(dym);
        return std::forward<Self>(self);
    }

    /** Construct from a message only; the span defaults to the file start. */
    explicit source_error(
      const std::string& m)
    : std::runtime_error{m}
    , message{m}
    {
    }

    /**
     * Construct with a span and message.
     *
     * @param span The span the error refers to.
     * @param m The human-readable message.
     */
    source_error(
      source_span span,
      const std::string& m)
    : std::runtime_error{m}
    , span{span}
    , message{m}
    {
    }
};

/**
 * Internal compiler error for conditions that should never occur.
 *
 * These represent bugs in the compiler itself, not user errors.
 * Used for invariant violations and edge cases that are unreachable
 * under normal operation.
 */
struct internal_error : public std::runtime_error
{
    /** Source span where the error occurred, if available. */
    std::optional<source_span> span{};

    /**
     * An optional secondary span related to the error, rendered as a note
     * by the reporting site.
     */
    std::optional<source_span> related_span{};

    /** Label for the related span. */
    std::optional<std::string> related_label{};

    /**
     * The human-readable message.
     *
     * `what()` carries the message for contexts that print the exception
     * directly; `message` holds the same text for the diagnostics.
     */
    std::string message{};

    /** Construct from a message only; no span. */
    internal_error(
      const std::string& m)
    : std::runtime_error{m}
    , message{m}
    {
    }

    /**
     * Construct with a span and message.
     *
     * @param span The span the error refers to.
     * @param m The human-readable message.
     */
    internal_error(
      source_span span,
      const std::string& m)
    : std::runtime_error{m}
    , span{span}
    , message{m}
    {
    }
};

}    // namespace slang
