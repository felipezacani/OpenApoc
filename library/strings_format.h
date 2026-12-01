#pragma once

#include "fmt/format.h"
#include "library/strings.h"

namespace OpenApoc
{

template <typename... Args> static UString format(fmt::format_string<Args...> fmt, Args &&...args)
{
	return fmt::format(fmt, std::forward<Args>(args)...);
}

// Kept so UI strings stay marked, but the game is English-only so this returns 'str' unchanged
UString tr(const UString &str);

} // namespace OpenApoc
