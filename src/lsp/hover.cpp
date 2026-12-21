/**
 * slang - a simple scripting language.
 *
 * LSP hover information — find type and definition for a symbol at a cursor position.
 *
 * \author Felix Lubbe
 * \copyright Copyright (c) 2026
 * \license Distributed under the MIT software license (see accompanying LICENSE.txt).
 */

#include <algorithm>
#include <filesystem>
#include <format>
#include <fstream>
#include <memory>
#include <optional>
#include <print>
#include <set>
#include <string>
#include <string_view>
#include <vector>

#include "compiler/collect.h"
#include "compiler/codegen/codegen.h"
#include "compiler/constant.h"
#include "compiler/diagnostics.h"
#include "compiler/lexer.h"
#include "compiler/loader.h"
#include "compiler/lowering.h"
#include "compiler/macro.h"
#include "compiler/parser.h"
#include "compiler/resolve.h"
#include "compiler/sema.h"
#include "compiler/typing.h"
#include "filemanager.h"
#include "lsp/json_rpc.h"
#include "shared/module.h"
#include "hover.h"
#include "../utils.h"

namespace ast = slang::ast;
namespace cg = slang::codegen;
namespace co = slang::collect;
namespace const_ = slang::const_;
namespace diag = slang::compiler::diagnostics;
namespace ld = slang::loader;
namespace macro = slang::macro;
namespace rs = slang::resolve;
namespace sema = slang::sema;
namespace tl = slang::lowering;
namespace ty = slang::typing;
namespace fs = std::filesystem;

namespace slang::lsp
{

namespace
{

bool token_position_matches(
  const slang::token& tok,
  std::string_view source,
  lsp_position pos)
{
    if(tok.s.empty())
    {
        return false;
    }

    const auto start = offset_to_position(source, tok.span.start);
    const auto end = offset_to_position(source, tok.span.end);

    return start.line == pos.line
           && start.character <= pos.character
           && pos.character < end.character;
}

/** Skip leading horizontal whitespace. */
std::string_view ltrim(
  std::string_view s)
{
    while(!s.empty()
          && (s.front() == ' '
              || s.front() == '\t'))
    {
        s.remove_prefix(1);
    }
    return s;
}

/** Check whether `command` is a doxygen command `name`. */
constexpr bool is_doxygen_command(
  std::string_view command,
  std::string_view name)
{
    return command.starts_with(name)
           && (command.size() == name.size()
               || command[name.size()] == ' '
               || command[name.size()] == '\t');
}

/**
 * Strip the block-comment delimiters and the per-line star decoration from a
 * doc comment, returning the plain comment text.
 */
std::string clean_doc_comment(
  const std::string& text)
{
    /**
     * Reformat a doxygen `@param` command as a markdown list entry,
     * e.g. `@param x desc` becomes `- **x** desc`.
     *
     * @param rest The command text after `param`.
     * @return The reformatted line, or `std::nullopt` for a malformed command.
     */
    constexpr auto format_param = [](std::string_view rest)
      -> std::optional<std::string>
    {
        rest = ltrim(rest);

        std::size_t name_end = 0;
        while(name_end < rest.size()
              && utils::is_ident_char(rest[name_end]))
        {
            ++name_end;
        }
        if(name_end == 0)
        {
            return std::nullopt;
        }

        const auto description = ltrim(rest.substr(name_end));
        if(description.empty())
        {
            return std::nullopt;
        }

        return std::format(
          "- `{}` — {}",
          rest.substr(0, name_end),
          description);
    };

    /**
     * Reformat a doxygen `@return` or `@returns` command as a markdown list
     * entry, e.g. `@return desc` becomes `- **Returns** desc`.
     *
     * @param rest The command text after `return`.
     * @return The reformatted line, or `std::nullopt` for a malformed command.
     */
    constexpr auto format_return = [](std::string_view rest)
      -> std::optional<std::string>
    {
        if(rest.starts_with("s")
           && (rest.size() == 1 || rest[1] == ' ' || rest[1] == '\t'))
        {
            rest.remove_prefix(1);
        }

        const auto description = ltrim(rest);
        if(description.empty())
        {
            return std::nullopt;
        }

        return std::string{description};
    };

    std::string_view body = text;

    if(body.starts_with("/**"))
    {
        body.remove_prefix(3);
    }

    if(body.ends_with("*/"))
    {
        body.remove_suffix(2);
    }

    std::string cleaned;
    std::size_t start = 0;
    bool merge_empty_lines = false;
    bool has_params = false;

    while(start < body.size())
    {
        const auto end = body.find('\n', start);
        const auto line_end =
          (end == std::string_view::npos)
            ? body.size()
            : end;
        std::string_view line = body.substr(start, line_end - start);

        while(!line.empty()
              && (line.front() == ' '
                  || line.front() == '\t'
                  || line.front() == '\r'))
        {
            line.remove_prefix(1);
        }

        while(!line.empty()
              && (line.back() == ' '
                  || line.back() == '\t'
                  || line.back() == '\r'))
        {
            line.remove_suffix(1);
        }

        if(!line.empty() && line.front() == '*')
        {
            line.remove_prefix(1);
            if(!line.empty()
               && (line.front() == ' '
                   || line.front() == '\t'))
            {
                line.remove_prefix(1);
            }
        }

        // Handle doxygen commands, which accept both a backslash and an '@'
        // as prefix. Metadata lines are dropped; parameter and return
        // documentation is reformatted as markdown.
        if(!line.empty()
           && (line.front() == '\\'
               || line.front() == '@'))
        {
            const std::string_view command = line.substr(1);

            const bool is_metadata = command.starts_with("author")
                                     || command.starts_with("copyright")
                                     || command.starts_with("license");

            std::optional<std::string> reformatted;
            if(!is_metadata)
            {
                if(is_doxygen_command(command, "param"))
                {
                    reformatted = format_param(command.substr(5));

                    if(reformatted && !has_params)
                    {
                        *reformatted = std::format(
                          "### Parameters\n\n{}",
                          *reformatted);
                        has_params = true;
                    }
                }
                else if(is_doxygen_command(command, "return"))
                {
                    if(auto description = format_return(command.substr(6)))
                    {
                        reformatted = std::format(
                          "### Returns\n\n{}",
                          *description);
                    }
                }
            }

            if(is_metadata || reformatted.has_value())
            {
                if(reformatted.has_value())
                {
                    if(!cleaned.empty())
                    {
                        cleaned += "\n\n";
                    }

                    cleaned += *reformatted;
                }

                if(end == std::string_view::npos)
                {
                    break;
                }

                start = end + 1;
                continue;
            }
        }

        if(!line.empty())
        {
            merge_empty_lines = false;

            if(!cleaned.empty())
            {
                cleaned += '\n';
            }

            cleaned += line;
        }
        else if(!merge_empty_lines)
        {
            merge_empty_lines = true;
            cleaned += '\n';
        }

        if(end == std::string_view::npos)
        {
            break;
        }

        start = end + 1;
    }

    return cleaned;
}

/**
 * Extract the doc comment directly preceding the declaration whose name token
 * has the given location.
 *
 * Walks the token stream backwards from the name token and returns the last
 * doc-comment-style block comment attached as leading trivia. The scan passes
 * through attribute tokens and stops at delimiters that terminate the
 * preceding declaration (`;`, `,`, `{`, `}`).
 */
std::optional<std::string> extract_doc_comment(
  const std::vector<slang::token>& tokens,
  const slang::source_span& name_span)
{
    const auto name_it = std::ranges::find_if(
      tokens,
      [&name_span](const slang::token& tok)
      {
          return tok.span == name_span;
      });
    if(name_it == tokens.end())
    {
        return std::nullopt;
    }

    const std::size_t name_index = static_cast<std::size_t>(name_it - tokens.begin());

    for(std::size_t j = name_index + 1; j-- > 0;)
    {
        const auto& tok = tokens[j];
        if(j < name_index
           && tok.type == slang::token_type::delimiter
           && (tok.s == ";" || tok.s == "," || tok.s == "{" || tok.s == "}"))
        {
            break;
        }

        for(auto it = tok.leading_comments.rbegin(); it != tok.leading_comments.rend(); ++it)
        {
            if(it->is_block && it->text.starts_with("/**"))
            {
                auto cleaned = clean_doc_comment(it->text);
                if(!cleaned.empty())
                {
                    return cleaned;
                }
            }
        }
    }

    return std::nullopt;
}

/** Check whether the given type name refers to a builtin type. */
bool is_builtin_type_name(
  const std::string& name)
{
    static const std::set<std::string> builtin_types = {
      "void", "str", "i8", "i16", "i32", "i64", "u8", "u16", "u32", "u64", "f32", "f64"};
    return builtin_types.contains(name);
}

/**
 * Find the identifier token with the given name in the token stream, preferring
 * a token preceded by a declaration keyword.
 */
const slang::token* find_declaration_token(
  const std::vector<slang::token>& tokens,
  const std::string& name)
{
    static const std::set<std::string> declaration_keywords = {
      "struct", "fn", "let", "const", "macro"};

    const slang::token* first_match = nullptr;
    for(std::size_t i = 1; i < tokens.size(); ++i)
    {
        const auto& tok = tokens[i];
        if((tok.type != slang::token_type::identifier
            && tok.type != slang::token_type::macro_name)
           || tok.s != name)
        {
            continue;
        }

        const auto& prev = tokens[i - 1];

        if(prev.type == slang::token_type::identifier
           && declaration_keywords.contains(prev.s))
        {
            return &tok;
        }

        if(!first_match)
        {
            first_match = &tok;
        }
    }

    return first_match;
}

/**
 * Extract the doc comment for a symbol declared in a module source: resolves
 * the module file, finds the declaration token for the symbol name, and
 * returns the doc comment preceding it, or an empty string if unavailable.
 */
std::string extract_module_doc_comment(
  const std::string& module_name,
  const std::string& symbol_name,
  const slang::file_manager& file_manager)
{
    const auto sl_path = resolve_module_source_path(file_manager, module_name);
    if(!sl_path)
    {
        return {};
    }

    std::ifstream sl_file(*sl_path, std::ios::binary);
    std::string mod_source{
      std::istreambuf_iterator<char>(sl_file),
      std::istreambuf_iterator<char>()};
    if(mod_source.empty())
    {
        return {};
    }

    try
    {
        auto mod_tokens = slang::lexer::lex(mod_source);
        const auto* decl = find_declaration_token(mod_tokens.data(), symbol_name);
        if(!decl)
        {
            return {};
        }

        return extract_doc_comment(mod_tokens.data(), decl->span)
          .value_or("");
    }
    catch(const std::exception&)
    {
        return {};
    }
}

/**
 * Hover information for a module reference: an identifier directly preceded
 * by `import` or directly followed by `::`. Shows the module name and, if the
 * module source is available, its file-level doc comment.
 */
std::optional<hover_item> find_module_hover(
  const std::vector<slang::token>& tokens,
  std::size_t token_index,
  const slang::file_manager& file_manager)
{
    const auto& tok = tokens[token_index];
    const bool preceded_by_import =
      token_index > 0 && tokens[token_index - 1].s == "import";
    const bool followed_by_path_separator =
      token_index + 1 < tokens.size() && tokens[token_index + 1].s == "::";

    if(!preceded_by_import && !followed_by_path_separator)
    {
        return std::nullopt;
    }

    hover_item item{
      .label = std::format("module {}", tok.s),
      .detail = {},
      .kind = "module"};

    if(const auto sl_path = resolve_module_source_path(file_manager, tok.s))
    {
        std::ifstream sl_file(*sl_path, std::ios::binary);
        std::string mod_source{
          std::istreambuf_iterator<char>(sl_file),
          std::istreambuf_iterator<char>()};

        if(!mod_source.empty())
        {
            try
            {
                auto mod_tokens = slang::lexer::lex(mod_source);
                if(!mod_tokens.data().empty())
                {
                    // The file-level doc comment is the first doc comment
                    // attached to the first token of the module source.
                    const auto& comments = mod_tokens.data().front().leading_comments;
                    const auto doc_comment = std::ranges::find_if(
                      comments,
                      [](const auto& comment)
                      {
                          return comment.is_block && comment.text.starts_with("/**");
                      });
                    if(doc_comment != comments.end())
                    {
                        item.doc = clean_doc_comment(doc_comment->text);
                    }
                }
            }
            catch(const std::exception&)
            {
            }
        }
    }

    return item;
}

const ast::expression* find_expression_at(
  const ast::expression* expr,
  std::string_view source,
  lsp_position pos)
{
    if(!expr)
    {
        return nullptr;
    }

    if(expr->get_id() == ast::node_identifier::function_expression)
    {
        const auto* function = static_cast<const ast::function_expression*>(expr);
        const auto* prototype = function->get_prototype();
        if(prototype)
        {
            if(token_position_matches(
                 prototype->get_name_token(),
                 source,
                 pos))
            {
                return expr;
            }

            for(const auto& arg: prototype->get_args())
            {
                if(token_position_matches(
                     std::get<0>(arg),
                     source,
                     pos))
                {
                    return expr;
                }
            }
        }
    }

    if(expr->is_named_expression())
    {
        const auto* named = expr->as_named_expression();
        if(token_position_matches(
             named->get_name_token(),
             source,
             pos))
        {
            return expr;
        }
    }

    if(expr->is_call_expression())
    {
        const auto* call = static_cast<const ast::call_expression*>(expr);
        if(token_position_matches(
             call->get_callee(),
             source,
             pos))
        {
            return expr;
        }
    }

    if(expr->get_id() == ast::node_identifier::access_expression)
    {
        const auto* access = expr->as_access_expression();
        if(const auto* found = find_expression_at(access->get_left_expression(), source, pos))
        {
            return found;
        }

        const auto* rhs = access->get_right_expression();
        if(rhs && rhs->is_named_expression())
        {
            const auto* named = rhs->as_named_expression();
            if(token_position_matches(named->get_name_token(), source, pos))
            {
                return expr;
            }
        }
    }

    for(const ast::expression* child: expr->get_children())
    {
        if(const auto* found = find_expression_at(child, source, pos))
        {
            return found;
        }
    }

    return nullptr;
}

std::optional<std::string> format_const_value(
  const const_::const_info& info)
{
    if(std::holds_alternative<std::int64_t>(info.value))
    {
        return std::to_string(
          std::get<std::int64_t>(info.value));
    }

    if(std::holds_alternative<double>(info.value))
    {
        return std::format(
          "{}",
          std::get<double>(info.value));
    }

    if(std::holds_alternative<std::string>(info.value))
    {
        return std::format(
          "\"{}\"",
          std::get<std::string>(info.value));
    }

    return std::nullopt;
}

const ast::function_expression* find_function_in_ast(
  const ast::expression* expr,
  std::string_view name)
{
    if(!expr)
    {
        return nullptr;
    }

    if(expr->get_id() == ast::node_identifier::function_expression)
    {
        const auto* fn = static_cast<const ast::function_expression*>(expr);
        if(fn->get_prototype()
           && fn->get_prototype()->get_name() == name)
        {
            return fn;
        }
    }

    for(const ast::expression* child: expr->get_children())
    {
        if(const auto* found = find_function_in_ast(child, name))
        {
            return found;
        }
    }

    return nullptr;
}

const ast::expression* find_constant_in_ast(
  const ast::expression* expr,
  std::string_view name)
{
    if(!expr)
    {
        return nullptr;
    }

    if(expr->get_id() == ast::node_identifier::constant_declaration_expression)
    {
        const auto* named = expr->as_named_expression();
        if(named->get_name() == name)
        {
            return expr;
        }
    }

    for(const ast::expression* child: expr->get_children())
    {
        if(const auto* found = find_constant_in_ast(child, name))
        {
            return found;
        }
    }

    return nullptr;
}

/**
 * The result of analyzing a module source file: the parsed AST together
 * with the token stream and the semantic environments needed to query it.
 */
struct module_analysis
{
    explicit module_analysis(std::string uri_)
    : uri{std::move(uri_)}
    , types{diag, uri}
    {
    }

    /** File URI of the analyzed module source. */
    std::string uri;

    /** Token stream of the module source, kept for doc-comment extraction. */
    slang::token_stream tokens;

    /** Parsed AST root. */
    std::shared_ptr<ast::expression> root;

    /** Diagnostics context of the module source. */
    diag::context diag;

    /** Semantic environment. */
    sema::env env;

    /** Constant environment. */
    const_::env consts;

    /** Type context. */
    ty::context types;
};

/**
 * Load a module source file, lex and parse it, and run the semantic analysis
 * pipeline up to function declarations, optionally followed by constant
 * binding, type checking, and constant evaluation.
 *
 * Returns `nullptr` when the file cannot be read or parsed, or when the
 * analysis throws.
 *
 * \param sl_path Path to the module source file.
 * \param file_manager File manager used for import resolution.
 * \param type_check Whether to run the constant binding, type checking, and
 *                   constant evaluation phases after the declaration phases.
 */
std::unique_ptr<module_analysis> analyze_module_source(
  const fs::path& sl_path,
  slang::file_manager& file_manager,
  bool type_check)
{
    std::ifstream sl_file(sl_path, std::ios::binary);
    std::string mod_source{
      std::istreambuf_iterator<char>(sl_file),
      std::istreambuf_iterator<char>()};
    if(mod_source.empty())
    {
        return nullptr;
    }

    try
    {
        auto analysis = std::make_unique<module_analysis>(file_uri_from_path(sl_path));
        analysis->diag.register_file(analysis->uri, mod_source);

        analysis->tokens = slang::lexer::lex(mod_source);
        auto parse_tokens = analysis->tokens;
        slang::parser mod_parser;
        mod_parser.parse(std::move(parse_tokens));
        analysis->root = mod_parser.get_ast();
        if(!analysis->root)
        {
            return nullptr;
        }

        ld::context mod_loader{file_manager};
        macro::env mod_macros;
        co::context mod_col{analysis->env};
        rs::context mod_res{
          analysis->env,
          analysis->consts,
          mod_macros,
          analysis->types,
          analysis->diag,
          analysis->uri};

        analysis->root->collect_names(mod_col);
        mod_res.resolve_imports(mod_loader);
        analysis->root->resolve_names(mod_res);
        analysis->root->declare_types(analysis->types, analysis->env);
        analysis->root->define_types(analysis->types);
        analysis->root->declare_functions(analysis->types, analysis->env);

        if(type_check)
        {
            analysis->root->bind_constant_declarations(analysis->env, analysis->consts);
            analysis->root->type_check(analysis->types, analysis->env);
            analysis->root->evaluate_constant_expressions(analysis->types, analysis->consts);
        }

        return analysis;
    }
    catch(const std::exception&)
    {
        return nullptr;
    }
}

std::string display_type(
  ty::type_id id,
  const ty::context& type_context)
{
    if(!type_context.get_type_info(id).has_value())
    {
        return "<unknown type>";
    }

    return type_context.to_string(id);
}

std::string function_signature(
  const ast::function_expression& function,
  const ty::context& type_context)
{
    const auto* prototype = function.get_prototype();
    if(!prototype)
    {
        return {};
    }

    const auto& args = prototype->get_args();
    const auto& arg_type_ids = prototype->get_arg_type_ids();
    if(args.size() != arg_type_ids.size())
    {
        // Internal invariant violation; gracefully omit the signature.
        return {};
    }

    std::string signature = std::format(
      "fn {}(",
      prototype->get_name());

    for(std::size_t i = 0; i < args.size(); ++i)
    {
        if(i > 0)
        {
            signature += ", ";
        }
        signature += std::format(
          "{}: {}",
          std::get<0>(args[i]).s,
          display_type(arg_type_ids[i], type_context));
    }

    signature += std::format(
      ") -> {}",
      display_type(prototype->get_return_type_id(), type_context));

    return signature;
}

std::string imported_type_name(
  const module_::variable_type& type,
  const sema::symbol_info& symbol,
  const sema::env& environment,
  const ty::context& type_context)
{
    std::string name = type.base_type();
    if(!name.contains("::")
       && !type_context.has_type(name))
    {
        const auto module = environment.symbol_table.find(
          symbol.declaring_module);

        if(module != environment.symbol_table.end()
           && !module->second.qualified_name.empty())
        {
            name = std::format(
              "{}::{}",
              module->second.qualified_name,
              name);
        }
    }

    if(type.is_array())
    {
        name += "[]";
    }

    return name;
}

std::optional<std::string> imported_function_signature(
  const sema::symbol_info& symbol,
  const sema::env& environment,
  const ty::context& type_context)
{
    if(!symbol.reference.has_value()
       || !std::holds_alternative<const module_::exported_symbol*>(*symbol.reference))
    {
        return std::nullopt;
    }

    const auto* exported = std::get<const module_::exported_symbol*>(*symbol.reference);
    if(!exported
       || exported->type != module_::symbol_type::function
       || !std::holds_alternative<module_::function_descriptor>(exported->desc))
    {
        return std::nullopt;
    }

    const auto& descriptor = std::get<module_::function_descriptor>(exported->desc);
    std::string signature = std::format("fn {}(", exported->name);
    for(std::size_t i = 0; i < descriptor.signature.arg_types.size(); ++i)
    {
        if(i > 0)
        {
            signature += ", ";
        }

        signature += std::format(
          "arg{}: {}",
          i + 1,
          imported_type_name(
            descriptor.signature.arg_types[i],
            symbol,
            environment,
            type_context));
    }

    signature += std::format(
      ") -> {}",
      imported_type_name(
        descriptor.signature.return_type,
        symbol,
        environment,
        type_context));

    return signature;
}

/**
 * Hover information for a function declared in a module source: analyzes the
 * module source and builds the hover item for the named function.
 *
 * Returns `std::nullopt` when the module source is unavailable or the
 * function is not found.
 */
std::optional<hover_item> module_function_hover(
  const std::string& mod_name,
  std::string_view fn_name,
  slang::file_manager& file_manager)
{
    const auto sl_path = resolve_module_source_path(file_manager, mod_name);
    if(!sl_path)
    {
        return std::nullopt;
    }

    auto mod = analyze_module_source(*sl_path, file_manager, false);
    if(!mod)
    {
        return std::nullopt;
    }

    const auto* mod_fn = find_function_in_ast(mod->root.get(), fn_name);
    if(!mod_fn)
    {
        return std::nullopt;
    }

    std::string doc;
    if(const auto* mod_proto = mod_fn->get_prototype())
    {
        doc = extract_doc_comment(
                mod->tokens.data(),
                mod_proto->get_name_token().span)
                .value_or("");
    }

    return hover_item{
      .label = function_signature(*mod_fn, mod->types),
      .detail = "function",
      .kind = "function",
      .definition = lsp_location{
        .uri = mod->uri,
        .range = lsp_range{}},
      .doc = std::move(doc)};
}

/**
 * Enrich the hover item for an imported constant from its module source:
 * sets the doc comment and, if missing, the type detail, and returns the
 * constant's value info from the module source, if available.
 *
 * Returns `std::nullopt` without touching `item` when the module source is
 * unavailable or the constant is not found.
 */
std::optional<const_::const_info> imported_constant_source_info(
  const std::string& mod_name,
  const std::string& const_name,
  hover_item& item,
  slang::file_manager& file_manager)
{
    const auto sl_path = resolve_module_source_path(file_manager, mod_name);
    if(!sl_path)
    {
        return std::nullopt;
    }

    auto analysis = analyze_module_source(*sl_path, file_manager, true);
    if(!analysis)
    {
        return std::nullopt;
    }

    const auto* mod_const = find_constant_in_ast(analysis->root.get(), const_name);
    if(!mod_const)
    {
        return std::nullopt;
    }

    if(mod_const->is_named_expression())
    {
        item.doc = extract_doc_comment(
                     analysis->tokens.data(),
                     mod_const->as_named_expression()->get_name_token().span)
                     .value_or("");
    }

    if(item.detail.empty())
    {
        if(const auto tid = analysis->types.get_expression_type(*mod_const))
        {
            item.detail = analysis->types.to_string(*tid);
        }
    }

    if(const auto mod_sid = mod_const->get_symbol_id())
    {
        return analysis->consts.get_const_info(*mod_sid);
    }

    return std::nullopt;
}

std::optional<hover_item> find_type_hover(
  const slang::token_stream& tokens,
  std::string_view source,
  lsp_position pos,
  const ty::context& type_context,
  const slang::file_manager& file_manager)
{
    const auto token = std::ranges::find_if(
      tokens.data(),
      [pos, source](const slang::token& candidate)
      {
          return token_position_matches(candidate, source, pos);
      });

    if(token == tokens.data().end()
       || token->type != slang::token_type::identifier)
    {
        return std::nullopt;
    }

    // Resolve the type under the cursor.  First try the bare identifier
    // (e.g. "i32"), then fall back to a qualified name from the known type
    // names (e.g. "std::i32s").  An imported type may be a known name
    // without a resolvable type id, so track whether a name matched
    // separately from whether a type id was found.
    std::string resolved_name = token->s;
    auto type_id = type_context.get_type(resolved_name);
    bool matched = type_id.has_value();

    if(!matched)
    {
        const std::string suffix = std::format("::{}", token->s);
        for(const auto& candidate: type_context.get_type_names())
        {
            if(candidate.ends_with(suffix))
            {
                resolved_name = candidate;
                type_id = type_context.get_type(candidate);
                matched = true;
                break;
            }
        }
    }

    if(!matched)
    {
        return std::nullopt;
    }

    // Extract a doc comment, if any. For qualified names the declaration
    // lives in the module source.
    std::string doc;
    if(resolved_name.contains("::"))
    {
        const auto sep = resolved_name.rfind("::");
        doc = extract_module_doc_comment(
          resolved_name.substr(0, sep),
          resolved_name.substr(sep + 2),
          file_manager);
    }
    else if(auto* decl = find_declaration_token(tokens.data(), resolved_name))
    {
        doc = extract_doc_comment(
                tokens.data(),
                decl->span)
                .value_or("");
    }

    return hover_item{
      .label = resolved_name,
      .detail = type_id.has_value() ? type_context.to_string(*type_id) : std::string{},
      .kind = "type",
      .definition = std::nullopt,
      .doc = std::move(doc)};
}

}    // namespace

std::optional<hover_item> find_hover_info(
  const std::string& uri,
  const std::string& source,
  lsp_position pos,
  const std::vector<std::string>& search_paths)
{
    if(source.empty())
    {
        return std::nullopt;
    }

    diag::context diagnostics;
    diagnostics.register_file(uri, source);

    slang::token_stream tokens;
    std::shared_ptr<ast::expression> root;
    try
    {
        tokens = slang::lexer::lex(source);
        auto parse_tokens = tokens;
        slang::parser parser;
        parser.parse(std::move(parse_tokens));
        root = parser.get_ast();
    }
    catch(const std::exception& error)
    {
        std::println(stderr, "[lsp] Could not parse document for hover: {}", error.what());
        return std::nullopt;
    }

    if(!root)
    {
        return std::nullopt;
    }

    slang::file_manager file_manager;
    configure_search_paths(file_manager, uri, search_paths);

    ld::context loader{file_manager};
    sema::env environment;
    const_::env constants;
    macro::env macros;
    ty::context type_context{diagnostics, uri};
    tl::context lowering_context{type_context};
    cg::context codegen_context{
      environment,
      constants,
      lowering_context,
      diagnostics,
      uri};
    co::context collector{environment};
    rs::context resolver{
      environment,
      constants,
      macros,
      type_context,
      diagnostics,
      uri};

    try
    {
        root->collect_names(collector);
        resolver.resolve_imports(loader);
        root->resolve_names(resolver);

        // Expand macros before type checking, mirroring the compile driver:
        // an unexpanded macro invocation aborts type checking (and thus
        // hides type information for everything after it).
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

        root->declare_types(type_context, environment);
        root->define_types(type_context);
        root->declare_functions(type_context, environment);
        root->bind_constant_declarations(environment, constants);
        root->type_check(type_context, environment);
        root->evaluate_constant_expressions(type_context, constants);
    }
    catch(const std::exception& analysis_error)
    {
        std::println(
          stderr,
          "[lsp] Incomplete hover analysis for '{}': {}",
          uri,
          analysis_error.what());
    }

    // Module references take precedence over expression hovers.
    const auto token_it = std::ranges::find_if(
      tokens.data(),
      [pos, &source](const slang::token& tok)
      {
          return token_position_matches(tok, source, pos);
      });
    if(token_it != tokens.data().end())
    {
        const auto token_index = static_cast<std::size_t>(token_it - tokens.data().begin());
        if(auto module_hover = find_module_hover(tokens.data(), token_index, file_manager))
        {
            return module_hover;
        }
    }

    if(const auto* target = find_expression_at(root.get(), source, pos))
    {
        if(target->get_id() == ast::node_identifier::function_expression)
        {
            const auto* function = static_cast<const ast::function_expression*>(target);
            std::string doc;
            if(const auto* prototype = function->get_prototype())
            {
                // A cursor on a parameter name in the prototype shows the
                // parameter's type instead of the function signature.
                const auto& args = prototype->get_args();
                const auto arg_type_ids = prototype->get_arg_type_ids();
                for(std::size_t i = 0; i < args.size(); ++i)
                {
                    if(!token_position_matches(std::get<0>(args[i]), source, pos))
                    {
                        continue;
                    }

                    // Fall back to the type expression's text when the
                    // resolved type ids are unavailable (e.g. incomplete
                    // analysis).
                    std::string type_string =
                      i < arg_type_ids.size()
                        ? display_type(arg_type_ids[i], type_context)
                        : (std::get<2>(args[i])
                             ? std::get<2>(args[i])->to_string()
                             : std::string{});

                    return hover_item{
                      .label = std::get<0>(args[i]).s,
                      .detail = std::move(type_string),
                      .kind = "parameter",
                      .definition = std::nullopt,
                      .doc = {}};
                }

                doc = extract_doc_comment(
                        tokens.data(),
                        prototype->get_name_token().span)
                        .value_or("");
            }
            return hover_item{
              .label = function_signature(*function, type_context),
              .detail = "function",
              .kind = "function",
              .definition = std::nullopt,
              .doc = std::move(doc)};
        }

        if(target->get_id() == ast::node_identifier::access_expression)
        {
            const auto* access = target->as_access_expression();
            const auto* rhs = access->get_right_expression();
            if(rhs && rhs->is_named_expression())
            {
                const std::string member_name = rhs->as_named_expression()->get_name();
                const auto owner_type =
                  access->get_left_expression()
                    ? type_context.get_expression_type(*access->get_left_expression())
                    : std::nullopt;
                const auto member_type = type_context.get_expression_type(*access);

                std::string label = member_name;
                if(owner_type.has_value())
                {
                    label = std::format(
                      "{}.{}",
                      display_type(*owner_type, type_context),
                      member_name);
                }

                return hover_item{
                  .label = std::move(label),
                  .detail = member_type.has_value()
                              ? display_type(*member_type, type_context)
                              : std::string{},
                  .kind = "field"};
            }
        }

        if(target->is_call_expression())
        {
            const auto* call = static_cast<const ast::call_expression*>(target);
            const std::string qualified_name = call->get_qualified_callee_name();
            const auto sep = qualified_name.rfind("::");

            if(sep != std::string::npos)
            {
                if(auto hover = module_function_hover(
                     qualified_name.substr(0, sep),
                     qualified_name.substr(sep + 2),
                     file_manager))
                {
                    return *hover;
                }
            }

            const auto symbol_id = target->get_symbol_id();
            if(symbol_id.has_value())
            {
                const auto symbol = environment.symbol_table.find(*symbol_id);
                if(symbol != environment.symbol_table.end())
                {
                    if(symbol->second.reference.has_value()
                       && std::holds_alternative<const ast::expression*>(*symbol->second.reference))
                    {
                        const auto* declaration =
                          std::get<const ast::expression*>(*symbol->second.reference);
                        if(declaration
                           && declaration->get_id() == ast::node_identifier::function_expression)
                        {
                            const auto* function =
                              static_cast<const ast::function_expression*>(declaration);
                            return hover_item{
                              .label = function_signature(*function, type_context),
                              .detail = "function",
                              .kind = "function"};
                        }
                    }

                    if(const auto mod = environment.symbol_table.find(symbol->second.declaring_module);
                       mod != environment.symbol_table.end()
                       && !mod->second.qualified_name.empty())
                    {
                        if(auto hover = module_function_hover(
                             mod->second.qualified_name,
                             symbol->second.name,
                             file_manager))
                        {
                            return *hover;
                        }
                    }

                    if(auto signature = imported_function_signature(
                         symbol->second,
                         environment,
                         type_context))
                    {
                        std::string doc;
                        // Imported symbols carry a fully qualified name; the
                        // declaration lives in the module source.
                        const std::string qualified_name = symbol->second.qualified_name;
                        const auto sep = qualified_name.rfind("::");
                        if(sep != std::string::npos)
                        {
                            doc = extract_module_doc_comment(
                              qualified_name.substr(0, sep),
                              qualified_name.substr(sep + 2),
                              file_manager);
                        }

                        return hover_item{
                          .label = *signature,
                          .detail = "function",
                          .kind = "function",
                          .definition = std::nullopt,
                          .doc = std::move(doc)};
                    }
                }
            }
        }

        if(target->is_macro_invocation())
        {
            const auto* macro_expr = target->as_macro_invocation();
            const std::string qualified_name = macro_expr->get_qualified_callee_name();
            const auto sep = qualified_name.rfind("::");

            std::string doc;
            if(sep != std::string::npos)
            {
                // The macro is imported: its declaration lives in the
                // module source.
                doc = extract_module_doc_comment(
                  qualified_name.substr(0, sep),
                  qualified_name.substr(sep + 2),
                  file_manager);
            }
            else if(const auto* decl = find_declaration_token(
                      tokens.data(),
                      macro_expr->get_name()))
            {
                // Local macro: extract the doc comment from this file.
                doc = extract_doc_comment(
                        tokens.data(),
                        decl->span)
                        .value_or("");
            }

            return hover_item{
              .label = macro_expr->get_name(),
              .detail = "macro",
              .kind = "macro",
              .definition = std::nullopt,
              .doc = std::move(doc)};
        }

        if(target->is_named_expression())
        {
            const auto* named = target->as_named_expression();
            hover_item item{
              .label = named->get_name(),
              .detail = {},
              .kind = "variable",
              .definition = std::nullopt,
              .doc = extract_doc_comment(
                       tokens.data(),
                       named->get_name_token().span)
                       .value_or("")};

            if(target->get_id() == ast::node_identifier::constant_declaration_expression)
            {
                item.kind = "const";
            }
            else if(target->get_id() == ast::node_identifier::struct_definition_expression)
            {
                item.kind = "struct";
            }
            else if(target->get_id() == ast::node_identifier::variable_declaration_expression)
            {
                item.kind = "let";
            }

            if(const auto symbol_id = target->get_symbol_id())
            {
                const auto symbol = environment.symbol_table.find(*symbol_id);
                if(symbol != environment.symbol_table.end())
                {
                    if(symbol->second.type == sema::symbol_type::constant)
                    {
                        item.kind = "const";
                    }
                    else if(symbol->second.type == sema::symbol_type::type)
                    {
                        item.kind = "type";
                    }
                }
            }

            if(const auto type_id = type_context.get_expression_type(*target))
            {
                item.detail = type_context.to_string(*type_id);
            }

            if(item.kind == "const")
            {
                std::optional<const_::const_info> const_info;
                if(const auto symbol_id = target->get_symbol_id())
                {
                    const_info = constants.get_const_info(*symbol_id);

                    // If this is an imported constant and its .sl source is available, prefer source info.
                    if(!const_info.has_value() || item.detail.empty())
                    {
                        const auto sym = environment.symbol_table.find(*symbol_id);
                        if(sym != environment.symbol_table.end())
                        {
                            const auto mod = environment.symbol_table.find(sym->second.declaring_module);
                            if(mod != environment.symbol_table.end()
                               && !mod->second.qualified_name.empty())
                            {
                                if(auto info = imported_constant_source_info(
                                     mod->second.qualified_name,
                                     sym->second.name,
                                     item,
                                     file_manager))
                                {
                                    const_info = std::move(info);
                                }
                            }
                        }
                    }
                }

                if(const_info.has_value())
                {
                    if(const auto formatted = format_const_value(*const_info))
                    {
                        item.detail = item.detail.empty()
                                        ? std::format(
                                            "{} = {}",
                                            const_::to_string(const_info->type),
                                            *formatted)
                                        : item.detail + std::format(" = {}", *formatted);
                    }
                }
            }

            return item;
        }
    }

    return find_type_hover(tokens, source, pos, type_context, file_manager);
}

std::string format_hover_result(
  const std::optional<hover_item>& item)
{
    if(!item.has_value())
    {
        return "null";
    }

    // Compose the main line following LSP conventions (rust-analyzer, clangd):
    // the signature or declaration itself, without a redundant kind word.
    std::string main_line = item->label;
    if(item->kind == "let"
       || item->kind == "variable"
       || item->kind == "field"
       || item->kind == "parameter")
    {
        if(!item->detail.empty())
        {
            main_line = std::format("{}: {}", item->label, item->detail);
        }
        if(item->kind == "let")
        {
            main_line = std::format("let {}", main_line);
        }
    }
    else if(item->kind == "const" && !item->detail.empty())
    {
        main_line = std::format("{}: {}", item->label, item->detail);
    }
    else if(item->kind == "type" || item->kind == "struct")
    {
        // Struct types render as `struct <name>`, like rust-analyzer and
        // clangd; builtin types render as the bare name.
        if(!is_builtin_type_name(item->label) && !item->label.starts_with("struct "))
        {
            main_line = std::format("struct {}", item->label);
        }
    }

    std::string value = std::format(
      "```slang\n{}\n```",
      main_line);

    if(!item->doc.empty())
    {
        value += std::format(
          "\n\n{}",
          item->doc);
    }

    return std::format(
      "{{\"contents\":{{\"kind\":\"markdown\",\"value\":\"{}\"}}}}",
      escape_json_string(value));
}

}    // namespace slang::lsp
