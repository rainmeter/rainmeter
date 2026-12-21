// Copyright (c) Rainmeter Team. Source code licensed under GNU GPL v2 (see LICENSE file).

#pragma once

#include "WinTypes.h"
#include <memory>
#include <optional>
#include "String.h"
#include <type_traits>
#include <utility>
#include <vector>

#include "Map.h"

// IniFile keeps the Win32 private-profile behavior that skins depend on, with these deliberate
// differences:
// - A UTF-8 BOM or strictly valid UTF-8 content is read and written as UTF-8. The profile APIs
//   instead treat UTF-8 as ANSI, so a BOM spoils the first line and writes can mix in ACP bytes.
// - Lines are never truncated. The profile APIs silently cut very long lines at a position that
//   depends on the file contents.
// - Paths are used as given instead of being resolved against the Windows directory or through
//   IniFileMapping.
// - UTF-16LE without a BOM is detected only when NUL bytes appear where UTF-16 puts them. The
//   byte-frequency heuristic in IsTextUnicode is deliberately excluded because it accepts some
//   plain ASCII files too.
// - Section reads drop lines without '=' and always strip one matching pair of quotes from values.
//   This follows GetPrivateProfileString; GetPrivateProfileSection disagrees on both behaviors.
// - DecodedText::Parse reports every duplicate section and key. The higher-level lookup helpers
//   still use only the first match, like the profile APIs.
// - New sections in a non-empty file are separated from the existing contents by a blank line.
//
// The compatible behavior includes:
// - UTF-16LE is recognized with or without a BOM; UTF-16BE and odd-sized UTF-16LE input are
//   rejected. BOMless input that is neither UTF-16LE nor strictly valid UTF-8 uses the process
//   ANSI codepage on Windows and Windows-1252 on macOS.
// - CR, LF and CRLF end lines.
// - Names and values are trimmed only while their characters are at or below U+0020.
// - A section starts at the first non-whitespace '[' and ends at the first ']' or the end of the
//   line.
// - A key/value line splits at its first '='.
// - Only ';' as the first non-whitespace character starts a comment. '#' and trailing ';' are
//   ordinary text.
// - Keys before the first section are unreachable.
// - Values lose one matching pair of surrounding single or double quotes after trimming.
// - Lookups are case-insensitive and use the first matching section and key. Enumeration keeps
//   file order and original spelling.
// - Writing preserves an existing file's ANSI, UTF-8 or UTF-16LE encoding. A missing file is
//   created without a BOM using ANSI on Windows and UTF-8 on macOS.
// - Writes update only the first match, preserve untouched text, append new keys and sections, and
//   emit changed lines with CRLF.
// - Replacing a value keeps the text before '=' and replaces everything after it.
// - Deleting a key removes its line; deleting a section removes its header and contents.
//
// Decoding a file and walking it are separate steps, so that a caller needing more than one pass
// -- ConfigParser needs the section names before it reads any keys -- pays for the decoding once.
// Nothing is stored and no string is copied: the views handed to the callbacks point into the
// decoded text and are only valid for the duration of the call.
namespace IniFile {

using OrderedSection = std::vector<std::pair<UString, UString>>;

class Section
{
public:
	std::optional<UStringView> GetKey(UStringView key) const;
	UString GetKey(UStringView key, UStringView defaultValue) const;
	int GetIntKey(UStringView key, int defaultValue) const;
	bool IsEmpty() const { return m_Values.empty(); }

private:
	StringMap<UString> m_Values;

	friend Section ReadSection(const UString& path, UStringView section);
};

enum class Encoding
{
	ANSI,
	UTF8,
	UTF16
};

// Reading and writing use these so both paths recognize the same malformed headers and keys.
UStringView Trim(UStringView str);
bool ParseSection(UStringView line, UStringView& name);
bool ParseKeyValue(UStringView line, UStringView& key, UStringView& value);

class DecodedText
{
public:
	static DecodedText FromMemory(const BYTE* data, size_t size);

	DecodedText(DecodedText&&) = default;
	DecodedText& operator=(DecodedText&&) = default;

	bool IsEmpty() const { return m_Length == 0; }
	UStringView GetText() const { return m_Length == 0 ? UStringView() : UStringView(m_Text.get(), m_Length); }
	Encoding GetEncoding() const { return m_Encoding; }
	bool HasBom() const { return m_HasBom; }

	// Calls |onSection| for each "[Section]" line and |onKeyValue| for each "key=value" line of
	// the section that opened last, in file order. Walking the text again costs another scan of
	// it and nothing else, since the decoding already happened.
	//
	// Every occurrence of a section is reported, the way GetPrivateProfileSectionNames lists a
	// name once per occurrence. Only the first one is readable through the profile API, so a
	// caller that wants to match it has to ignore the entries under the later ones.
	template<typename SectionFunc, typename KeyValueFunc = std::nullptr_t>
	void Parse(SectionFunc&& onSection, KeyValueFunc&& onKeyValue = nullptr) const
	{
		constexpr bool wantsKeyValues = !std::is_null_pointer_v<std::decay_t<KeyValueFunc>>;

		const UStringView text = GetText();

		bool inSection = false;
		size_t pos = 0;
		while (pos < text.length())
		{
			size_t lineEnd = text.find_first_of(USTR("\r\n"), pos);
			if (lineEnd == UStringView::npos) lineEnd = text.length();

			UStringView line = Trim(text.substr(pos, lineEnd - pos));

			// CR, LF and CRLF all end a line and can be mixed freely within one file. 0x1A is not
			// an end of file marker, and U+2028 and U+0085 are not line breaks.
			pos = lineEnd + 1;
			if (pos < text.length() && text[lineEnd] == USTR('\r') && text[pos] == USTR('\n')) ++pos;

			// A ';' comment line is dropped completely, and '#' is not a comment character at all.
			if (line.empty() || line[0] == USTR(';')) continue;

			UStringView section;
			if (ParseSection(line, section))
			{
				inSection = true;
				onSection(section);
				continue;
			}

			if constexpr (wantsKeyValues)
			{
				// Keys before the first section header are unreachable through every profile API.
				// Note that an explicit "[]" header does open a usable section with an empty name.
				if (!inSection) continue;

				UStringView key;
				UStringView value;
				if (ParseKeyValue(line, key, value)) onKeyValue(key, StripQuotes(value));
			}
		}
	}

private:
	DecodedText(std::unique_ptr<WCHAR[]> text, size_t length, Encoding encoding, bool hasBom) :
		m_Text(std::move(text)),
		m_Length(length),
		m_Encoding(encoding),
		m_HasBom(hasBom)
	{
	}

	static UStringView StripQuotes(UStringView value);

	std::unique_ptr<WCHAR[]> m_Text;
	size_t m_Length;
	Encoding m_Encoding;
	bool m_HasBom;
};

// Returns nothing if the file cannot be opened, or if it has content that no encoding this
// understands can decode, so that the caller can report it instead of reading an empty file.
std::optional<DecodedText> ReadFileText(const UString& path);

// Reads the first matching section, stores its keys in uppercase and keeps the first duplicate key.
Section ReadSection(const UString& path, UStringView section);

// Reads every key and value from the first matching section in file order, including duplicate keys.
OrderedSection ReadSectionInOrder(const UString& path, UStringView section);

// Reads the first case-insensitive occurrence of each section name in file order.
std::vector<UString> ReadSectionNames(const UString& path);

// Reads the first matching key from the first matching section. Returns nothing if the file cannot
// be read or the section or key is missing.
std::optional<UString> ReadKey(const UString& path, UStringView section, UStringView key);

// Returns defaultValue if the file cannot be read or the section or key is missing. An empty value
// in the file is returned as an empty string.
UString ReadKey(const UString& path, UStringView section, UStringView key, UStringView defaultValue);

// Returns defaultValue if the file cannot be read or the section or key is missing. An empty or
// nonnumeric value in the file returns zero.
int ReadIntKey(const UString& path, UStringView section, UStringView key, int defaultValue);

// Edits .ini files with the compatibility behavior summarized above.
//
// Changes stay in memory until Save is called. Destroying a Writer does not save it, because a
// destructor could not report a write failure to the caller.
class Writer
{
public:
	explicit Writer(const UString& path);
	~Writer();

	Writer(const Writer&) = delete;
	Writer& operator=(const Writer&) = delete;

	bool IsValid() const;
	void WriteKey(UStringView section, UStringView key, UStringView value);
	void DeleteKey(UStringView section, UStringView key);
	void DeleteSection(UStringView section);
	void WriteSection(UStringView section, const std::vector<UString>& lines);
	bool Save();

private:
	struct Impl;
	std::unique_ptr<Impl> m_Impl;
};

bool WriteKey(const UString& path, UStringView section, UStringView key, UStringView value);
bool DeleteKey(const UString& path, UStringView section, UStringView key);
bool DeleteSection(const UString& path, UStringView section);
bool WriteSection(const UString& path, UStringView section, const std::vector<UString>& lines);

}  // namespace IniFile
