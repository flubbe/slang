/**
 * slang - a simple scripting language.
 *
 * The lexer.
 *
 * \author Felix Lubbe
 * \copyright Copyright (c) 2026
 * \license Distributed under the MIT software license (see accompanying LICENSE.txt).
 */

#pragma once

#include <optional>
#include <stdexcept>
#include <string>
#include <variant>

#include "compiler/errors.h"
#include "shared/token.h"
#include "shared/token_stream.h"

namespace slang
{

/**
 * An error during lexing, carrying the source span of the offending input.
 */
struct lexical_error : public source_error
{
    using source_error::source_error;
};

/** The lexer. Generates tokens from an input string. */
class lexer
{
    /** Lexer input. */
    std::string input;

    /** Current position in the input string, as a byte offset. */
    std::size_t position{0};

protected:
    /**
     * Look ahead one character.
     *
     * @return The next character, or std::nullopt if the end of the stream was reached.
     */
    [[nodiscard]]
    std::optional<char> peek() const
    {
        if(position >= input.size())
        {
            return std::nullopt;
        }

        return input[position];
    }

    /**
     * Look ahead two characters.
     *
     * @return The character after next, or std::nullopt if the end of the stream was reached.
     */
    [[nodiscard]]
    std::optional<char> peek_next() const
    {
        if(position + 1 >= input.size())
        {
            return std::nullopt;
        }

        return input[position + 1];
    }

    /**
     * Get a character and advance the current position.
     *
     * @return The character at the current position, or std::nullopt if the end of the stream was reached.
     */
    std::optional<char> get()
    {
        if(position >= input.size())
        {
            return std::nullopt;
        }

        return input[position++];
    }

public:
    /** Construct a new lexer instance. */
    lexer()
    {
    }

    /**
     * Construct a new lexer instance with an input string.
     *
     * @param str The input string.
     */
    explicit lexer(
      std::string str)
    : input{std::move(str)}
    {
    }

    /** Copy and move constructors. */
    lexer(const lexer&) = default;
    lexer(lexer&&) = default;

    /** Destructor. */
    ~lexer() = default;

    /** Assignments. */
    lexer& operator=(const lexer&) = default;
    lexer& operator=(lexer&&) = default;

    /**
     * Set the input string.
     *
     * @param str The new input string. This is copied into the lexer.
     */
    void set_input(
      const std::string& str)
    {
        input = str;
        position = 0;
    }

    /**
     * Check if we are at the input string's end.
     *
     * @return Whether we are at the input string's end.
     */
    [[nodiscard]]
    bool eof() const
    {
        return position >= input.size();
    }

    /**
     * Get the next tokens.
     *
     * @return The token produced by the lexer, or `std::nullopt` if the end of the stream was reached.
     * @throws `lexical_error` on errors, including eof.
     */
    std::optional<token> next();

    /**
     * Lex all input into a token stream.
     *
     * @param input The input string.
     * @returns Returns a token stream.
     */
    static token_stream lex(
      std::string_view input);

    /**
     * Get the current byte offset.
     *
     * @return The current byte offset.
     */
    [[nodiscard]]
    std::size_t get_offset() const
    {
        return position;
    }

    /**
     * Return the input.
     *
     * @return The lexer's input string.
     */
    [[nodiscard]]
    const std::string& get_input() const
    {
        return input;
    }
};

}    // namespace slang
