// Copyright (c) Rainmeter Team. Source code licensed under GNU GPL v2 (see LICENSE file).

#include "FontCollection.h"

#include <algorithm>
#include <cmath>

namespace Gfx {

namespace {

UString ToString(CFStringRef string)
{
	UString result(CFStringGetLength(string), USTR('\0'));
	CFStringGetCharacters(string, CFRangeMake(0, result.size()), (UniChar*)result.data());
	return result;
}

float GetWeight(CTFontDescriptorRef descriptor)
{
	CFDictionaryRef traits = (CFDictionaryRef)CTFontDescriptorCopyAttribute(descriptor, kCTFontTraitsAttribute);
	float weight = 0.0f;
	if (traits)
	{
		CFNumberRef value = (CFNumberRef)CFDictionaryGetValue(traits, kCTFontWeightTrait);
		if (value) CFNumberGetValue(value, kCFNumberFloatType, &weight);
		CFRelease(traits);
	}

	return weight;
}

}  // namespace

FontCollection::~FontCollection()
{
	for (auto descriptor : m_Descriptors) CFRelease(descriptor);
}

bool FontCollection::AddFile(const UChar* file)
{
	CFStringRef path = CFStringCreateWithCharacters(kCFAllocatorDefault, (const UniChar*)file, std::char_traits<UChar>::length(file));
	CFURLRef url = CFURLCreateWithFileSystemPath(kCFAllocatorDefault, path, kCFURLPOSIXPathStyle, false);
	CFRelease(path);
	if (!url) return false;

	CFArrayRef descriptors = CTFontManagerCreateFontDescriptorsFromURL(url);
	CFRelease(url);
	if (!descriptors) return false;

	const CFIndex count = CFArrayGetCount(descriptors);
	for (CFIndex i = 0; i < count; ++i)
	{
		auto descriptor = (CTFontDescriptorRef)CFArrayGetValueAtIndex(descriptors, i);
		if (std::any_of(m_Descriptors.begin(), m_Descriptors.end(), [&](auto existing) { return CFEqual(existing, descriptor); })) continue;

		m_Descriptors.push_back((CTFontDescriptorRef)CFRetain(descriptor));
	}

	CFRelease(descriptors);
	return count != 0;
}

bool FontCollection::InitializeCollection()
{
	return true;
}

bool FontCollection::GetSystemFontFamilies(UINT32& familyCount, UString& families)
{
	std::vector<UString> names;
	CFArrayRef array = CTFontManagerCopyAvailableFontFamilyNames();
	if (array)
	{
		for (CFIndex i = 0; i < CFArrayGetCount(array); ++i)
		{
			names.push_back(ToString((CFStringRef)CFArrayGetValueAtIndex(array, i)));
		}

		CFRelease(array);
	}

	familyCount = FormatFontFamilies(names, families);
	return familyCount != 0;
}

bool FontCollection::GetFontFamilies(UINT32& familyCount, UString& families)
{
	std::vector<UString> names;
	for (auto descriptor : m_Descriptors)
	{
		CFStringRef name = (CFStringRef)CTFontDescriptorCopyAttribute(descriptor, kCTFontFamilyNameAttribute);
		if (name)
		{
			names.push_back(ToString(name));
			CFRelease(name);
		}
	}

	familyCount = FormatFontFamilies(names, families);
	return familyCount != 0;
}

CTFontRef PlatformFontCollection::CreateFont(CFStringRef name, CGFloat size, int weight, bool italic) const
{
	CTFontDescriptorRef best = nullptr;
	float bestScore = 100.0f;

	// Convert the Windows font weight to Core Text's -1 to 1 range.
	const float targetWeight = weight < 400 ? (weight - 400) / 399.0f : (weight - 400) / 599.0f;

	for (auto descriptor : m_Descriptors)
	{
		CTFontRef font = CTFontCreateWithFontDescriptor(descriptor, size, nullptr);
		if (!font) continue;

		CFStringRef family = CTFontCopyFamilyName(font);
		CFStringRef full = CTFontCopyFullName(font);
		CFStringRef postScript = CTFontCopyPostScriptName(font);
		const bool exact = CFStringCompare(full, name, kCFCompareCaseInsensitive) == kCFCompareEqualTo ||
			CFStringCompare(postScript, name, kCFCompareCaseInsensitive) == kCFCompareEqualTo;
		const bool sameFamily = CFStringCompare(family, name, kCFCompareCaseInsensitive) == kCFCompareEqualTo;
		const bool isItalic = (CTFontGetSymbolicTraits(font) & kCTFontItalicTrait) != 0;
		CFRelease(postScript);
		CFRelease(full);
		CFRelease(family);
		CFRelease(font);
		if (!sameFamily && !exact) continue;

		// Prefer the requested italic style over a closer weight match.
		const float score = std::abs(GetWeight(descriptor) - targetWeight) + (italic != isItalic ? 2.0f : 0.0f);
		if (score < bestScore)
		{
			bestScore = score;
			best = descriptor;
		}
	}

	return best ? CTFontCreateWithFontDescriptor(best, size, nullptr) : nullptr;
}

}  // namespace Gfx
