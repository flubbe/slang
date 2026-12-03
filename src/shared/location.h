/**
 * slang - a simple scripting language.
 *
 * source spans and line indexing.
 *
 * \author Felix Lubbe
 * \copyright Copyright (c) 2026
 * \license Distributed under the MIT software license (see accompanying LICENSE.txt).
 */

#pragma once

#include <algorithm>
#include <cstddef>
#include <ranges>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "archives/archive.h"

namespace slang
{

/**
 * A half-open byte range `[start, end)` within a source file.
 *
 * A span with `start == end` denotes a single point. Line and column
 * numbers are derived from a `line_index` when a span is displayed;
 * they are not stored here.
 */
struct source_span
{
    /** Byte offset of the first character. */
    std::size_t start{0};

    /** Byte offset one past the last character. */
    std::size_t end{0};

    /** Number of bytes covered by the span. */
    [[nodiscard]]
    std::size_t length() const
    {
        return end > start ? end - start : 0;
    }

    /** Whether the span covers or touches the given byte offset. */
    [[nodiscard]]
    bool touches(
      std::size_t offset) const
    {
        return start <= offset && offset <= end;
    }

    /** Comparison. */
    bool operator==(
      const source_span& other) const = default;
};

/**
 * Maps byte offsets to lines and columns.
 *
 * Lines and columns are 1-based; columns count bytes within the line.
 */
class line_index
{
    /** Byte offsets of each line's first character. */
    std::vector<std::size_t> line_starts;

    /** Clamp and convert a 1-based line to a 0-based index. */
    [[nodiscard]]
    std::size_t at(
      std::size_t line) const
    {
        return line > 0 ? std::min(line - 1, line_starts.size() - 1) : 0;
    }

public:
    /** Build an index for the given source text. */
    explicit line_index(
      std::string_view source)
    {
        line_starts.push_back(0);

        for(std::size_t i = 0; i < source.size(); ++i)
        {
            if(source[i] == '\n')
            {
                line_starts.push_back(i + 1);
            }
        }
    }

    /** Number of lines. */
    [[nodiscard]]
    std::size_t line_count() const
    {
        return line_starts.size();
    }

    /** Byte offset of the first character of the (1-based) line. */
    [[nodiscard]]
    std::size_t line_start(
      std::size_t line) const
    {
        return line_starts[at(line)];
    }

    /** Byte offset one past the last character of the (1-based) line. */
    [[nodiscard]]
    std::size_t line_end(
      std::string_view source,
      std::size_t line) const
    {
        const std::size_t index = at(line);
        if(index + 1 < line_starts.size())
        {
            // subtract the line break itself.
            return line_starts[index + 1] - 1;
        }

        return source.size();
    }

    /** Map a byte offset to a 1-based (line, column) pair. */
    [[nodiscard]]
    std::pair<std::size_t, std::size_t> position(
      std::size_t offset) const
    {
        auto it = std::ranges::upper_bound(line_starts, offset);
        const std::size_t index = static_cast<std::size_t>(it - line_starts.begin()) - 1;

        return {index + 1, offset - line_starts[index] + 1};
    }
};

/**
 * `source_span` serializer.
 *
 * @param ar The archive to use for serialization.
 * @param span The span to serialize.
 */
archive& operator&(
  archive& ar,
  source_span& span);

}    // namespace slang
