/**
 * slang - a simple scripting language.
 *
 * The parser. Generates an AST from a token stream.
 *
 * \author Felix Lubbe
 * \copyright Copyright (c) 2026
 * \license Distributed under the MIT software license (see accompanying LICENSE.txt).
 */

#pragma once

#include <optional>
#include <stdexcept>
#include <string_view>
#include <utility>
#include <vector>

#include "ast/ast.h"
#include "compiler/errors.h"
#include "shared/token_stream.h"

namespace slang
{

/**
 * An error during parsing.
 *
 * Carries the source span of the offending input so the diagnostics can
 * render a precise snippet.
 */
struct parser_error : public slang::source_error
{
    using slang::source_error::source_error;

    /**
     * Construct a parser_error from the offending token.
     *
     * @param tok The token where the error occured.
     * @param message The error message.
     */
    parser_error(
      const token& tok,
      const std::string& message)
    : source_error{tok.span, message}
    {
    }
};

/** A syntax error. */
struct syntax_error : public slang::source_error
{
    using slang::source_error::source_error;

    /**
     * Construct a syntax_error from the offending token.
     *
     * @param tok The token where the error occured.
     * @param message The error message.
     */
    syntax_error(
      const token& tok,
      const std::string& message)
    : source_error{tok.span, message}
    {
    }
};

/** Operator associativity. */
enum class associativity : std::uint8_t
{
    left_to_right,
    right_to_left
};

/**
 * Name for incomplete member accesses parsed in completion mode.
 * Only produced by the parser when a completion hint is set.
 */
inline constexpr std::string_view incomplete_member_name = "<incomplete member>";

/**
 * Completion hint for LSP-driven parsing.
 *
 * When enabled, the parser tolerates an incomplete member access at the
 * cursor: `expr.` followed by a non-identifier token parses to a member
 * access whose right-hand side is a variable reference named
 * `incomplete_member_name`. An identifier token spanning the cursor is
 * replaced by the same reserved name, so the access being completed can
 * be found in the AST without patching the source text.
 */
struct completion_hint
{
    /** Whether completion mode is enabled. */
    bool enabled{false};

    /** Cursor byte offset for incomplete member accesses. */
    std::size_t cursor{0};

    /**
     * Check whether a token spans the completion cursor. The cursor may
     * sit anywhere inside the token, including directly after its last
     * character (the position while typing an identifier).
     *
     * @param tok The token to check.
     * @return Returns true if the token spans the cursor.
     */
    bool spans_cursor(const token& tok) const
    {
        return tok.span.touches(cursor);
    }
};

/**
 * This class implements a recursive descent LL(1) parser.
 * It turns a token stream into an abstract syntax tree.
 */
class parser
{
protected:
    /** The token stream being parsed. */
    std::optional<token_stream> tokens{std::nullopt};

    /** Current position in the token stream. */
    std::size_t token_index{0};

    /** The parsed AST. */
    std::shared_ptr<ast::translation_unit> ast{};

    /** Token buffer. */
    std::optional<token> current_token{std::nullopt};

    /**
     * Whether struct initializers are currently disallowed.
     *
     * Set while parsing the condition of an `if`/`while` statement: the
     * condition is an "expression except struct initializer", so that a
     * '{' following the condition starts the statement's block instead
     * of a struct initializer. The restriction is lifted inside balanced
     * delimiters (parentheses, brackets), where the ambiguity with a
     * following block cannot arise.
     */
    bool no_struct_initializer{false};

    /** Completion hint, see `completion_hint`. Disabled by default. */
    completion_hint completion{};

    /** Find the closing delimiter matching a source-stream delimiter. */
    std::optional<std::size_t> find_matching_delimiter(
      std::size_t opening_index,
      std::string_view opening,
      std::string_view closing) const;

    /**
     * Check whether the current '{' definitely starts a struct
     * initializer: '{' identifier ',' or '{' identifier ':' cannot
     * start a block (cf. Rust's `is_likely_struct_lit`), so the braces
     * must belong to a struct initializer. Braces that are ambiguous
     * with a block (e.g. '{' literal ... '}') are not detected; the
     * '{' then starts a block.
     *
     * @return Returns true if the braces following an identifier
     *     definitely start a struct initializer rather than a block.
     */
    bool starts_struct_initializer() const;

    /** Copy a half-open range from the parser-owned source token stream. */
    token_stream copy_token_range(
      std::size_t begin,
      std::size_t end) const;

    /**
     * Get the next token and store it in the token buffer `current_token`.
     *
     * At the end of the stream, stores and returns the parser-owned
     * EOF token. This gives parsing routines a stable lookahead
     * token without adding an EOF token to the source token stream.
     *
     * @return Returns the read token, or the end-of-input token.
     * @throws A `parser_error` if no token stream is set.
     */
    token get_next_token()
    {
        if(!tokens.has_value())
        {
            throw parser_error{
              "No token stream set for parsing."};
        }

        if(tokens->empty()
           || tokens->back().type != token_type::eof)
        {
            throw parser_error{
              "Token stream does not end with EOF."};
        }

        if(token_index < tokens->size())
        {
            current_token = (*tokens)[token_index++];

            if(current_token->type == token_type::eof)
            {
                --token_index;
            }
        }
        else
        {
            current_token = tokens->back();
        }

        return *current_token;
    }

    /**
     * Get the byte offset one past the last character of the last
     * consumed token.
     *
     * @return Returns the end offset of the last consumed token.
     */
    std::size_t last_consumed_offset() const
    {
        // `current_token` equals `(*tokens)[token_index - 1]`, except for
        // the EOF token, which is not consumed (see `get_next_token`).
        const bool current_is_eof = current_token.has_value() && current_token->type == token_type::eof;
        const std::size_t last = current_is_eof ? token_index - 1 : token_index - 2;

        if(last >= tokens->size())
        {
            return current_token.has_value() ? current_token->span.end : 0;
        }

        return (*tokens)[last].span.end;
    }

    /**
     * Get the precedence value for the current token.
     *
     * @return The precedence value for the current token. Returns -1 if the current token is not a binary operator.
     */
    int get_token_precedence() const;

    /**
     * Get the associativity for the current token.
     *
     * @return The associativity for the current token, or std::nullopt.
     */
    std::optional<
      associativity>
      get_token_associativity() const;

    /** Parse a top level statement. */
    std::unique_ptr<
      ast::expression>
      parse_top_level_statement();

    /** Parse an import statement. */
    std::unique_ptr<
      ast::import_statement>
      parse_import();

    /** Parse a function prototype. */
    std::unique_ptr<
      ast::prototype_ast>
      parse_prototype();

    /** Parse a function definition. */
    std::unique_ptr<
      ast::function_expression>
      parse_definition();

    /** Parse an impl block. */
    std::unique_ptr<
      ast::impl_block_expression>
      parse_impl();

    /** Parse a variable declaration. */
    std::unique_ptr<
      ast::variable_declaration_expression>
      parse_variable();

    /** Parse a constant expression. */
    std::unique_ptr<
      ast::constant_declaration_expression>
      parse_const();

    /**
     * Parse a type.
     *
     * @param parse_array_suffix Whether to parse the array suffix.
     * @return Returns a type expression.
     * */
    std::unique_ptr<
      ast::type_expression>
      parse_type(
        bool parse_array_suffix = true);

    /** Parse an array initializer expression. */
    std::unique_ptr<
      ast::array_initializer_expression>
      parse_array_initializer_expression();

    /** Parse a struct definition. */
    std::unique_ptr<
      ast::struct_definition_expression>
      parse_struct();

    /** Parse a compiler directive. */
    std::pair<
      token,
      std::vector<
        std::pair<token, token>>>
      get_directive();

    /**
     * Parse any block of expressions between { and }.
     *
     * Function definitions don't skip the closing brace, since that is done
     * by the parser loop.
     *
     * @param skip_closing_brace Whether to skip the block's closing brace.
     */
    std::unique_ptr<
      ast::block>
      parse_block(
        bool skip_closing_brace = true);

    /**
     * Parse a statement in a block. Returns an empty `std::unique_ptr`
     * if the statement was empty.
     */
    std::unique_ptr<
      ast::expression>
      parse_block_stmt();

    /** Parse a primary expression. */
    std::unique_ptr<
      ast::expression>
      parse_primary();

    /** Parse the right-hand side of a binary operator expression. */
    std::unique_ptr<
      ast::expression>
      parse_bin_op_rhs(
        int prec,
        std::unique_ptr<ast::expression> lhs);

    /**
     * Parse a unary operator expression.
     *
     * @param allow_type_cast Whether an `as` type cast may follow the
     *     expression. Casts bind looser than the unary operators
     *     (`-x as T` is `(-x) as T`), so the operand of a unary
     *     operator is parsed with casts disallowed; the cast then
     *     applies to the whole unary expression.
     */
    std::unique_ptr<
      ast::expression>
      parse_unary(
        bool allow_type_cast = true);

    /** Parse the new operator. */
    std::unique_ptr<
      ast::expression>
      parse_new();

    /** Parse identifier expression. */
    std::unique_ptr<
      ast::expression>
      parse_identifier_expression();

    /** Parse a member access expression. */
    std::unique_ptr<
      ast::expression>
      parse_access_expression(
        std::unique_ptr<ast::expression> lhs);

    /**
     * Parse the postfix chain of an expression: member access
     * (`.field`) and subscripts (`[expr]`), left to right.
     *
     * @param span The span to attach to subscript expressions.
     * @param expr The expression the chain applies to.
     */
    std::unique_ptr<
      ast::expression>
      parse_postfix_chain(
        source_span span,
        std::unique_ptr<ast::expression> expr);

    /** Parse literal expression. */
    std::unique_ptr<
      ast::literal_expression>
      parse_literal_expression();

    /** Parse parenthesized expression. */
    std::unique_ptr<
      ast::expression>
      parse_paren_expression();

    /** Parse expression. */
    std::unique_ptr<
      ast::expression>
      parse_expression();

    /** Parse a type cast expression. */
    std::unique_ptr<
      ast::expression>
      parse_type_cast_expression(
        std::unique_ptr<ast::expression> expr);

    /** Parse an if statement. */
    std::unique_ptr<
      ast::if_statement>
      parse_if();

    /** Parse an while statement. */
    std::unique_ptr<
      ast::expression>
      parse_while();

    /** Parse an break statement. */
    std::unique_ptr<
      ast::expression>
      parse_break();

    /** Parse an continue statement. */
    std::unique_ptr<
      ast::expression>
      parse_continue();

    /** Parse an return statement. */
    std::unique_ptr<
      ast::return_statement>
      parse_return();

    /** Parse a macro. */
    std::unique_ptr<
      ast::macro_expression>
      parse_macro();

    /** Parse a macro rule and capture its token-pattern metadata. */
    std::unique_ptr<
      ast::macro_rule>
      parse_macro_rule();

public:
    /** Default constructor. */
    parser() = default;

    /** Construct a parser for a token stream. */
    explicit parser(
      token_stream tokens)
    : tokens{std::move(tokens)}
    {
    }

    /** Copy and move constructors. */
    parser(const parser&) = delete;
    parser(parser&&) = default;

    /** Destructor. */
    ~parser() = default;

    /** Assignment. */
    parser& operator=(const parser&) = delete;
    parser& operator=(parser&&) = default;

    /**
     * Parse tokens from a token stream into an abstract syntax tree.
     *
     * @param tokens The token stream to parse.
     * @param hint Optional completion hint enabling completion-mode parsing.
     */
    void parse(
      token_stream tokens,
      const completion_hint& hint = completion_hint{});

    /** Get the AST. */
    std::shared_ptr<
      ast::translation_unit>
      get_ast() const
    {
        return ast;
    }

    /**
     * Parse exactly one expression from a token stream.
     *
     * @param tokens The token stream containing the expression.
     * @return The parsed expression.
     * @throws A syntax_error if the stream is empty, the expression is
     *     invalid, or tokens remain after the expression.
     */
    static std::unique_ptr<
      ast::expression>
      parse_expression(
        token_stream tokens);

    /**
     * Parse exactly one block from a token stream.
     *
     * @param tokens The token stream containing the block.
     * @return The parsed block.
     * @throws A syntax_error if the stream does not contain exactly one block.
     */
    static std::unique_ptr<
      ast::block>
      parse_block_expression(
        token_stream tokens);
};

}    // namespace slang
