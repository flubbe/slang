/**
 * slang - a simple scripting language.
 *
 * the parser. generates an AST from the lexer output.
 *
 * \author Felix Lubbe
 * \copyright Copyright (c) 2026
 * \license Distributed under the MIT software license (see accompanying LICENSE.txt).
 */

#include <set>

#include "compiler/diagnostics.h"
#include "shared/type_utils.h"
#include "parser.h"

// FIXME This is not ideal, but we need to access `current_token` a lot in this file,
//       and there are checks for validation.
// NOLINTBEGIN(bugprone-unchecked-optional-access)

namespace diag = slang::compiler::diagnostics;
namespace ty = slang::typing;

namespace slang
{

/*
 * Keyword list.
 */

// clang-format off
static const std::set<std::string> keywords = {
  "import", 
  "let", 
  "i8", "i16", "i32", "i64", "f32", "f64", "str", 
  "void", 
  "as", 
  "struct", "null",
  "fn", "return", 
  "if", "else", 
  "while", "break", "continue",
  "macro",
  "impl"
};
// clang-format on

/** Check whether a given string is a keyword. */
static bool is_keyword(const std::string& s)
{
    return keywords.contains(s);
}

/**
 * Check whether a name can be used as an identifier and throw a syntax_error
 * if this is not the case.
 *
 * @param tok The token to validate.
 */
static void validate_identifier_name(const token& tok)
{
    // we probably already know this, but validate anyway.
    if(tok.type != token_type::identifier
       && tok.type != token_type::macro_identifier
       && tok.type != token_type::macro_name)
    {
        throw syntax_error(
          tok,
          std::format(
            "Expected <identifier>, got {}.",
            tok.describe()))
          .with_label("expected identifier");
    }

    if(is_keyword(tok.s))
    {
        throw syntax_error(
          tok,
          std::format(
            "Expected <identifier>, got keyword '{}'.",
            tok.s))
          .with_label("keyword used as identifier");
    }
}

/**
 * Check whether a name can be used as a type name and throw a syntax_error
 * if this is not the case.
 *
 * @param tok The token to validate.
 */
static void validate_base_type(const token& tok)
{
    if(tok.type != token_type::identifier)
    {
        throw syntax_error(
          tok,
          std::format(
            "Expected <type>, got {}.",
            tok.describe()))
          .with_label("expected type");
    }

    // check built-in types.
    if(ty::is_builtin_type(tok.s))
    {
        return;
    }

    // check for keywords.
    if(is_keyword(tok.s))
    {
        auto err = syntax_error(
                     tok,
                     std::format(
                       "Expected <type>, got keyword '{}'.",
                       tok.s))
                     .with_label("keyword used as type");

        static const std::vector<std::string> builtin_types = {
          "i8", "i16", "i32", "i64", "f32", "f64", "str", "void"};

        if(auto hint = diag::find_closest_match(tok.s, builtin_types))
        {
            err.did_you_mean = *hint;
        }

        throw err;
    }
}

/*
 * Parser implementation.
 */

std::optional<std::size_t> parser::find_matching_delimiter(
  std::size_t opening_index,
  std::string_view opening,
  std::string_view closing) const
{
    if(!tokens.has_value()
       || opening_index >= tokens->size()
       || (*tokens)[opening_index].s != opening)
    {
        return std::nullopt;
    }

    std::size_t depth{0};
    for(std::size_t i = opening_index; i < tokens->size(); ++i)
    {
        if((*tokens)[i].s == opening)
        {
            ++depth;
        }
        else if((*tokens)[i].s == closing)
        {
            --depth;
            if(depth == 0)
            {
                return i;
            }
        }
    }

    return std::nullopt;
}

token_stream parser::copy_token_range(
  std::size_t begin,
  std::size_t end) const
{
    if(!tokens.has_value()
       || begin > end
       || end > tokens->size())
    {
        throw parser_error("Invalid token-stream capture range.");
    }

    std::vector<token> captured;
    captured.reserve(end - begin);
    for(std::size_t i = begin; i < end; ++i)
    {
        captured.emplace_back((*tokens)[i]);
    }

    return token_stream{std::move(captured)};
}

std::unique_ptr<ast::expression> parser::parse_top_level_statement()
{
    if(current_token->s == "#")
    {
        auto directive = get_directive();

        auto expr = std::make_unique<ast::directive_expression>(
          std::move(directive.first),
          std::move(directive.second),
          parse_top_level_statement());

        return expr;
    }

    if(current_token->s == "import")
    {
        return parse_import();
    }

    if(current_token->s == "struct")
    {
        return parse_struct();
    }

    if(current_token->s == "impl")
    {
        return parse_impl();
    }

    if(current_token->s == "let")
    {
        throw syntax_error(
          *current_token,
          "Local variable declarations are not allowed at the top level. Use 'const' for module-level constants, or declare variables inside a function body.")
          .with_label("not allowed at top level");
    }

    if(current_token->s == "const")
    {
        return parse_const();
    }

    if(current_token->s == "fn")
    {
        return parse_definition();
    }

    if(current_token->s == "macro")
    {
        return parse_macro();
    }

    auto err = syntax_error(
                 *current_token,
                 std::format(
                   "Unexpected token '{}'",
                   current_token->s))
                 .with_label("unexpected token");

    static const std::vector<std::string> top_level_keywords = {
      "import", "struct", "const", "fn", "macro", "impl"};

    if(auto hint = diag::find_closest_match(current_token->s, top_level_keywords))
    {
        err.did_you_mean = *hint;
    }

    throw err;
}

// import ::= 'import' path_expr ';'
// path_expr ::= path | path '::' path_expr
std::unique_ptr<ast::import_statement> parser::parse_import()
{
    get_next_token();    // skip "import" token.

    // parse path.
    std::vector<token> import_path;
    while(true)
    {
        if(current_token->type != token_type::identifier)
        {
            throw syntax_error(
              *current_token,
              std::format(
                "Expected <identifier>, got {}.",
                current_token->describe()));
        }
        import_path.emplace_back(*current_token);

        token last_token = *current_token;    // store token for error reporting
        get_next_token();

        if(current_token->type == token_type::eof)
        {
            throw syntax_error(
              last_token,
              "Expected ';'.");
        }

        if(current_token->s == ";")
        {
            break;
        }

        if(current_token->s == "::")
        {
            get_next_token();    // skip "::"
            continue;
        }

        throw syntax_error(
          *current_token,
          std::format(
            "Expected ';', got {}.",
            current_token->describe()));
    }

    return std::make_unique<ast::import_statement>(
      std::move(import_path));
}

// prototype ::= 'fn' identifier '(' args ')' -> return_type
// args ::= identifier ':' type_id | identifier ':' type_id ',' args
std::unique_ptr<ast::prototype_ast> parser::parse_prototype()
{
    source_span loc = current_token->span;
    get_next_token();    // skip "fn" token.
    if(current_token->type != token_type::identifier)
    {
        throw syntax_error(
          *current_token,
          "Expected <identifier>.");
    }

    token name = *current_token;
    validate_identifier_name(name);

    get_next_token();
    if(current_token->s != "(")
    {
        throw syntax_error(
          *current_token,
          std::format(
            "Expected '(', got {}.",
            current_token->describe()));
    }

    get_next_token();
    std::vector<
      std::tuple<
        token,
        sema::symbol_id,
        std::unique_ptr<ast::type_expression>>>
      args;
    while(true)
    {
        if(current_token->type != token_type::identifier)
        {
            break;
        }

        token arg_name = *current_token;
        validate_identifier_name(arg_name);

        get_next_token();
        if(current_token->s != ":")
        {
            throw syntax_error(
              *current_token,
              std::format(
                "Expected ':', got {}.",
                current_token->describe()));
        }

        get_next_token();

        auto arg_type = parse_type();
        args.emplace_back(
          std::move(arg_name),
          sema::symbol_id::invalid,
          std::move(arg_type));

        if(current_token->s != ",")
        {
            break;
        }

        get_next_token();    // skip ","
    }

    if(current_token->s != ")")
    {
        throw syntax_error(
          *current_token,
          std::format(
            "Expected ')', got {}.",
            current_token->describe()));
    }
    get_next_token();    // skip ')'

    if(current_token->s != "->")
    {
        throw syntax_error(
          *current_token,
          std::format(
            "Expected '->', got {}.",
            current_token->describe()));
    }
    get_next_token();    // skip '->'

    auto return_type = parse_type();
    return std::make_unique<ast::prototype_ast>(
      loc,
      std::move(name),
      std::move(args),
      std::move(return_type));
}

// function ::= prototype ';'
//            | prototype block_expr
std::unique_ptr<ast::function_expression> parser::parse_definition()
{
    source_span loc = current_token->span;
    std::unique_ptr<ast::prototype_ast> proto = parse_prototype();
    if(current_token->type == token_type::eof)
    {
        throw syntax_error(
          current_token->span,
          "expected function body; found EOF.")
          .with_label("expected function body")
          .with_help("expected a body surrounded by '{' and '}' or a ';' for a declaration");
    }

    // check if we have a function body.
    if(current_token->s == ";")
    {
        return std::make_unique<ast::function_expression>(
          loc,
          std::move(proto),
          nullptr);
    }
    return std::make_unique<ast::function_expression>(
      loc,
      std::move(proto),
      parse_block(false));
}

// impl ::= 'impl' identifier '{' function* '}'
std::unique_ptr<ast::impl_block_expression> parser::parse_impl()
{
    source_span loc = current_token->span;
    get_next_token();    // skip "impl" token.

    if(current_token->type != token_type::identifier)
    {
        throw syntax_error(
          *current_token,
          std::format(
            "Expected <identifier>, got {}.",
            current_token->describe()));
    }

    token type_name = *current_token;
    validate_identifier_name(type_name);

    get_next_token();

    if(current_token->s != "{")
    {
        throw syntax_error(
          *current_token,
          std::format(
            "Expected '{{', got {}.",
            current_token->describe()));
    }

    get_next_token();

    std::vector<std::unique_ptr<ast::function_expression>> methods;
    while(current_token->s != "}")
    {
        if(current_token->type == token_type::eof)
        {
            throw syntax_error(
              current_token->span,
              "Expected '}' or a function definition; found EOF.")
              .with_label("expected '}'");
        }

        if(current_token->s != "fn")
        {
            throw syntax_error(
              *current_token,
              std::format(
                "Expected 'fn' in impl block, got {}.",
                current_token->describe()));
        }

        auto method = parse_definition();

        if(method->get_body() == nullptr)
        {
            throw syntax_error(
              *current_token,
              "Expected a function body in impl block.")
              .with_label("expected function body");
        }

        // NOTE parse_definition leaves the body's closing brace to the
        //      caller (the top-level parser loop consumes it); consume it
        //      here, since the impl block's loop needs to see the block's
        //      closing brace.
        if(current_token->s != "}")
        {
            throw syntax_error(
              *current_token,
              std::format(
                "Expected '}}', got {}.",
                current_token->describe()));
        }
        get_next_token();

        methods.push_back(std::move(method));
    }

    // NOTE The closing '}' is left as the current token, like
    //      parse_definition does: the top-level parser loop consumes it.
    return std::make_unique<ast::impl_block_expression>(
      loc,
      std::move(type_name),
      std::move(methods));
}

// variable_decl ::= 'let' identifier ':' identifier
//                 | 'let' identifier ':' identifier = expression
//                 | 'let' identifier ':' [identifier] = expression
std::unique_ptr<ast::variable_declaration_expression> parser::parse_variable()
{
    source_span loc = current_token->span;
    get_next_token();    // skip 'let'.
    if(current_token->type != token_type::identifier)
    {
        throw syntax_error(
          *current_token,
          "Expected <identifier>.");
    }

    token name = *current_token;
    validate_identifier_name(name);

    get_next_token();
    if(current_token->s != ":")
    {
        throw syntax_error(
          *current_token,
          std::format(
            "Expected ': <identifier>', got {}.",
            current_token->describe()));
    }

    get_next_token();
    if(current_token->type != token_type::identifier)
    {
        throw syntax_error(
          *current_token,
          std::format(
            "Expected '<identifier>', got {}.",
            current_token->describe()));
    }

    auto type = parse_type();
    if(current_token->s == ";")
    {
        return std::make_unique<ast::variable_declaration_expression>(
          loc,
          std::move(name),
          std::move(type),
          nullptr);
    }

    if(current_token->s == "=")
    {
        get_next_token();    // skip '='.

        auto expr = parse_expression();
        if(current_token->s != ";")
        {
            throw syntax_error(
              *current_token,
              std::format(
                "Expected ';', got {}.",
                current_token->describe()));
        }

        return std::make_unique<ast::variable_declaration_expression>(
          loc,
          std::move(name),
          std::move(type),
          std::move(expr));
    }

    throw syntax_error(
      *current_token,
      std::format(
        "Expected '=', got {}.",
        current_token->describe()));
}

// const_def ::= 'const' identifier ':' identifier '=' literal_expression
std::unique_ptr<ast::constant_declaration_expression> parser::parse_const()
{
    source_span loc = current_token->span;
    get_next_token();    // skip 'const'.
    if(current_token->type != token_type::identifier)
    {
        throw syntax_error(
          *current_token,
          "Expected <identifier>.");
    }

    token name = *current_token;
    validate_identifier_name(name);

    get_next_token();
    if(current_token->s != ":")
    {
        throw syntax_error(
          *current_token,
          std::format(
            "Expected ': <identifier>', got {}.",
            current_token->describe()));
    }

    get_next_token();
    if(current_token->type != token_type::identifier)
    {
        throw syntax_error(
          *current_token,
          std::format(
            "Expected '<identifier>', got {}.",
            current_token->describe()));
    }

    auto type = parse_type();
    if(current_token->s != "=")
    {
        throw syntax_error(
          *current_token,
          std::format(
            "Expected '=' for constant initialization, got {}.",
            current_token->describe()));
    }

    get_next_token();    // skip '='.

    auto expr = parse_expression();
    if(current_token->s != ";")
    {
        throw syntax_error(
          *current_token,
          std::format(
            "Expected ';', got {}.",
            current_token->describe()));
    }

    return std::make_unique<ast::constant_declaration_expression>(
      loc,
      std::move(name),
      std::move(type),
      std::move(expr));
}

std::unique_ptr<ast::type_expression> parser::parse_type(
  bool parse_array_suffix)
{
    bool is_array_type{false};
    auto span = current_token->span;

    if(current_token->type != token_type::identifier)
    {
        throw syntax_error(
          *current_token,
          std::format(
            "Expected '<identifier>', got {}.",
            current_token->describe()));
    }

    std::vector<token> components;
    while(true)
    {
        if(current_token->type != token_type::identifier)
        {
            throw syntax_error(
              *current_token,
              std::format(
                "Expected '<identifier>', got {}.",
                current_token->describe()));
        }

        components.emplace_back(*current_token);
        get_next_token();

        if(current_token->s != "::")
        {
            break;
        }

        get_next_token();
    }

    // parse array suffix.
    if(parse_array_suffix)
    {
        if(current_token->s == "[")
        {
            get_next_token();
            is_array_type = true;

            if(current_token->s != "]")
            {
                throw syntax_error(
                  *current_token,
                  std::format(
                    "Expected ']', got {}.",
                    current_token->describe()));
            }
            get_next_token();
        }
    }

    validate_base_type(components.back());

    token type = components.back();
    components.pop_back();

    return std::make_unique<ast::type_expression>(
      span,
      std::move(type),
      std::move(components),
      is_array_type);
}

// array_initializer_expr ::= '[' exprs ']'
// exprs ::= expression ',' exprs
//         | expression
std::unique_ptr<ast::array_initializer_expression> parser::parse_array_initializer_expression()
{
    source_span loc = current_token->span;
    get_next_token();    // skip '['.

    std::vector<std::unique_ptr<ast::expression>> exprs;
    while(true)
    {
        // An empty initializer '[]' and a trailing comma '[1, 2, ]'
        // are allowed.
        if(current_token->s == "]")
        {
            get_next_token();    // skip ']'
            break;
        }

        // Inside the array initializer, the "no struct initializer"
        // restriction of a control-flow condition does not apply: the
        // elements are delimited by brackets.
        const bool saved_no_struct_initializer = no_struct_initializer;
        no_struct_initializer = false;
        exprs.emplace_back(parse_expression());
        no_struct_initializer = saved_no_struct_initializer;

        if(current_token->s == "]")
        {
            // skip ']';
            get_next_token();
            break;
        }

        if(current_token->s == ",")
        {
            get_next_token();    // skip ','.
        }
        else
        {
            throw syntax_error(
              *current_token,
              std::format(
                "Expected ',' or ']', got {}.",
                current_token->describe()));
        }
    }

    return std::make_unique<ast::array_initializer_expression>(
      loc,
      std::move(exprs));
}

// struct_expr ::= 'struct' identifier '{' variable_declaration* '}'
// variable_declaration ::= identifier ':' type
std::unique_ptr<ast::struct_definition_expression> parser::parse_struct()
{
    source_span loc = current_token->span;
    get_next_token();    // skip 'struct'.
    if(current_token->type != token_type::identifier)
    {
        throw syntax_error(
          *current_token,
          std::format(
            "Expected '<identifier>', got {}.",
            current_token->describe()));
    }

    token name = *current_token;
    validate_identifier_name(name);

    get_next_token();
    if(current_token->s != "{")
    {
        throw syntax_error(
          *current_token,
          std::format(
            "Expected '{{', got {}.",
            current_token->describe()))
          .with_label("expected '{'")
          .with_help("expected a body surrounded by '{' and '}'");
    }

    get_next_token();    // skip '{'.
    std::vector<std::unique_ptr<ast::variable_declaration_expression>> members;
    while(current_token->s != "}")
    {
        if(current_token->type != token_type::identifier)
        {
            throw syntax_error(
              *current_token,
              std::format(
                "Expected '<identifier>' or '}}', got {}.",
                current_token->describe()));
        }

        token member_name = *current_token;
        validate_identifier_name(member_name);

        get_next_token();

        if(current_token->s != ":")
        {
            throw syntax_error(
              *current_token,
              std::format(
                "Expected ': <identifier>', got {}.",
                current_token->describe()));
        }

        get_next_token();    // skip ':'.

        if(current_token->type != token_type::identifier)
        {
            throw syntax_error(
              *current_token,
              std::format(
                "Expected '<identifier>', got {}.",
                current_token->describe()));
        }

        auto member_type = parse_type();
        members.emplace_back(
          std::make_unique<ast::variable_declaration_expression>(
            loc,
            std::move(member_name),
            std::move(member_type),
            nullptr));

        if(current_token->s == "}")
        {
            break;
        }

        if(current_token->s != ",")
        {
            throw syntax_error(
              *current_token,
              std::format(
                "Expected '}}' or ',', got {}.",
                current_token->describe()));
        }

        get_next_token();    // skip ','.
    }

    get_next_token();    // skip "}"

    if(current_token->type == token_type::eof)
    {
        throw syntax_error(
          current_token->span,
          "unexpected EOF after struct definition.");
    }

    return std::make_unique<ast::struct_definition_expression>(
      loc,
      std::move(name),
      std::move(members));
}

// directive ::= '#[' directive '(' args ')' ']'
// args ::= (arg_name '=' arg_value)
//        | (arg_name '=' arg_value) ',' args
std::pair<token, std::vector<std::pair<token, token>>> parser::get_directive()
{
    get_next_token();    // skip '#'.

    if(current_token->s != "[")
    {
        throw syntax_error(
          *current_token,
          std::format(
            "Expected '[', got {}.",
            current_token->describe()));
    }
    get_next_token();

    token name = *current_token;
    if(name.type != token_type::identifier)
    {
        throw syntax_error(
          name,
          std::format(
            "Expected <identifier> as directive name, got {}.",
            name.describe()));
    }
    get_next_token();

    // parse arguments (if any).
    std::vector<std::pair<token, token>> args;
    if(current_token->s == "(")
    {
        get_next_token();    // skip '('
        while(current_token->s != ")")
        {
            token key = *current_token;
            if(key.type != token_type::identifier)
            {
                throw syntax_error(
                  key,
                  "Expected <identifier> as a key in directive.");
            }
            get_next_token();

            token value;
            if(current_token->s != "=")
            {
                // only key, no value.
            }
            else
            {
                // key-value pair.
                get_next_token();

                value = *current_token;
                if(value.type != token_type::fp_literal
                   && value.type != token_type::int_literal
                   && value.type != token_type::str_literal
                   && value.type != token_type::identifier)
                {
                    throw syntax_error(
                      value,
                      std::format(
                        "Value in directive can only be an i32-, f32- or string literal, or an identifier."));
                }
                get_next_token();
            }

            args.emplace_back(std::move(key), std::move(value));
        }
        get_next_token();    // skip ')'
    }

    if(current_token->s != "]")
    {
        throw syntax_error(
          *current_token,
          std::format(
            "Expected ']', got {}.",
            current_token->describe()));
    }
    get_next_token();    // skip ']'

    return std::make_pair(std::move(name), std::move(args));
}

// block_expr ::= '{' stmts_exprs '}'
// stmts_exprs ::= block_expr
//               | (statement | expression ';')
//               | (statement | expression ';') stmts_exprs
// statement ::= if_statement
//             | while_statement
//             | break_statement
//             | continue_statement
//             | return_statement
std::unique_ptr<ast::block> parser::parse_block(bool skip_closing_brace)
{
    source_span loc = current_token->span;
    if(current_token->s != "{")
    {
        throw syntax_error(
          *current_token,
          std::format(
            "Expected '{{', got {}.",
            current_token->describe()))
          .with_label("expected '{'")
          .with_help("expected a body surrounded by '{' and '}'");
    }
    get_next_token();

    std::vector<std::unique_ptr<ast::expression>> stmts;
    while(current_token->s != "}")
    {
        if(current_token->type == token_type::eof)
        {
            throw syntax_error(
              *current_token,
              std::format(
                "Expected '}}', got {}.",
                current_token->describe()));
        }

        std::unique_ptr<ast::expression> stmt;

        if(current_token->s == "#")
        {
            auto directive = get_directive();

            auto directive_stmt = parse_block_stmt();

            if(directive_stmt)
            {
                stmt = std::make_unique<ast::directive_expression>(
                  std::move(directive.first),
                  std::move(directive.second),
                  std::move(directive_stmt));
            }
        }
        else if(current_token->s == "{")
        {
            stmt = parse_block();
        }
        else
        {
            stmt = parse_block_stmt();
        }

        if(stmt)
        {
            // The statement is complete: the last consumed token is the
            // statement's last token (the terminating ';' or closing '}',
            // or the last token in completion mode).
            stmt->set_span({stmt->get_span().start, last_consumed_offset()});

            stmts.emplace_back(std::move(stmt));
        }
    }

    auto result = std::make_unique<ast::block>(
      loc,
      std::move(stmts));
    if(current_token.has_value() && current_token->s == "}")
    {
        result->set_span({result->get_span().start, current_token->span.end});
    }

    if(skip_closing_brace)
    {
        get_next_token();    // skip "}". (We might hit the end of the input.)
    }

    return result;
}

std::unique_ptr<ast::expression> parser::parse_block_stmt()
{
    if(current_token->s == ";")
    {
        get_next_token();
        return {};
    }

    if(current_token->s == "if")
    {
        return parse_if();
    }

    if(current_token->s == "while")
    {
        return parse_while();
    }

    std::unique_ptr<ast::expression> stmt;

    if(current_token->s == "let")
    {
        stmt = parse_variable();
    }
    else if(current_token->s == "break")
    {
        stmt = parse_break();
    }
    else if(current_token->s == "continue")
    {
        stmt = parse_continue();
    }
    else if(current_token->s == "return")
    {
        stmt = parse_return();
    }
    else
    {
        if(is_keyword(current_token->s))
        {
            auto err = syntax_error(
                         *current_token,
                         std::format(
                           "Unexpected keyword '{}'.",
                           current_token->s))
                         .with_label("unexpected keyword");

            static const std::vector<std::string> stmt_keywords = {
              "if", "while", "let", "break", "continue", "return"};

            if(auto hint = diag::find_closest_match(current_token->s, stmt_keywords))
            {
                err.did_you_mean = *hint;
            }

            throw err;
        }

        stmt = std::make_unique<ast::expression_statement>(
          parse_expression());
    }

    if(current_token->s != ";")
    {
        // In completion mode a trailing statement terminator may be missing
        // while the user is typing, e.g. `p.` as the last statement of a block.
        if(!(completion.enabled
             && (current_token->type == token_type::eof
                 || current_token->s == "}")))
        {
            throw syntax_error(
              *current_token,
              std::format(
                "Expected ';', got {}.",
                current_token->describe()))
              .with_label("expected ';'");
        }

        return stmt;
    }
    get_next_token();

    return stmt;
}

// primary_expr ::= identifier_expr | literal_expr | paren_expr
//                | (identifier_expr | literal_expr | paren_expr) as type_expr
std::unique_ptr<ast::expression> parser::parse_primary()
{
    std::unique_ptr<ast::expression> expr;

    if(current_token->type == token_type::identifier
       || current_token->type == token_type::macro_identifier
       || current_token->type == token_type::macro_name)
    {
        expr = parse_identifier_expression();
    }
    else if(current_token->type == token_type::int_literal
            || current_token->type == token_type::fp_literal
            || current_token->type == token_type::str_literal)
    {
        expr = parse_literal_expression();
    }
    else if(current_token->s == "(")
    {
        expr = parse_paren_expression();
    }
    else if(current_token->s == "[")
    {
        expr = parse_array_initializer_expression();
    }
    else
    {
        throw syntax_error(
          *current_token,
          std::format(
            "Expected <primary-expression>, got {}.",
            current_token->describe()));
    }

    return expr;
}

/** Binary operator precedences. */
static const std::unordered_map<std::string, int> bin_op_precedence = {
  // clang-format off
  {".", 12},
  {"*", 11}, {"/", 11}, {"%", 11},
  {"+", 10}, {"-", 10},
  {"<<", 9}, {">>", 9},
  {"<", 8}, {"<=", 8}, {">", 8}, {">=", 8},
  {"==", 7}, {"!=", 7},
  {"&", 6},
  {"^", 5},
  {"|", 4},
  {"&&", 3},
  {"||", 2},
  {"=", 1}, {"+=", 1}, {"-=", 1}, {"*=", 1}, {"/=", 1}, {"%=", 1},
  {"<<=", 1}, {">>=", 1}, {"&=", 1}, {"^=", 1}, {"|=", 1},
  // clang-format on
};

/** Assignment operators. */
static const std::set<std::string> assignment_operators = {
  "=", "+=", "-=", "*=", "/=", "%=", "<<=", ">>=", "&=", "^=", "|="};

int parser::get_token_precedence() const
{
    if(!current_token.has_value())
    {
        return -1;
    }

    auto it = bin_op_precedence.find(current_token->s);
    if(it == bin_op_precedence.end())
    {
        return -1;
    }

    return it->second;
}

/** Binary operator associativities. */
static const std::unordered_map<std::string, associativity> bin_op_associativity = {
  {".", associativity::left_to_right},
  {"*", associativity::left_to_right},
  {"/", associativity::left_to_right},
  {"%", associativity::left_to_right},
  {"+", associativity::left_to_right},
  {"-", associativity::left_to_right},
  {"<<", associativity::left_to_right},
  {">>", associativity::left_to_right},
  {"<", associativity::left_to_right},
  {"<=", associativity::left_to_right},
  {">", associativity::left_to_right},
  {">=", associativity::left_to_right},
  {"==", associativity::left_to_right},
  {"!=", associativity::left_to_right},
  {"&", associativity::left_to_right},
  {"^", associativity::left_to_right},
  {"|", associativity::left_to_right},
  {"&&", associativity::left_to_right},
  {"||", associativity::left_to_right},
  {"=", associativity::right_to_left},
  {"+=", associativity::right_to_left},
  {"-=", associativity::right_to_left},
  {"*=", associativity::right_to_left},
  {"/=", associativity::right_to_left},
  {"%=", associativity::right_to_left},
  {"<<=", associativity::right_to_left},
  {">>=", associativity::right_to_left},
  {"&=", associativity::right_to_left},
  {"^=", associativity::right_to_left},
  {"|=", associativity::right_to_left},
};

std::optional<associativity> parser::get_token_associativity() const
{
    if(!current_token.has_value())
    {
        return std::nullopt;
    }

    auto it = bin_op_associativity.find(current_token->s);
    if(it == bin_op_associativity.end())
    {
        return std::nullopt;
    }

    return it->second;
}

// binoprhs ::= ('+' primary)*
std::unique_ptr<ast::expression> parser::parse_bin_op_rhs(
  int prec,
  std::unique_ptr<ast::expression> lhs)
{
    while(true)
    {
        // Use the left operand's span as the expression's span, so
        // that compound expressions start at their first token.
        source_span loc = lhs->get_span();

        // Method call: a member access followed by '(' — e.g., `p.length(1)`.
        // Desugars into a call expression that takes the accessed expression
        // as receiver; the method symbol is resolved during type checking.
        if(current_token->s == "("
           && !completion.enabled
           && lhs->get_id() == ast::node_identifier::access_expression)
        {
            auto* access = lhs->as_access_expression();

            auto* member_expr = access->get_right_expression();
            if(!member_expr->is_variable_reference())
            {
                throw syntax_error(
                  *current_token,
                  "Expected <identifier> after '.'.");
            }

            token method_name = member_expr->as_variable_reference()->get_name_token();

            get_next_token();    // skip "("

            std::vector<std::unique_ptr<ast::expression>> args;
            if(current_token->s != ")")
            {
                while(true)
                {
                    args.emplace_back(parse_expression());

                    if(current_token->s == ")")
                    {
                        break;
                    }

                    if(current_token->s != ",")
                    {
                        throw syntax_error(
                          *current_token,
                          "Expected ')' or ','.");
                    }

                    get_next_token();
                }
            }
            get_next_token();    // skip ")"

            lhs = std::make_unique<ast::call_expression>(
              std::move(method_name),
              std::move(args),
              access->take_left_expression());

            continue;
        }

        int tok_prec = get_token_precedence();
        if(tok_prec < prec)
        {
            return lhs;
        }

        token bin_op = *current_token;
        get_next_token();

        if(bin_op.s == ".")
        {
            // Member access: the right-hand side is a chain of member
            // identifiers, not a full expression. Route it through
            // `parse_access_expression`, the same routine that parses
            // `p.a`. Parsing the member as a full expression would
            // misinterpret a following '{' as a struct initializer,
            // e.g. in the condition of `if ((p)).a { ... }`, and would
            // accept postfix operators on the member name.
            lhs = parse_access_expression(std::move(lhs));

            if(current_token->s == "as")
            {
                lhs = parse_type_cast_expression(
                  std::move(lhs));
            }

            continue;
        }

        bool is_assignment = assignment_operators.contains(bin_op.s);

        std::unique_ptr<ast::expression> rhs = parse_unary();

        int next_prec = get_token_precedence();
        std::optional<associativity> assoc = get_token_associativity();
        if(tok_prec < next_prec
           || (tok_prec == next_prec
               && assoc
               && *assoc == associativity::right_to_left))
        {
            rhs = parse_bin_op_rhs(tok_prec, std::move(rhs));
        }

        // special case for assignments, since we treat them separately.
        if(is_assignment)
        {
            lhs = std::make_unique<ast::assignment_expression>(
              loc,
              std::move(bin_op),
              std::move(lhs),
              std::move(rhs));
        }
        else
        {
            lhs = std::make_unique<ast::binary_expression>(
              loc,
              std::move(bin_op),
              std::move(lhs),
              std::move(rhs));
        }
    }
}

// unary ::= primary
//         | ('++' | '--' | '-' | '+' | '~' | '!') unary
//         | 'new' primary
//         | 'null'
//
// An `as` type cast binds looser than the unary operators: `-x as T`
// parses as `(-x) as T` (as in Rust), not `-(x as T)`.
std::unique_ptr<ast::expression> parser::parse_unary(
  bool allow_type_cast)
{
    std::unique_ptr<ast::expression> expr;
    auto span = current_token->span;

    if(current_token->s == "new")
    {
        // parse the new operator.
        expr = parse_new();
    }
    else if(current_token->s == "null")
    {
        // parse 'null'.
        get_next_token();
        expr = std::make_unique<ast::null_expression>(span);
    }
    else
    {
        // if we're not parsing a unary operator, it must be a primary expression.
        token op = *current_token;
        if(op.s != "++"
           && op.s != "--"
           && op.s != "+"
           && op.s != "-"
           && op.s != "~"
           && op.s != "!")
        {
            expr = parse_primary();

            // Parse the postfix chain: member access and subscripts
            // bind tighter than any binary operator (and, via the
            // operand recursion below, tighter than the unary
            // operators as well).
            expr = parse_postfix_chain(span, std::move(expr));
        }
        else
        {
            get_next_token();
            // The operand is parsed without a type cast: `-x as T` is
            // `(-x) as T`, not `-(x as T)`.
            expr = std::make_unique<ast::unary_expression>(
              span,
              std::move(op),
              parse_unary(
                /*allow_type_cast=*/false));
        }
    }

    if(allow_type_cast
       && current_token->s == "as")
    {
        expr = parse_type_cast_expression(
          std::move(expr));
    }

    if(current_token->s == "++"
       || current_token->s == "--")    // postfix operators.
    {
        expr = std::make_unique<ast::postfix_expression>(
          std::move(expr),
          *current_token);

        get_next_token();    // skip operator.
    }

    return expr;
}

// new_expr ::= 'new' type_expr '[' expr ']'
std::unique_ptr<ast::expression> parser::parse_new()
{
    token new_token = *current_token;
    auto span = current_token->span;
    get_next_token();

    auto type_expr = parse_type(false);
    if(current_token->s != "[")
    {
        throw syntax_error(
          *current_token,
          std::format(
            "Expected '[', got {}.",
            current_token->describe()));
    }
    get_next_token();    // skip "["

    auto expr = parse_expression();

    if(current_token->s != "]")
    {
        throw syntax_error(
          *current_token,
          std::format(
            "Expected ']', got {}.",
            current_token->describe()));
    }
    get_next_token();    // skip "]"

    return std::make_unique<ast::new_expression>(
      span,
      std::move(type_expr),
      std::move(expr));
}

// Whether the current '{' definitely starts a struct initializer:
// (cf. Rust's `is_likely_struct_lit`)
// - '{' identifier ',' or '{' identifier ':' cannot start a block;
// - a ',' at brace depth 0 before the matching '}' cannot appear in a
//   block statement (slang has no comma expressions), so such braces
//   must belong to a struct initializer (also covering anonymous
//   initializers like '{' literal , ... '}').
// Used for the diagnostic when a struct initializer appears where it
// is disallowed (e.g. the top level of an `if`/`while` condition).
// Braces ambiguous with a block are not detected — the '{' then
// starts a block.
bool parser::starts_struct_initializer() const
{
    if(!tokens.has_value())
    {
        return false;
    }

    const std::size_t n = tokens->size();
    if(token_index >= n)
    {
        return false;
    }

    // The current token is the '{' (current_token is
    // (*tokens)[token_index - 1]); look at the two tokens after it:
    // '{' identifier ',' or '{' identifier ':' cannot start a block.
    const std::size_t after_open = token_index;         // first token after '{'
    const std::size_t after_ident = token_index + 1;    // token after that

    if(after_ident < n
       && (*tokens)[after_open].type == token_type::identifier
       && ((*tokens)[after_ident].s == ","
           || (*tokens)[after_ident].s == ":"))
    {
        return true;
    }

    // Scan for a ',' at brace depth 0 before the matching '}'. Blocks
    // never contain depth-0 commas (no comma expressions), so this
    // also detects anonymous initializers like '{' literal , ... '}'.
    // A ':' is not checked here: blocks may contain variable
    // declarations ('{' ... identifier ':' type ...), which would be
    // false positives.
    int depth{0};
    for(std::size_t i = after_open; i < n; ++i)
    {
        const std::string& s = (*tokens)[i].s;
        if(s == "{" || s == "(" || s == "[")
        {
            ++depth;
        }
        else if(s == "}" || s == ")" || s == "]")
        {
            if(depth == 0)
            {
                return false;    // matching '}' of the initializer
            }
            --depth;
        }
        else if(depth == 0 && s == ",")
        {
            return true;
        }
    }

    return false;    // unterminated; don't guess
}

// identifierexpr ::= identifier
//                  | identifier ('++' | '--')
//                  | identifier '[' primary ']'
//                  | (identifier | macro_name) '(' expression* ')'
//                  | (identifier | macro_name) '(' expression* ')' '[' primary ']'
//                  | identifier '::' identifierexpr
//                  | identifier '.' identifierexpr
//                  | identifier '{' primary* '}'
//                  | identifier '{' (identifier ':' primary_expr)* '}'
std::unique_ptr<ast::expression> parser::parse_identifier_expression()
{
    // Keywords are not expressions: `if return { }` is a syntax error,
    // not a reference to an (unresolvable) variable named `return`.
    if(current_token->type == token_type::identifier
       && is_keyword(current_token->s))
    {
        throw syntax_error(
          *current_token,
          std::format(
            "Unexpected keyword '{}'.",
            current_token->s));
    }

    token identifier = *current_token;
    get_next_token();    // skip identifier

    if(completion.enabled
       && identifier.type == token_type::identifier
       && completion.spans_cursor(identifier))
    {
        // In completion mode the identifier at the cursor is the member
        // being completed, e.g. the right-hand side of `(expr).`.
        identifier.s = std::string{incomplete_member_name};
    }

    if(current_token->s == "(")    // function call or macro invocation.
    {
        const auto argument_opening_delimiter = *current_token;
        get_next_token();    // skip "("

        std::vector<std::unique_ptr<ast::expression>> args;
        std::vector<token_stream> argument_tokens;
        std::vector<token> argument_separators;
        std::optional<token> argument_closing_delimiter;

        if(current_token->s != ")")
        {
            while(true)
            {
                const std::size_t argument_begin = token_index - 1;
                // Inside the call, the "no struct initializer"
                // restriction of a control-flow condition does not
                // apply: the arguments are delimited by parentheses.
                const bool saved_no_struct_initializer = no_struct_initializer;
                no_struct_initializer = false;
                args.emplace_back(parse_expression());
                no_struct_initializer = saved_no_struct_initializer;

                // The current token is the delimiter after the expression.
                // It is not part of the captured argument, except when the
                // parser is looking at its own end-of-input token.
                const std::size_t argument_end =
                  current_token->type == token_type::eof
                    ? token_index
                    : token_index - 1;
                argument_tokens.emplace_back(
                  copy_token_range(argument_begin, argument_end));

                if(current_token->s == ")")
                {
                    argument_closing_delimiter = *current_token;
                    break;
                }

                if(current_token->s != ",")
                {
                    throw syntax_error(
                      *current_token,
                      "Expected ')' or ','.");
                }

                const token separator = *current_token;
                get_next_token();

                // A trailing comma before ')' is allowed (cf. Rust).
                // It is not recorded as an argument separator so that
                // the separator count keeps matching the argument
                // count for macro token expansion.
                if(current_token->s == ")")
                {
                    argument_closing_delimiter = *current_token;
                    break;
                }

                argument_separators.emplace_back(std::move(separator));
            }
        }
        else
        {
            argument_closing_delimiter = *current_token;
        }
        get_next_token();    // skip ")"

        if(identifier.type == token_type::macro_name)
        {
            auto invocation = std::make_unique<ast::macro_invocation>(
              std::move(identifier),
              std::move(args));
            invocation->set_argument_tokens(
              std::move(argument_tokens),
              std::move(argument_separators),
              argument_opening_delimiter,
              std::move(argument_closing_delimiter));
            return invocation;
        }

        return std::make_unique<ast::call_expression>(
          std::move(identifier),
          std::move(args));
    }

    if(current_token->s == "::")    // namespace access
    {
        get_next_token();    // skip "::"

        if(current_token->type != token_type::identifier
           && current_token->type != token_type::macro_name)
        {
            throw syntax_error(*current_token, "Expected <identifier>.");
        }

        return std::make_unique<ast::namespace_access_expression>(
          std::move(identifier),
          parse_identifier_expression());
    }

    if(current_token->s == ".")    // element access
    {
        token access_op = *current_token;
        get_next_token();    // skip "."

        if(current_token->type != token_type::identifier)
        {
            if(!completion.enabled)
            {
                throw syntax_error{*current_token, "Expected <identifier>."};
            }

            // Incomplete member access: parse_access_expression synthesizes
            // the member at the cursor without consuming the current token.
        }

        return parse_access_expression(
          std::make_unique<ast::variable_reference_expression>(
            std::move(identifier)));
    }

    if(current_token->s == "{" && !no_struct_initializer)    // initializer list
    {
        get_next_token();    // skip '{'

        std::vector<std::unique_ptr<ast::expression>> initializers;
        std::vector<std::unique_ptr<ast::expression>> member_names;

        bool named_initializers = false;
        if(current_token->s != "}")
        {
            while(true)
            {
                auto initializer_expr = parse_expression();

                if(!named_initializers)
                {
                    if(current_token->s == ":")
                    {
                        if(!initializers.empty())
                        {
                            throw syntax_error(
                              *current_token,
                              "Unexpected ':' in anonymous struct initialization.");
                        }
                        named_initializers = true;
                    }
                    else
                    {
                        initializers.emplace_back(std::move(initializer_expr));
                    }
                }

                if(named_initializers)
                {
                    member_names.emplace_back(std::move(initializer_expr));

                    get_next_token();    // skip ':'
                    initializers.emplace_back(parse_expression());
                }

                if(current_token->s == "}")
                {
                    break;
                }

                if(current_token->s != ",")
                {
                    throw syntax_error(
                      *current_token,
                      "Expected '}' or ','.");
                }
                get_next_token();

                // A trailing comma before '}' is allowed
                // (cf. Rust).
                if(current_token->s == "}")
                {
                    break;
                }
            }
        }
        get_next_token();    // skip "}"

        if(named_initializers)
        {
            std::vector<std::unique_ptr<ast::named_initializer>> named_initializer_vector;
            named_initializer_vector.reserve(member_names.size());
            for(std::size_t i = 0; i < member_names.size(); ++i)
            {
                if(!member_names[i]->is_named_expression())
                {
                    throw parser_error(
                      member_names[i]->get_span(),
                      "Unnamed member in initializer expression.");
                }

                const auto* named_member_expr = member_names[i]->as_named_expression();
                named_initializer_vector.emplace_back(
                  std::make_unique<ast::named_initializer>(
                    named_member_expr->get_name_token(),
                    std::move(initializers[i])));
            }

            return std::make_unique<ast::struct_named_initializer_expression>(
              std::move(identifier),
              std::move(named_initializer_vector));
        }

        return std::make_unique<ast::struct_anonymous_initializer_expression>(
          std::move(identifier),
          std::move(initializers));
    }

    if(no_struct_initializer
       && current_token->s == "{"
       && starts_struct_initializer())
    {
        // In control-flow conditions, struct initializers are
        // disallowed at the top level of the condition (Rust
        // RFC 92): the '{' starts the statement's block. If the
        // braces cannot start a block, they must have been meant
        // as a struct initializer.
        throw syntax_error(
          *current_token,
          "Struct initializer not allowed here.")
          .with_help("surround the initializer with parentheses");
    }

    // variable reference
    return std::make_unique<ast::variable_reference_expression>(
      std::move(identifier));
}

// Parses a chain of member accesses `lhs '.' identifier` on `lhs`. Used
// for member access on an identifier expression (`p.a`) and for member
// access on other left-hand sides, e.g. `(p).a`.
//
// In completion mode an incomplete access is allowed: `expr '.'` followed
// by a non-identifier token parses to a member access whose right-hand
// side is a variable reference named `incomplete_member_name`, located at
// the completion cursor. An identifier spanning the cursor is replaced by
// the same reserved name.
std::unique_ptr<ast::expression> parser::parse_access_expression(
  std::unique_ptr<ast::expression> lhs)
{
    while(true)
    {
        token identifier;
        if(current_token->type != token_type::identifier)
        {
            if(!completion.enabled)
            {
                throw syntax_error{
                  *current_token,
                  "Expected <identifier>."};
            }

            // Incomplete member access: synthesize the member at the cursor
            // without consuming the current token.
            identifier.s = std::string{incomplete_member_name};
            identifier.type = token_type::identifier;
            identifier.span = {completion.cursor, completion.cursor};
        }
        else
        {
            identifier = *current_token;
            if(completion.enabled && completion.spans_cursor(*current_token))
            {
                identifier.s = std::string{incomplete_member_name};
            }

            get_next_token();
        }

        lhs = std::make_unique<ast::access_expression>(
          std::move(lhs),
          std::make_unique<ast::variable_reference_expression>(
            std::move(identifier)));

        if(current_token->s != ".")
        {
            break;
        }

        get_next_token();
    }

    return lhs;
}

// postfix_chain ::= ('.' <identifier> | '[' expr ']')*
//
// Member access and subscripts bind tighter than any binary operator.
// Applying the chain to every primary — not just identifiers — keeps
// parenthesised primaries on par: `(p).a[0]` parses like `p.a[0]`, and
// `!((q)).a` parses as `!(((q)).a)` — field access binds tighter than
// the unary operators of `parse_unary`, as in Rust and C.
std::unique_ptr<ast::expression> parser::parse_postfix_chain(
  source_span span,
  std::unique_ptr<ast::expression> expr)
{
    while(true)
    {
        if(current_token->s == ".")
        {
            get_next_token();    // skip "."
            expr = parse_access_expression(std::move(expr));
        }
        else if(current_token->s == "[")
        {
            get_next_token();    // skip "["

            // Inside the subscript, the "no struct initializer"
            // restriction of a control-flow condition does not
            // apply: the subscript is delimited by brackets.
            const bool saved_no_struct_initializer = no_struct_initializer;
            no_struct_initializer = false;
            auto subscript_expr = parse_expression();
            no_struct_initializer = saved_no_struct_initializer;

            if(current_token->s != "]")
            {
                throw syntax_error(
                  *current_token,
                  std::format(
                    "Expected ']', got {}.",
                    current_token->describe()));
            }
            get_next_token();    // skip "]"

            expr = std::make_unique<ast::array_subscript_expression>(
              span,
              std::move(expr),
              std::move(subscript_expr));
        }
        else
        {
            break;
        }
    }

    return expr;
}

// literal_expression ::= int_literal | fp_literal | string_literal
std::unique_ptr<ast::literal_expression> parser::parse_literal_expression()
{
    token tok = *current_token;
    get_next_token();

    if(!tok.value.has_value())
    {
        throw syntax_error(
          tok,
          std::format(
            "Expected <literal>, got {}.",
            tok.describe()));
    }

    return std::make_unique<ast::literal_expression>(
      tok.span,
      std::move(tok));
}

std::unique_ptr<ast::expression> parser::parse_paren_expression()
{
    get_next_token();    // skip '('

    // Inside parentheses the "no struct initializer" restriction of a
    // control-flow condition does not apply: the balanced delimiters
    // remove the ambiguity with a following block (cf. Rust, where
    // `if (S { x: 1 }).f { }` is the suggested fix).
    const bool saved_no_struct_initializer = no_struct_initializer;
    no_struct_initializer = false;
    auto expr = parse_expression();
    no_struct_initializer = saved_no_struct_initializer;

    if(current_token->s != ")")
    {
        throw syntax_error(
          *current_token,
          "Expected ')'.");
    }
    get_next_token();    // skip ')'

    return expr;
}

// expression ::= unary binoprhs
std::unique_ptr<ast::expression> parser::parse_expression()
{
    return parse_bin_op_rhs(0, parse_unary());
}

std::unique_ptr<ast::expression> parser::parse_type_cast_expression(
  std::unique_ptr<ast::expression> expr)
{
    source_span loc = current_token->span;
    get_next_token();    // skip 'as'.

    if(current_token->type != token_type::identifier)
    {
        throw syntax_error(
          *current_token,
          std::format(
            "Expected <identifier>, got {}.",
            current_token->describe()));
    }

    return std::make_unique<ast::type_cast_expression>(
      loc,
      std::move(expr),
      parse_type());
}

// ifexpr ::= expression block 'else' (ifexpr | block)
//
// The condition is an "expression except struct initializer" (following
// Rust RFC 92): parentheses around it are optional, and a '{' directly
// following the condition starts the statement's block.
std::unique_ptr<ast::if_statement> parser::parse_if()
{
    source_span loc = current_token->span;
    get_next_token();    // skip 'if'.
    const bool saved_no_struct_initializer = no_struct_initializer;
    no_struct_initializer = true;
    std::unique_ptr<ast::expression> condition = parse_expression();
    no_struct_initializer = saved_no_struct_initializer;
    std::unique_ptr<ast::expression> if_block = parse_block();
    std::unique_ptr<ast::expression> else_block{nullptr};

    if(current_token->s == "else")
    {
        get_next_token();
        if(current_token->s == "if")
        {
            else_block = parse_if();
        }
        else
        {
            else_block = parse_block();
        }
    }

    return std::make_unique<ast::if_statement>(
      loc,
      std::move(condition),
      std::move(if_block),
      std::move(else_block));
}

std::unique_ptr<ast::expression> parser::parse_while()
{
    source_span loc = current_token->span;
    get_next_token();    // skip 'while'.
    const bool saved_no_struct_initializer = no_struct_initializer;
    no_struct_initializer = true;
    std::unique_ptr<ast::expression> condition = parse_expression();
    no_struct_initializer = saved_no_struct_initializer;
    std::unique_ptr<ast::expression> while_block = parse_block();

    return std::make_unique<ast::while_statement>(
      loc,
      std::move(condition),
      std::move(while_block));
}

std::unique_ptr<ast::expression> parser::parse_break()
{
    source_span loc = current_token->span;
    get_next_token();    // skip 'break'.
    if(current_token->s != ";")
    {
        throw syntax_error(
          *current_token,
          std::format(
            "Expected ';', got {}.",
            current_token->describe()));
    }
    return std::make_unique<ast::break_statement>(loc);
}

std::unique_ptr<ast::expression> parser::parse_continue()
{
    source_span loc = current_token->span;
    get_next_token();    // skip 'continue'.
    if(current_token->s != ";")
    {
        throw syntax_error(
          *current_token,
          std::format(
            "Expected ';', got {}.",
            current_token->describe()));
    }
    return std::make_unique<ast::continue_statement>(loc);
}

std::unique_ptr<ast::return_statement> parser::parse_return()
{
    source_span loc = current_token->span;
    get_next_token();    // skip 'return'.

    std::unique_ptr<ast::expression> expr{nullptr};
    if(current_token->s != ";")
    {
        expr = parse_expression();
    }

    if(current_token->s != ";")
    {
        throw syntax_error(
          *current_token,
          std::format(
            "Expected ';', got {}.",
            current_token->describe()));
    }

    return std::make_unique<ast::return_statement>(
      loc,
      std::move(expr));
}

std::unique_ptr<ast::macro_expression> parser::parse_macro()
{
    source_span loc = current_token->span;
    get_next_token();    // skip 'macro'.

    if(current_token->type != token_type::macro_name)
    {
        throw syntax_error(
          *current_token,
          "Expected <macro-name>.");
    }

    token name = *current_token;
    validate_identifier_name(name);
    get_next_token();

    if(current_token->s != "{")
    {
        throw syntax_error(
          *current_token,
          std::format(
            "Expected '{{', got {}.",
            current_token->describe()))
          .with_label("expected '{'")
          .with_help("expected a body surrounded by '{' and '}'");
    }
    get_next_token();

    std::vector<std::unique_ptr<ast::macro_rule>> branches;
    while(current_token->s == "(")
    {
        branches.emplace_back(parse_macro_rule());
    }

    if(current_token->s != "}")
    {
        throw syntax_error(
          *current_token,
          std::format(
            "Expected '}}', got {}.",
            current_token->describe()));
    }

    // don't skip closing brace, as this is done by the caller.

    return std::make_unique<ast::macro_expression>(
      loc,
      std::move(name),
      std::move(branches));
}

std::unique_ptr<ast::macro_rule> parser::parse_macro_rule()
{
    auto span = current_token->span;
    const token argument_opening_delimiter = *current_token;
    get_next_token();    // skip '('.

    std::vector<std::pair<token, token>> args;
    std::vector<token> argument_separators;
    bool args_end_with_list = false;

    while(current_token->s != ")")
    {
        if(current_token->type != token_type::macro_identifier)
        {
            throw syntax_error(
              *current_token,
              std::format(
                "Expected <macro-identifier>, got {}.",
                current_token->describe()));
        }
        token arg_name = *current_token;
        get_next_token();

        if(current_token->s != ":")
        {
            throw syntax_error(
              *current_token,
              std::format(
                "Expected ':', got {}.",
                current_token->describe()));
        }
        get_next_token();

        if(current_token->s != "expr")
        {
            throw syntax_error(
              *current_token,
              std::format(
                "Expected 'expr', got {}.",
                current_token->describe()));
        }
        token type_name = *current_token;
        get_next_token();

        args.emplace_back(std::move(arg_name), std::move(type_name));

        if(current_token->s == "...")
        {
            // has to be the last token in the argument list.
            args_end_with_list = true;

            get_next_token();
            if(current_token->s != ")")
            {
                throw syntax_error(
                  *current_token,
                  std::format(
                    "Expected ')', got {}.",
                    current_token->describe()));
            }

            break;
        }

        if(current_token->s == ",")
        {
            argument_separators.emplace_back(*current_token);
            get_next_token();
            if(current_token->s == ")")
            {
                throw syntax_error(
                  *current_token,
                  "Expected <macro-identifier> after ','.");
            }
        }
        else if(current_token->s != ")")
        {
            throw syntax_error(
              *current_token,
              std::format(
                "Expected ',' or ')', got {}.",
                current_token->describe()));
        }
    }

    const token argument_closing_delimiter = *current_token;

    // skip ')'.
    get_next_token();

    if(current_token->s != "=>")
    {
        throw syntax_error(
          *current_token,
          std::format(
            "Expected '=>', got {}.",
            current_token->describe()));
    }
    get_next_token();    // skip "=>".

    const token body_opening_delimiter = *current_token;
    if(body_opening_delimiter.s != "{")
    {
        throw syntax_error(
          body_opening_delimiter,
          std::format(
            "Expected '{{', got {}.",
            body_opening_delimiter.describe()));
    }

    const std::size_t body_opening_index = token_index - 1;
    std::optional<token_stream> body_tokens;
    std::optional<token> body_closing_delimiter;

    const auto body_closing_index = find_matching_delimiter(
      body_opening_index,
      "{",
      "}");
    if(!body_closing_index.has_value())
    {
        throw syntax_error(
          body_opening_delimiter,
          "Expected '}' to close macro rule body.");
    }

    body_tokens = copy_token_range(
      body_opening_index + 1,
      body_closing_index.value());
    body_closing_delimiter = (*tokens)[body_closing_index.value()];
    token_index = body_closing_index.value() + 1;
    get_next_token();

    if(current_token->s != ";")
    {
        throw syntax_error(
          *current_token,
          std::format(
            "Expected ';', got {}.",
            current_token->describe()));
    }
    get_next_token();    // skip ";".

    return std::make_unique<ast::macro_rule>(
      span,
      std::move(args),
      args_end_with_list,
      std::move(argument_separators),
      argument_opening_delimiter,
      argument_closing_delimiter,
      std::move(body_tokens),
      body_opening_delimiter,
      std::move(body_closing_delimiter));
}

void parser::parse(
  token_stream tokens,
  const completion_hint& hint)
{
    this->tokens = std::move(tokens);
    completion = hint;
    token_index = 0;

    auto start_span = this->tokens->empty()
                        ? source_span{1, 1}
                        : this->tokens->front().span;

    std::vector<std::unique_ptr<ast::expression>> exprs;
    while((current_token = get_next_token()).has_value()
          && current_token->type != token_type::eof)
    {
        // skip empty statements.
        if(current_token->s == ";")
        {
            continue;
        }

        exprs.emplace_back(parse_top_level_statement());
    }

    ast = std::make_unique<ast::translation_unit>(
      start_span,
      std::move(exprs));
}

std::unique_ptr<ast::expression> parser::parse_expression(
  token_stream tokens)
{
    parser expression_parser{std::move(tokens)};
    expression_parser.get_next_token();    // set up current_token
    auto expression = expression_parser.parse_expression();

    if(expression_parser.current_token->type
       != token_type::eof)
    {
        throw syntax_error(
          *expression_parser.current_token,
          std::format(
            "Unexpected token '{}'.",
            expression_parser.current_token->s));
    }

    return expression;
}

std::unique_ptr<ast::block> parser::parse_block_expression(
  token_stream tokens)
{
    parser block_parser{std::move(tokens)};
    block_parser.get_next_token();    // set up current_token
    auto block = block_parser.parse_block(true);

    if(block_parser.current_token->type != token_type::eof)
    {
        throw syntax_error(
          *block_parser.current_token,
          std::format(
            "Unexpected token '{}'.",
            block_parser.current_token->s));
    }

    return block;
}

}    // namespace slang

// NOLINTEND(bugprone-unchecked-optional-access)
