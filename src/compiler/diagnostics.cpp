/**
 * slang - a simple scripting language.
 *
 * Compiler diagnostics subsystem.
 *
 * \author Felix Lubbe
 * \copyright Copyright (c) 2026
 * \license Distributed under the MIT software license (see accompanying LICENSE.txt).
 */

#include <algorithm>
#include <format>
#include <print>

#include "compiler/diagnostics.h"

namespace slang::compiler::diagnostics
{

namespace
{

/** The display geometry of a span: 1-based start and end positions. */
struct span_geometry
{
    std::size_t start_line;
    std::size_t start_col;
    std::size_t end_line;
    std::size_t end_col;
};

/**
 * Map a span's byte offsets to 1-based lines and columns.
 *
 * A span that starts on an empty line falls back to the end of the
 * previous line, so that diagnostics for e.g. end-of-input point at
 * the last non-empty line.
 */
std::optional<span_geometry> get_geometry(
  const context& ctx,
  const std::string& filename,
  const source_span& span)
{
    const line_index* index = ctx.get_line_index(filename);
    if(index == nullptr)
    {
        return std::nullopt;
    }

    const auto [start_line, start_col] = index->position(span.start);

    auto line = ctx.get_line(filename, start_line);
    if(line && line->empty() && start_col == 1 && start_line > 1)
    {
        auto prev = ctx.get_line(filename, start_line - 1);
        if(prev)
        {
            const std::size_t col = prev->size() + 1;
            return span_geometry{
              start_line - 1,
              col,
              start_line - 1,
              col + std::max<std::size_t>(span.length(), 1)};
        }
    }

    const auto [end_line, end_col] = index->position(span.end);

    // A half-open span ending at a line break belongs to the previous line.
    if(end_col == 1
       && end_line > start_line)
    {
        auto prev = ctx.get_line(filename, end_line - 1);
        if(prev)
        {
            return span_geometry{
              start_line,
              start_col,
              end_line - 1,
              prev->size() + 1};
        }
    }

    return span_geometry{start_line, start_col, end_line, end_col};
}

/** Width of the line-number gutter for a geometry. */
std::size_t gutter_width(
  const span_geometry& geometry)
{
    const auto digits = [](std::size_t n)
    {
        std::size_t d = 1;
        while(n >= 10)
        {
            n /= 10;
            ++d;
        }
        return d;
    };

    return std::max<std::size_t>(
      digits(std::max(geometry.start_line, geometry.end_line)),
      2);
}

/**
 * Render one snippet line with carets from `from_col` to `to_col`
 * (1-based, half-open like `source_span`).
 */
void render_carets(
  std::string& out,
  std::size_t width,
  std::string_view source_line,
  std::size_t from_col,
  std::size_t to_col,
  const std::optional<std::string>& label)
{
    out += std::format(
      "{:>{}} | ",
      "",
      width);

    // Horizontal indentation matching tabs/spaces.
    for(std::size_t i = 0; i + 1 < from_col; ++i)
    {
        if(i < source_line.size()
           && source_line[i] == '\t')
        {
            out += '\t';
        }
        else
        {
            out += ' ';
        }
    }

    const std::size_t carets =
      to_col > from_col
        ? to_col - from_col
        : 1;

    out.append(carets, '^');
    if(label.has_value()
       && !label->empty())
    {
        out += " ";
        out += *label;
    }
    out += "\n";
}

void render_snippet(
  std::string& out,
  const context& ctx,
  const std::string& filename,
  const source_span& span,
  const std::optional<std::string>& label)
{
    auto geometry = get_geometry(ctx, filename, span);
    if(!geometry.has_value())
    {
        return;
    }

    const auto& g = *geometry;
    const std::size_t width = gutter_width(g);

    out += std::format(
      "{:>{}} |\n",
      "",
      width);

    if(g.start_line == g.end_line)
    {
        auto source_line = ctx.get_line(filename, g.start_line);
        if(!source_line)
        {
            return;
        }

        out += std::format(
          "{:>{}} | {}\n",
          g.start_line,
          width,
          *source_line);
        render_carets(
          out,
          width,
          *source_line,
          g.start_col,
          g.end_col,
          label);
    }
    else
    {
        // Multi-line span: underline the tail of the first line, all
        // intermediate lines, and the head of the last line.
        for(std::size_t line_no = g.start_line; line_no <= g.end_line; ++line_no)
        {
            auto source_line = ctx.get_line(filename, line_no);
            if(!source_line)
            {
                return;
            }

            out += std::format(
              "{:>{}} | {}\n",
              line_no,
              width,
              *source_line);

            const std::size_t from_col =
              line_no == g.start_line ? g.start_col : 1;
            const std::size_t to_col =
              line_no == g.end_line ? g.end_col : source_line->size() + 1;

            render_carets(
              out,
              width,
              *source_line,
              from_col,
              to_col,
              line_no == g.end_line ? label : std::nullopt);
        }
    }

    out += std::format(
      "{:>{}} |\n",
      "",
      width);
}

}    // namespace

std::string_view to_string(severity s)
{
    switch(s)
    {
    case severity::error:
        return "error";
    case severity::warning:
        return "warning";
    case severity::note:
        return "note";
    case severity::help:
        return "help";
    }
    return "unknown";
}

std::size_t levenshtein_distance(std::string_view a, std::string_view b)
{
    const std::size_t m = a.size();
    const std::size_t n = b.size();
    if(m == 0)
    {
        return n;
    }
    if(n == 0)
    {
        return m;
    }

    std::vector<std::size_t> prev(n + 1);
    std::vector<std::size_t> curr(n + 1);

    for(std::size_t j = 0; j <= n; ++j)
    {
        prev[j] = j;
    }

    for(std::size_t i = 1; i <= m; ++i)
    {
        curr[0] = i;
        for(std::size_t j = 1; j <= n; ++j)
        {
            if(a[i - 1] == b[j - 1])
            {
                curr[j] = prev[j - 1];
            }
            else
            {
                curr[j] = 1 + std::min({prev[j], curr[j - 1], prev[j - 1]});
            }
        }
        prev = curr;
    }

    return prev[n];
}

std::optional<std::string> find_closest_match(
  std::string_view target,
  const std::vector<std::string>& candidates,
  std::optional<std::size_t> max_distance)
{
    if(candidates.empty() || target.empty())
    {
        return std::nullopt;
    }

    const std::size_t threshold =
      max_distance.value_or(std::max(target.size(), std::size_t{3}) / 3);

    std::optional<std::string> best_match;
    std::size_t best_dist = threshold + 1;

    for(const auto& cand: candidates)
    {
        if(cand == target)
        {
            continue;
        }

        const std::size_t dist = levenshtein_distance(target, cand);
        if(dist <= threshold && dist < best_dist)
        {
            best_dist = dist;
            best_match = cand;
        }
    }

    return best_match;
}

void context::register_file(std::string filename, std::string content)
{
    auto& stored = source_files[filename];
    stored = std::move(content);
    line_indices.insert_or_assign(
      std::move(filename),
      line_index{stored});
}

bool context::has_file(const std::string& filename) const
{
    return source_files.contains(filename);
}

const line_index* context::get_line_index(const std::string& filename) const
{
    auto it = line_indices.find(filename);
    return it != line_indices.end()
             ? &it->second
             : nullptr;
}

std::optional<std::string_view> context::get_line(
  const std::string& filename,
  std::size_t line) const
{
    auto it = source_files.find(filename);
    if(it == source_files.end() || line == 0)
    {
        return std::nullopt;
    }

    const line_index* index = get_line_index(filename);
    if(index == nullptr
       || line == 0
       || line > index->line_count())
    {
        return std::nullopt;
    }

    const std::size_t start = index->line_start(line);
    std::size_t end = index->line_end(it->second, line);
    if(end > start
       && it->second[end - 1] == '\r')
    {
        --end;
    }

    return std::string_view{it->second}.substr(start, end - start);
}

diagnostic& context::report(diagnostic diag)
{
    if(diag.sev == severity::error)
    {
        ++error_count;
    }
    else if(diag.sev == severity::warning)
    {
        ++warning_count;
    }

    diagnostics.push_back(std::move(diag));
    return diagnostics.back();
}

diagnostic& context::report_error(
  std::optional<std::string> filename,
  std::optional<source_span> span,
  std::string message,
  std::optional<std::string> code)
{
    diagnostic d{
      severity::error,
      std::move(message),
      std::move(filename),
      span};
    if(code.has_value())
    {
        d.with_code(std::move(code.value()));
    }
    return report(std::move(d));
}

diagnostic& context::report_warning(
  std::optional<std::string> filename,
  std::optional<source_span> span,
  std::string message,
  std::optional<std::string> code)
{
    diagnostic d{
      severity::warning,
      std::move(message),
      std::move(filename),
      span};
    if(code.has_value())
    {
        d.with_code(std::move(code.value()));
    }
    return report(std::move(d));
}

void context::clear()
{
    diagnostics.clear();
    error_count = 0;
    warning_count = 0;
}

std::string context::format(
  const diagnostic& diag) const
{
    std::string out;

    // Header.
    if(diag.code.has_value())
    {
        out += std::format(
          "{}[{}]: {}\n",
          to_string(diag.sev),
          diag.code.value(),
          diag.message);
    }
    else
    {
        out += std::format(
          "{}: {}\n",
          to_string(diag.sev),
          diag.message);
    }

    // Location & snippet.
    std::size_t width = 2;
    std::optional<span_geometry> geometry;
    if(diag.span.has_value() && diag.filename.has_value())
    {
        geometry = get_geometry(*this, diag.filename.value(), *diag.span);
        if(geometry.has_value())
        {
            width = gutter_width(*geometry);
        }
    }

    if(diag.filename.has_value())
    {
        if(diag.span.has_value())
        {
            if(geometry.has_value())
            {
                out += std::format(
                  "{:>{}}--> {}:{}:{}\n",
                  "",
                  width,
                  diag.filename.value(),
                  geometry->start_line,
                  geometry->start_col);
            }
            else
            {
                out += std::format(
                  "{:>{}}--> {}\n",
                  "",
                  width,
                  diag.filename.value());
            }
            render_snippet(
              out,
              *this,
              diag.filename.value(),
              *diag.span,
              diag.label);
        }
        else
        {
            out += std::format(
              "{:>{}}--> {}\n",
              "",
              width,
              diag.filename.value());
        }
    }

    // Sub-diagnostics.
    for(const auto& child: diag.children)
    {
        out += std::format(
          "{}: {}\n",
          to_string(child.sev),
          child.message);
        if(child.span.has_value()
           && diag.filename.has_value())
        {
            render_snippet(
              out,
              *this,
              diag.filename.value(),
              *child.span,
              child.label);
        }
    }

    return out;
}

std::string context::format_all() const
{
    std::string out;
    bool first = true;
    for(const auto& diag: diagnostics)
    {
        // Separate consecutive diagnostics with a blank line.
        if(!first)
        {
            out += "\n";
        }
        out += format(diag);
        first = false;
    }
    return out;
}

std::string context::format_summary() const
{
    if(error_count > 0)
    {
        return std::format(
          "error: {} error{} generated\n",
          error_count,
          error_count == 1 ? "" : "s");
    }
    if(warning_count > 0)
    {
        return std::format(
          "warning: {} warning{} generated\n",
          warning_count,
          warning_count == 1 ? "" : "s");
    }
    return {};
}

void context::emit_all(
  std::FILE* stream,
  bool with_summary) const
{
    std::string out = format_all();
    if(with_summary)
    {
        std::string summary = format_summary();
        if(!summary.empty())
        {
            // Separate the summary from the diagnostics with a blank line.
            if(!out.empty())
            {
                out += "\n";
            }
            out += summary;
        }
    }
    std::print(stream, "{}", out);
}

}    // namespace slang::compiler::diagnostics
