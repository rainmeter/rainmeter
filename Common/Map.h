// Copyright (c) Rainmeter Team. Source code licensed under GNU GPL v2 (see LICENSE file).

#pragma once

#include <functional>
#include "String.h"

#include "ankerl/unordered_dense.h"

struct StringHash
{
	using is_transparent = void;

	size_t operator()(const UStringView& str) const noexcept
	{
		return std::hash<UStringView>{}(str);
	}
};

template <typename ValueType>
using StringMap = ankerl::unordered_dense::map<UString, ValueType, StringHash, std::equal_to<>>;

using StringSet = ankerl::unordered_dense::set<UString, StringHash, std::equal_to<>>;
