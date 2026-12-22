/**
 * slang - a simple scripting language.
 *
 * shared semantic environment.
 *
 * \author Felix Lubbe
 * \copyright Copyright (c) 2026
 * \license Distributed under the MIT software license (see accompanying LICENSE.txt).
 */

#pragma once

#include <optional>
#include <set>
#include <string>
#include <stdexcept>
#include <variant>

#include "shared/location.h"
#include "shared/token.h"
#include "attribute.h"
#include "errors.h"
#include "syntax_context.h"
#include "type.h"

namespace slang::ast
{
class expression; /* ast.h */
}    // namespace slang::ast

namespace slang::module_
{
struct exported_symbol; /* module.h */
}    // namespace slang::module_

namespace slang::sema
{

using slang::attribs::attribute_info;
using slang::attribs::attribute_kind;

/** Semantic error. */
struct semantic_error : public source_error
{
    using source_error::source_error;
};

/** Name resolution error. */
struct name_error : public source_error
{
    using source_error::source_error;
};

/** Symbol type. */
enum class symbol_type : std::uint8_t
{
    module_,
    constant,
    variable,
    argument,
    function,
    macro,
    macro_argument,
    type
};

/**
 * Convert a `symbol_type` to a readable string.
 *
 * @param t The symbol type.
 * @returns Returns a readable symbol type string.
 */
std::string to_string(symbol_type t);

/** Symbol id type. */
struct symbol_id
{
    using value_type = std::uint64_t;

    /** Symbol id. */
    value_type value{symbol_id::invalid};

    /** Invalid symbol id. */
    constexpr static value_type invalid = static_cast<value_type>(-1);

    /** Default constructors. */
    symbol_id() = default;
    symbol_id(const symbol_id&) = default;
    symbol_id(symbol_id&&) = default;

    /**
     * Create a symbol id from a value.
     *
     * @param symbol_id The symbol id.
     */
    symbol_id(value_type symbol_id)
    : value{symbol_id}
    {
    }

    /** Default assignments. */
    symbol_id& operator=(const symbol_id&) = default;
    symbol_id& operator=(symbol_id&&) = default;

    /** Comparisons. */
    bool operator==(const symbol_id& other) const noexcept
    {
        return value == other.value;
    }
    bool operator!=(const symbol_id& other) const noexcept
    {
        return value != other.value;
    }

    bool operator<(const symbol_id& other) const noexcept
    {
        return value < other.value;
    }

    symbol_id operator++(int)
    {
        return {value++};
    }

    /** std::hash support. */
    struct hash
    {
        std::size_t operator()(const symbol_id& id) const noexcept
        {
            return std::hash<std::uint64_t>{}(id.value);
        }
    };
};

/**
 * `symbol_id` serializer.
 *
 * @param ar The archive to use for serialization.
 * @param id The symbol id to serialize.
 * @returns The input archive.
 */
archive& operator&(archive& ar, symbol_id& id);

/** An identifier bound to a scope, distinguished by name and syntax context (hygiene). */
struct bound_identifier
{
    /** Symbol name. */
    std::string name;

    /** Syntax context. */
    syntax_context_id context{root_syntax_context};

    /** Equality comparison. */
    bool operator==(const bound_identifier& other) const = default;

    /** Hash functor. */
    struct hash
    {
        std::size_t operator()(const bound_identifier& id) const noexcept
        {
            std::size_t h1 = std::hash<std::string>{}(id.name);
            std::size_t h2 = std::hash<syntax_context_id>{}(id.context);
            return h1 ^ (h2 + 0x9e3779b9 + (h1 << 6) + (h1 >> 2));
        }
    };
};

/** Scope id. */
using scope_id = std::uint64_t;

/** Scope. */
struct scope
{
    /** Invalid scope id. */
    constexpr static scope_id invalid_id{static_cast<scope_id>(-1)};

    /** Parent scope. */
    scope_id parent;

    /** Scope name. */
    std::string name;

    /** Source span of the scope. */
    source_span loc;

    /** Symbol bindings. */
    std::unordered_map<
      bound_identifier,
      std::unordered_map<
        symbol_type,
        symbol_id>,
      bound_identifier::hash>
      bindings;
};

/** Collected symbol info. */
struct symbol_info
{
    /** Local symbol name. */
    std::string name;

    /** Fully qualified symbol name. */
    std::string qualified_name;

    /** Symbol type. */
    symbol_type type;

    /** Source span, either of the symbol or of the corresponding import statement. */
    source_span loc;

    /** Scope id. */
    scope_id scope;

    /** Syntax context. */
    syntax_context_id context{root_syntax_context};

    /** Module declaring the symbol, or `symbol_info::current_module_id` for the compiled module. */
    symbol_id declaring_module;

    /** Symbol id for the currently compiled module. */
    constexpr static auto current_module_id = symbol_id::invalid;

    /** Declaration info (AST node or import reference). */
    std::optional<
      std::variant<
        const ast::expression*,
        const module_::exported_symbol*>>
      reference{std::nullopt};
};

/** Semantic environment. */
struct env
{
    /** Global scope id. Needs to be set manually, e.g. by a collection context. */
    scope_id global_scope_id{scope::invalid_id};

    /** Next symbol id. */
    symbol_id next_symbol_id{0};

    /** Next scope id. */
    scope_id next_scope_id{0};

    /** Scope table. */
    std::unordered_map<scope_id, scope> scope_map;

    /** Symbol table. */
    std::unordered_map<symbol_id, symbol_info, symbol_id::hash> symbol_table;

    /** Transitive import tracking. */
    std::set<symbol_id> transitive_imports;

    /** Symbol-type bindings. */
    std::unordered_map<symbol_id, typing::type_id, symbol_id::hash> type_map;

    /**
     * Method bindings per type: type name -> method name -> symbol id.
     *
     * Populated by `impl` blocks. Methods are declared as function symbols
     * under the qualified name `<Type>::<method>`, and are resolved either
     * by receiver type (method call syntax) or by qualified name
     * (`Type::method(...)`).
     *
     * Keys are the type's canonical name: the bare name for types declared
     * in the current module, and the qualified name (e.g.,
     * `geom::point::Point`) for imported types. Method call resolution
     * looks the receiver's canonical name up here, so methods of a local
     * type can never be picked up for a receiver from another module that
     * happens to share the bare name.
     */
    std::unordered_map<
      std::string,
      std::unordered_map<std::string, symbol_id>>
      method_map;

    /** Attributes. */
    std::unordered_map<
      symbol_id,
      std::vector<attribute_info>,
      symbol_id::hash>
      attribute_map;

    /** Current function return type. */
    std::optional<typing::type_id> current_function_return_type{std::nullopt};

    /** Current function name. */
    std::optional<std::string> current_function_name{std::nullopt};

    /** Syntax context table for hygiene. */
    syntax_context_table syntax_contexts;

    /** Default constructors. */
    env() = default;
    env(const env&) = default;
    env(env&&) = default;

    /** Default destructor. */
    ~env() = default;

    /** Default assignments. */
    env& operator=(const env&) = default;
    env& operator=(env&&) = default;

    /**
     * Get a symbol id.
     *
     * @note Qualified names are detected by containing `::`.
     * @param name The symbol's name, qualified or unqualified.
     * @param type The symbol's type.
     * @param id The symbol's scope.
     * @param context The syntax context (for hygiene). Defaults to `root_syntax_context`.
     * @returns Returns the symbol id or `std::nullopt` if the symbol was not found.
     */
    [[nodiscard]]
    std::optional<symbol_id> get_symbol_id(
      const std::string& name,
      symbol_type type,
      scope_id id,
      syntax_context_id context = root_syntax_context) const;

    /**
     * Get a symbol id.
     *
     * @param qualified_name The symbol's qualified name.
     * @param type The symbol's type.
     * @returns Returns the symbol id or `std::nullopt` if the symbol was not found.
     */
    [[nodiscard]]
    std::optional<symbol_id> get_symbol_id(
      const std::string& qualified_name,
      symbol_type type) const;

    /**
     * Get all visible symbol names from a scope and the symbol table.
     *
     * @param id The scope id to search from.
     * @param type Optional symbol type filter.
     * @returns Returns a sorted list of unique visible symbol names.
     */
    [[nodiscard]]
    std::vector<std::string> get_visible_symbol_names(
      scope_id id,
      std::optional<symbol_type> type = std::nullopt) const;

    /**
     * Add attribute.
     *
     * @param id Symbol id to attach the attributes to.
     * @param attrib The attribute to attach.
     */
    void attach_attribute(
      symbol_id id,
      attribute_info attrib);

    /**
     * Return `true` if an attribute exists on a symbol.
     *
     * @param id Symbol id.
     * @param kind The attribute kind.
     * @returns Returns whether an attribute exists on a symbol.
     */
    bool has_attribute(
      symbol_id id,
      attribute_kind kind) const;

    /**
     * Return the payload of an attribute.
     *
     * @param id Symbol id.
     * @param kind The attribute kind.
     * @returns Returns the payload/value of an attribute, or `std::nullopt` if the attribute is not found.
     */
    std::optional<attribute_info::payload_type> get_attribute_payload(
      symbol_id id,
      attribute_kind kind) const;
};

/**
 * Convert the semantic environment into a readable string.
 *
 * @param env The semantic environment.
 */
std::string to_string(const env& env);

}    // namespace slang::sema
