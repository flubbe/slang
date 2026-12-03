/**
 * slang - a simple scripting language.
 *
 * source span implementation.
 *
 * \author Felix Lubbe
 * \copyright Copyright (c) 2026
 * \license Distributed under the MIT software license (see accompanying LICENSE.txt).
 */

#include "location.h"

#include "utils.h"

namespace slang
{

archive& operator&(
  archive& ar,
  source_span& span)
{
    vle_int i{utils::numeric_cast<std::int64_t>(span.start)};
    ar & i;
    span.start = utils::numeric_cast<std::size_t>(i.i);

    i.i = utils::numeric_cast<std::int64_t>(span.end);
    ar & i;
    span.end = utils::numeric_cast<std::size_t>(i.i);

    return ar;
}

}    // namespace slang
