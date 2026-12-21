// Copyright (c) Rainmeter Team. Source code licensed under GNU GPL v2 (see LICENSE file).

#include "StdAfx.h"

#include <iterator>
#include "../Common/StringUtil.h"
#include "IniNameRegistry.h"
#include <cstdlib>
#include <limits>

namespace {

// Options may be interned by another translation unit during static initialization.
StringMap<IniSectionID>& GetSections()
{
	static StringMap<IniSectionID> sections;
	return sections;
}

StringMap<IniOptionID>& GetOptions()
{
	static StringMap<IniOptionID> options;
	return options;
}

template <typename ID>
ID InternName(StringMap<ID>& names, UStringView name)
{
	auto iter = names.find(name);
	if (iter != names.end()) return iter->second;

	if (names.size() >= std::numeric_limits<uint32_t>::max()) std::abort();

	const ID id{ static_cast<uint32_t>(names.size() + 1) };
	names.emplace(name, id);
	return id;
}

template <typename ID>
std::optional<ID> FindName(const StringMap<ID>& names, UStringView name)
{
	auto iter = names.find(name);
	return iter != names.end() ? std::optional<ID>(iter->second) : std::nullopt;
}

std::optional<UStringView> NormalizeName(UStringView name, WCHAR* buffer, size_t bufferCount)
{
	if (!StringUtil::ToUpperCase(name, buffer, bufferCount)) return std::nullopt;
	return UStringView(buffer, name.length());
}

}  // namespace

namespace IniNameRegistry {

IniSectionID InternSection(UStringView name)
{
	WCHAR buffer[256];
	const auto normalized = NormalizeName(name, buffer, std::size(buffer));
	return normalized ? InternName(GetSections(), *normalized) : IniSectionID{};
}

IniOptionID InternOption(UStringView name)
{
	WCHAR buffer[256];
	const auto normalized = NormalizeName(name, buffer, std::size(buffer));
	return normalized ? InternName(GetOptions(), *normalized) : IniOptionID{};
}

std::optional<IniSectionID> FindSection(UStringView name)
{
	WCHAR buffer[256];
	const auto normalized = NormalizeName(name, buffer, std::size(buffer));
	return normalized ? FindName(GetSections(), *normalized) : std::nullopt;
}

std::optional<IniOptionID> FindOption(UStringView name)
{
	WCHAR buffer[256];
	const auto normalized = NormalizeName(name, buffer, std::size(buffer));
	return normalized ? FindName(GetOptions(), *normalized) : std::nullopt;
}

}  // namespace IniNameRegistry
