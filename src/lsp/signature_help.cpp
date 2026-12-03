/**
 * slang - a simple scripting language.
 *
 * LSP signature help — describe a function's parameters at a call site.
 *
 * \author Felix Lubbe
 * \copyright Copyright (c) 2026
 * \license Distributed under the MIT software license (see accompanying LICENSE.txt).
 */

#include <cctype>
#include <optional>
#include <string>
#include <vector>

#include "lsp/json_rpc.h"
#include "signature_help.h"
#include "../utils.h"

namespace slang::lsp
{

namespace
{

std::string extract_function_name(
  const std::string& source,
  std::size_t offset)
{
    if(offset > source.size())
    {
        return {};
    }

    std::size_t open_paren = std::string::npos;
    std::size_t depth = 0;
    for(std::size_t i = offset; i > 0; --i)
    {
        if(source[i - 1] == ')')
        {
            ++depth;
        }
        else if(source[i - 1] == '(')
        {
            if(depth == 0)
            {
                open_paren = i - 1;
                break;
            }
            --depth;
        }
    }

    if(open_paren == std::string::npos)
    {
        for(std::size_t i = offset; i < source.size(); ++i)
        {
            if(source[i] == '(')
            {
                open_paren = i;
                break;
            }

            if(source[i] == ')'
               || source[i] == ';'
               || source[i] == '\n')
            {
                return {};
            }
        }
    }

    if(open_paren == std::string::npos)
    {
        return {};
    }

    std::size_t end = open_paren;
    while(end > 0
          && std::isspace(static_cast<unsigned char>(source[end - 1])))
    {
        --end;
    }

    std::size_t start = end;
    while(start > 0)
    {
        const char c = source[start - 1];
        if(utils::is_ident_char(c))
        {
            --start;
        }
        else
        {
            break;
        }
    }

    return source.substr(start, end - start);
}

}    // namespace

std::optional<signature_info> get_signature_help(
  [[maybe_unused]] const std::string& uri,
  const std::string& source,
  lsp_position pos)
{
    const std::size_t offset = position_to_offset(source, pos);
    std::string func_name = extract_function_name(source, offset);
    if(func_name.empty())
    {
        return std::nullopt;
    }

    /// Build a basic signature info.
    signature_info sig;
    sig.label = "fn " + func_name + "(...)";
    sig.label_detail = func_name;
    sig.parameters.push_back(
      {.name = "arg",
       .type = "unknown"});

    return sig;
}

std::string format_signature_help_result(
  const std::optional<signature_info>& sig)
{
    if(!sig.has_value())
    {
        return std::string{"{}"};
    }

    std::string result;
    result += "{\"label\":\"";

    /// Escape label.
    for(char c: sig->label)
    {
        if(c == '"')
        {
            result += "\\\"";
        }
        else if(c == '\\')
        {
            result += "\\\\";
        }
        else
        {
            result += c;
        }
    }
    result += "\",\"parameters\":[";

    /// Escape parameters.
    for(std::size_t i = 0; i < sig->parameters.size(); ++i)
    {
        if(i > 0)
        {
            result += ",";
        }

        const auto& param = sig->parameters[i];
        result += "{\"name\":\"";

        for(char c: param.name)
        {
            if(c == '"')
            {
                result += "\\\"";
            }
            else if(c == '\\')
            {
                result += "\\\\";
            }
            else
            {
                result += c;
            }
        }

        result += "\",\"type\":\"";

        for(char c: param.type)
        {
            if(c == '"')
            {
                result += "\\\"";
            }
            else if(c == '\\')
            {
                result += "\\\\";
            }
            else
            {
                result += c;
            }
        }

        result += "\"}";
    }

    result += "]}";
    return result;
}

}    // namespace slang::lsp
