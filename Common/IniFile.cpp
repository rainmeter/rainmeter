// Copyright (c) Rainmeter Team. Source code licensed under GNU GPL v2 (see LICENSE file).

#include "StdAfx.h"
#include "IniFile.h"
#include "FileUtil.h"
#include "StringUtil.h"

#include <optional>
#include <vector>

namespace {

enum class DetectedEncoding
{
	Unknown8Bit,
	UTF8,
	UTF16,
	Unreadable
};

DetectedEncoding DetectEncoding(const BYTE* data, size_t size)
{
	// UTF-16BE is not supported.
	if (size >= 2 && data[0] == 0xFE && data[1] == 0xFF) return DetectedEncoding::Unreadable;

	// An odd byte count leaves half a code unit dangling, and the file is rejected outright.
	if (size >= 2 && data[0] == 0xFF && data[1] == 0xFE)
	{
		return (size % 2 == 0) ? DetectedEncoding::UTF16 : DetectedEncoding::Unreadable;
	}
	if (size >= 3 && data[0] == 0xEF && data[1] == 0xBB && data[2] == 0xBF)
	{
		return DetectedEncoding::UTF8;
	}

	// UTF-16LE is detected by content too, so a file without a BOM reads exactly like one with it.
	// Both tests below need a 0x00 byte to pass, and ANSI text has none, so neither can claim an
	// ANSI file. IS_TEXT_UNICODE_STATISTICS is left out because it decides from byte frequency
	// alone and does say yes to some plain ASCII. A file wrongly taken for UTF-16 decodes to
	// garbage, which means no sections, no keys, and nothing in the log to say why.
	int flags = IS_TEXT_UNICODE_ASCII16 | IS_TEXT_UNICODE_CONTROLS;
	if (size >= 2 && IsTextUnicode(data, (int)std::min<size_t>(size, INT_MAX), &flags))
	{
		return (size % 2 == 0) ? DetectedEncoding::UTF16 : DetectedEncoding::Unreadable;
	}

	return DetectedEncoding::Unknown8Bit;
}

std::unique_ptr<WCHAR[]> Decode(const BYTE* data, size_t size, size_t& textLength, IniFile::Encoding& fileEncoding, bool& hasBom)
{
	textLength = 0;
	fileEncoding = IniFile::Encoding::ANSI;
	hasBom = false;
	if (!data || size == 0) return nullptr;

	const DetectedEncoding encoding = DetectEncoding(data, size);
	if (encoding == DetectedEncoding::Unreadable) return nullptr;

	if (encoding == DetectedEncoding::UTF16)
	{
		hasBom = data[0] == 0xFF && data[1] == 0xFE;
		fileEncoding = IniFile::Encoding::UTF16;
		const size_t offset = hasBom ? 2 : 0;
		const size_t count = (size - offset) / 2;
		if (count == 0) return nullptr;

		std::unique_ptr<WCHAR[]> text(new (std::nothrow) WCHAR[count]);
		if (!text) return nullptr;

		memcpy(text.get(), data + offset, count * sizeof(WCHAR));
		textLength = count;
		return text;
	}
	const bool utf8Bom = encoding == DetectedEncoding::UTF8;
	hasBom = utf8Bom;
	if (utf8Bom) fileEncoding = IniFile::Encoding::UTF8;
	const size_t offset = utf8Bom ? 3 : 0;
	const size_t byteCount = size - offset;
	if (byteCount == 0 || byteCount > INT_MAX) return nullptr;

	// A UTF-8 character cannot produce more UTF-16 code units than it consumes bytes, so decoding
	// directly into this buffer validates the whole file and produces the result in one pass.
	std::unique_ptr<WCHAR[]> text(new (std::nothrow) WCHAR[byteCount]);
	if (!text) return nullptr;
	const int utf8Count = MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, (const char*)data + offset, (int)byteCount, text.get(), (int)byteCount);
	if (utf8Count > 0)
	{
		fileEncoding = IniFile::Encoding::UTF8;
		textLength = (size_t)utf8Count;
		return text;
	}
	if (utf8Bom) return nullptr;

	// Match the profile API fallback by decoding with the process ANSI codepage and accepting
	// invalid input. CP1252 maps its undefined bytes to C1 controls, while codepage 65001 replaces
	// each invalid UTF-8 byte with U+FFFD. The output cannot have more characters than the input has
	// bytes, so the same buffer is large enough.
	const int count = MultiByteToWideChar(CP_ACP, 0, (const char*)data, (int)size, text.get(), (int)size);
	if (count <= 0) return nullptr;

	textLength = (size_t)count;
	return text;
}

bool IsEmptyUnicodeBom(size_t size, const IniFile::DecodedText& decoded)
{
	return decoded.IsEmpty() && decoded.HasBom() &&
		((size == 2 && decoded.GetEncoding() == IniFile::Encoding::UTF16) ||
		(size == 3 && decoded.GetEncoding() == IniFile::Encoding::UTF8));
}

struct Document
{
	UString text;
	IniFile::Encoding encoding = IniFile::Encoding::ANSI;
	bool hasBom = false;
};

struct Line
{
	size_t begin;
	size_t contentEnd;
	size_t end;
};

struct SectionRange
{
	size_t header;
	size_t end;
	size_t separator;
};

bool ContainsNull(UStringView value)
{
	return value.find(USTR('\0')) != UStringView::npos;
}

UStringView TrimRequest(UStringView value)
{
	// The profile APIs trim only spaces from names supplied by the caller, even though names in
	// the file are trimmed of every character at or below 0x20.
	size_t begin = 0;
	while (begin < value.length() && value[begin] == USTR(' ')) ++begin;

	size_t end = value.length();
	while (end > begin && value[end - 1] == USTR(' ')) --end;

	return value.substr(begin, end - begin);
}

bool EqualsNoCase(UStringView left, UStringView right)
{
	if (left.empty() || right.empty()) return left.empty() && right.empty();
	if (left.length() > INT_MAX || right.length() > INT_MAX) return false;

	return CompareStringOrdinal(
		left.data(), (int)left.length(), right.data(), (int)right.length(), TRUE) == CSTR_EQUAL;
}

std::vector<Line> ParseLines(const UString& text)
{
	std::vector<Line> lines;

	size_t pos = 0;
	while (pos < text.length())
	{
		size_t lineEnd = text.find_first_of(USTR("\r\n"), pos);
		if (lineEnd == UString::npos) lineEnd = text.length();

		size_t next = lineEnd;
		if (next < text.length())
		{
			++next;
			if (text[lineEnd] == USTR('\r') && next < text.length() && text[next] == USTR('\n')) ++next;
		}

		lines.push_back({ pos, lineEnd, next });
		pos = next;
	}

	return lines;
}

UStringView GetLine(const UString& text, const Line& line)
{
	return UStringView(text).substr(line.begin, line.contentEnd - line.begin);
}

std::optional<SectionRange> FindSection(const UString& text, const std::vector<Line>& lines, UStringView requested)
{
	requested = TrimRequest(requested);

	for (size_t i = 0; i < lines.size(); ++i)
	{
		UStringView name;
		if (!IniFile::ParseSection(GetLine(text, lines[i]), name) || !EqualsNoCase(name, requested)) continue;

		size_t end = i + 1;
		for (; end < lines.size(); ++end)
		{
			UStringView nextName;
			if (IniFile::ParseSection(GetLine(text, lines[end]), nextName)) break;
		}

		// Blank lines at the end are separators rather than section contents. Keeping them outside
		// the edit range is why deleting or replacing a section leaves those lines behind.
		size_t separator = end;
		while (separator > i + 1 && IniFile::Trim(GetLine(text, lines[separator - 1])).empty()) --separator;

		return SectionRange{ i, end, separator };
	}

	return std::nullopt;
}

std::optional<size_t> FindKey(const UString& text, const std::vector<Line>& lines, const SectionRange& section, UStringView requested)
{
	requested = TrimRequest(requested);

	for (size_t i = section.header + 1; i < section.end; ++i)
	{
		const UStringView line = IniFile::Trim(GetLine(text, lines[i]));
		if (line.empty() || line[0] == USTR(';')) continue;

		UStringView key;
		UStringView value;
		if (IniFile::ParseKeyValue(line, key, value) && EqualsNoCase(key, requested)) return i;
	}

	return std::nullopt;
}

bool ReadBytes(const UString& path, std::vector<BYTE>& bytes)
{
	HANDLE file = CreateFile(path.c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
	if (file == INVALID_HANDLE_VALUE) return false;

	LARGE_INTEGER fileSize;
	if (!GetFileSizeEx(file, &fileSize))
	{
		CloseHandle(file);
		return false;
	}
	if (fileSize.QuadPart < 0 || (uint64_t)fileSize.QuadPart > SIZE_MAX)
	{
		CloseHandle(file);
		return false;
	}

	bytes.resize((size_t)fileSize.QuadPart);
	size_t offset = 0;
	while (offset < bytes.size())
	{
		const DWORD count = (DWORD)std::min<size_t>(bytes.size() - offset, MAXDWORD);
		DWORD read = 0;
		if (!ReadFile(file, bytes.data() + offset, count, &read, nullptr) || read != count)
		{
			CloseHandle(file);
			return false;
		}
		offset += read;
	}

	CloseHandle(file);
	return true;
}

bool LoadDocument(const UString& path, Document& document)
{
	const DWORD attributes = GetFileAttributes(path.c_str());
	if (attributes == INVALID_FILE_ATTRIBUTES)
	{
		const DWORD error = GetLastError();
		if (error == ERROR_FILE_NOT_FOUND || error == ERROR_PATH_NOT_FOUND) return true;
		return false;
	}
	if (attributes & FILE_ATTRIBUTE_DIRECTORY) return false;

	std::vector<BYTE> bytes;
	if (!ReadBytes(path, bytes)) return false;

	IniFile::DecodedText decoded = IniFile::DecodedText::FromMemory(bytes.data(), bytes.size());

	// A BOM by itself is a valid empty Unicode file, not a decoding failure.
	if (!bytes.empty() && decoded.IsEmpty() && !IsEmptyUnicodeBom(bytes.size(), decoded))
	{
		return false;
	}

	document.text.assign(decoded.GetText());
	document.encoding = decoded.GetEncoding();
	document.hasBom = decoded.HasBom();
	return true;
}

bool Encode(const Document& document, std::vector<BYTE>& bytes)
{
	if (document.encoding == IniFile::Encoding::UTF16)
	{
		const size_t bomSize = document.hasBom ? 2 : 0;
		if (document.text.length() > (SIZE_MAX - bomSize) / sizeof(WCHAR))
		{
			return false;
		}

		bytes.resize(bomSize + document.text.length() * sizeof(WCHAR));
		if (document.hasBom)
		{
			bytes[0] = 0xFF;
			bytes[1] = 0xFE;
		}
		if (!document.text.empty()) memcpy(bytes.data() + bomSize, document.text.data(), document.text.length() * sizeof(WCHAR));
		return true;
	}

	if (document.encoding == IniFile::Encoding::UTF8)
	{
		if (document.text.length() > INT_MAX) return false;

		const int size = WideCharToMultiByte(CP_UTF8, WC_ERR_INVALID_CHARS, document.text.data(), (int)document.text.length(), nullptr, 0, nullptr, nullptr);
		if (size == 0 && !document.text.empty()) return false;

		const size_t bomSize = document.hasBom ? 3 : 0;
		bytes.resize(bomSize + (size_t)size);
		if (document.hasBom)
		{
			bytes[0] = 0xEF;
			bytes[1] = 0xBB;
			bytes[2] = 0xBF;
		}
		if (size != 0 && WideCharToMultiByte(CP_UTF8, WC_ERR_INVALID_CHARS, document.text.data(), (int)document.text.length(), (char*)bytes.data() + bomSize, size, nullptr, nullptr) != size)
		{
			return false;
		}

		return true;
	}

	if (document.text.length() > INT_MAX)
	{
		return false;
	}

	// This is intentionally lossy to preserve the behavior of files that failed strict UTF-8
	// validation and were therefore detected as ANSI.
	const int size = WideCharToMultiByte(CP_ACP, 0, document.text.data(), (int)document.text.length(), nullptr, 0, nullptr, nullptr);
	if (size == 0 && !document.text.empty()) return false;

	bytes.resize((size_t)size);
	if (size != 0 && WideCharToMultiByte(CP_ACP, 0, document.text.data(), (int)document.text.length(), (char*)bytes.data(), size, nullptr, nullptr) == 0)
	{
		return false;
	}

	return true;
}

bool WriteBytes(const UString& path, const std::vector<BYTE>& bytes)
{
	HANDLE file = CreateFile(path.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
	if (file == INVALID_HANDLE_VALUE) return false;

	size_t offset = 0;
	while (offset < bytes.size())
	{
		const DWORD count = (DWORD)std::min<size_t>(bytes.size() - offset, MAXDWORD);
		DWORD written = 0;
		if (!WriteFile(file, bytes.data() + offset, count, &written, nullptr) || written != count)
		{
			CloseHandle(file);
			return false;
		}
		offset += written;
	}

	if (!CloseHandle(file)) return false;
	return true;
}

bool SaveDocument(const UString& path, const Document& document)
{
	std::vector<BYTE> bytes;
	if (!Encode(document, bytes)) return false;
	if (!WriteBytes(path, bytes)) return false;

	return true;
}

void AppendLine(UString& text, size_t offset, UStringView line)
{
	UString inserted;
	if (offset > 0 && text[offset - 1] != USTR('\r') && text[offset - 1] != USTR('\n')) inserted = USTR("\r\n");
	inserted.append(line);
	inserted += USTR("\r\n");
	text.insert(offset, inserted);
}

void AppendSection(UString& text, UStringView section, const std::vector<UStringView>& lines)
{
	if (!text.empty())
	{
		if (text.back() != USTR('\r') && text.back() != USTR('\n'))
		{
			text += USTR("\r\n\r\n");
		}
		else
		{
			size_t previous = text.length() - 1;
			if (text[previous] == USTR('\n') && previous > 0 && text[previous - 1] == USTR('\r')) --previous;
			if (previous == 0 || (text[previous - 1] != USTR('\r') && text[previous - 1] != USTR('\n'))) text += USTR("\r\n");
		}
	}

	text += USTR('[');
	text.append(section);
	text += USTR("]\r\n");
	for (UStringView line : lines)
	{
		text.append(line);
		text += USTR("\r\n");
	}
}

bool Validate(UStringView value)
{
	return !ContainsNull(value);
}

bool ApplyWriteKey(Document& document, UStringView section, UStringView key, UStringView value)
{
	const std::vector<Line> lines = ParseLines(document.text);
	const std::optional<SectionRange> foundSection = FindSection(document.text, lines, section);
	if (!foundSection)
	{
		UString entry(key);
		entry += USTR('=');
		entry.append(value);
		AppendSection(document.text, section, { UStringView(entry) });
		return true;
	}

	const std::optional<size_t> foundKey = FindKey(document.text, lines, *foundSection, key);
	if (foundKey)
	{
		const Line& line = lines[*foundKey];
		const size_t equals = GetLine(document.text, line).find(USTR('='));
		UString replacement(value);
		replacement += USTR("\r\n");

		// Replacing through the old terminator discards everything after '=' and gives the edited
		// line a CRLF, even when the rest of the file uses another line ending.
		document.text.replace(line.begin + equals + 1, line.end - line.begin - equals - 1, replacement);
	}
	else
	{
		const size_t offset = foundSection->separator < lines.size() ? lines[foundSection->separator].begin : document.text.length();
		UString entry(key);
		entry += USTR('=');
		entry.append(value);
		AppendLine(document.text, offset, entry);
	}

	return true;
}

bool ApplyDeleteKey(Document& document, UStringView section, UStringView key)
{
	const std::vector<Line> lines = ParseLines(document.text);
	const std::optional<SectionRange> foundSection = FindSection(document.text, lines, section);
	if (!foundSection) return false;

	const std::optional<size_t> foundKey = FindKey(document.text, lines, *foundSection, key);
	if (!foundKey) return false;

	const Line& line = lines[*foundKey];
	document.text.erase(line.begin, line.end - line.begin);
	return true;
}

bool ApplyDeleteSection(Document& document, UStringView section)
{
	const std::vector<Line> lines = ParseLines(document.text);
	const std::optional<SectionRange> foundSection = FindSection(document.text, lines, section);
	if (!foundSection) return false;

	const size_t begin = lines[foundSection->header].begin;
	const size_t end = foundSection->separator < lines.size() ? lines[foundSection->separator].begin : document.text.length();
	document.text.erase(begin, end - begin);
	return true;
}

bool ApplyWriteSection(Document& document, UStringView section, const std::vector<UString>& entries)
{
	std::vector<UStringView> entryViews;
	entryViews.reserve(entries.size());
	for (const UString& entry : entries) entryViews.emplace_back(entry);

	const std::vector<Line> lines = ParseLines(document.text);
	const std::optional<SectionRange> foundSection = FindSection(document.text, lines, section);
	if (!foundSection)
	{
		AppendSection(document.text, section, entryViews);
		return true;
	}

	const Line& header = lines[foundSection->header];
	const size_t end = foundSection->separator < lines.size() ? lines[foundSection->separator].begin : document.text.length();
	UString replacement;
	if (header.end == header.contentEnd) replacement = USTR("\r\n");
	for (UStringView entry : entryViews)
	{
		replacement.append(entry);
		replacement += USTR("\r\n");
	}
	document.text.replace(header.end, end - header.end, replacement);
	return true;
}

}  // namespace

namespace IniFile {

DecodedText DecodedText::FromMemory(const BYTE* data, size_t size)
{
	size_t length = 0;
	Encoding encoding = Encoding::ANSI;
	bool hasBom = false;
	std::unique_ptr<WCHAR[]> text = Decode(data, size, length, encoding, hasBom);
	return DecodedText(std::move(text), length, encoding, hasBom);
}

std::optional<DecodedText> ReadFileText(const UString& path)
{
	size_t size = 0;
	const std::unique_ptr<BYTE[]> data = FileUtil::ReadFullFile(path, &size);
	if (!data) return std::nullopt;

	DecodedText text = DecodedText::FromMemory(data.get(), size);

	// A file with bytes in it that decodes to nothing was turned down by the encoding detection:
	// UTF-16BE, or an odd byte count. Report it rather than hand back empty text, which the caller
	// cannot tell apart from an empty file.
	if (size != 0 && text.IsEmpty() && !IsEmptyUnicodeBom(size, text)) return std::nullopt;

	return std::optional<DecodedText>(std::move(text));
}

std::optional<UStringView> Section::GetKey(UStringView key) const
{
	WCHAR buffer[256];
	if (!StringUtil::ToUpperCase(key, buffer, _countof(buffer))) return std::nullopt;

	const auto iter = m_Values.find(buffer);
	if (iter == m_Values.end()) return std::nullopt;

	return UStringView(iter->second);
}

UString Section::GetKey(UStringView key, UStringView defaultValue) const
{
	const auto value = GetKey(key);
	return UString(value ? *value : defaultValue);
}

int Section::GetIntKey(UStringView key, int defaultValue) const
{
	const auto value = GetKey(key);
	return value ? (int)wcstol(value->data(), nullptr, 10) : defaultValue;
}

Section ReadSection(const UString& path, UStringView section)
{
	Section result;
	const std::optional<DecodedText> text = ReadFileText(path);
	if (!text) return result;

	section = TrimRequest(section);
	bool foundSection = false;
	bool inSection = false;
	text->Parse(
		[&](UStringView name)
		{
			inSection = !foundSection && EqualsNoCase(name, section);
			if (inSection) foundSection = true;
		},
		[&](UStringView key, UStringView value)
		{
			if (!inSection) return;

			WCHAR buffer[256];
			if (StringUtil::ToUpperCase(key, buffer, _countof(buffer)))
			{
				result.m_Values.emplace(buffer, UString(value));
			}
		});

	return result;
}

OrderedSection ReadSectionInOrder(const UString& path, UStringView section)
{
	OrderedSection result;
	const std::optional<DecodedText> text = ReadFileText(path);
	if (!text) return result;

	section = TrimRequest(section);
	bool foundSection = false;
	bool inSection = false;
	text->Parse(
		[&](UStringView name)
		{
			inSection = !foundSection && EqualsNoCase(name, section);
			if (inSection) foundSection = true;
		},
		[&](UStringView key, UStringView value)
		{
			if (inSection) result.emplace_back(key, value);
		});

	return result;
}

std::vector<UString> ReadSectionNames(const UString& path)
{
	std::vector<UString> names;
	const std::optional<DecodedText> text = ReadFileText(path);
	if (!text) return names;

	text->Parse(
		[&](UStringView name)
		{
			for (const auto& existing : names)
			{
				if (EqualsNoCase(existing, name)) return;
			}

			names.emplace_back(name);
		});
	return names;
}

std::optional<UString> ReadKey(const UString& path, UStringView section, UStringView key)
{
	const std::optional<DecodedText> text = ReadFileText(path);
	if (!text) return std::nullopt;

	section = TrimRequest(section);
	key = TrimRequest(key);
	bool foundSection = false;
	bool inSection = false;
	std::optional<UString> value;
	text->Parse(
		[&](UStringView name)
		{
			inSection = !foundSection && EqualsNoCase(name, section);
			if (inSection) foundSection = true;
		},
		[&](UStringView found, UStringView foundValue)
		{
			if (inSection && !value && EqualsNoCase(found, key))
			{
				value.emplace(foundValue);
			}
		});

	return value;
}

UString ReadKey(const UString& path, UStringView section, UStringView key, UStringView defaultValue)
{
	const auto value = ReadKey(path, section, key);
	return value ? *value : UString(defaultValue);
}

int ReadIntKey(const UString& path, UStringView section, UStringView key, int defaultValue)
{
	const auto value = ReadKey(path, section, key);
	return value ? (int)wcstol(value->c_str(), nullptr, 10) : defaultValue;
}

// Whitespace is every character at or below 0x20 and nothing else, so U+00A0 and U+3000 survive.
UStringView Trim(UStringView str)
{
	size_t begin = 0;
	while (begin < str.length() && str[begin] <= USTR(' ')) ++begin;

	size_t end = str.length();
	while (end > begin && str[end - 1] <= USTR(' ')) --end;

	return str.substr(begin, end - begin);
}

bool ParseSection(UStringView line, UStringView& name)
{
	line = Trim(line);
	if (line.empty() || line[0] != USTR('[')) return false;

	name = line.substr(1);
	const size_t close = name.find(USTR(']'));
	if (close != UStringView::npos) name = name.substr(0, close);
	name = Trim(name);
	return true;
}

bool ParseKeyValue(UStringView line, UStringView& key, UStringView& value)
{
	line = Trim(line);
	const size_t equals = line.find(USTR('='));
	if (equals == UStringView::npos) return false;

	key = Trim(line.substr(0, equals));
	value = Trim(line.substr(equals + 1));
	return true;
}

// One surrounding pair of double or single quotes, removed from every value.
UStringView DecodedText::StripQuotes(UStringView value)
{
	return StringUtil::StripLeadingAndTrailingQuotes(value, true);
}

struct Writer::Impl
{
	UString path;
	Document document;
	bool valid = false;
	bool changed = false;
};

Writer::Writer(const UString& path) : m_Impl(std::make_unique<Impl>())
{
	m_Impl->path = path;
	m_Impl->valid = LoadDocument(path, m_Impl->document);
}

Writer::~Writer() = default;

bool Writer::IsValid() const
{
	return m_Impl->valid;
}

void Writer::WriteKey(UStringView section, UStringView key, UStringView value)
{
	if (!m_Impl->valid) return;
	if (!Validate(section) || !Validate(key) || !Validate(value))
	{
		m_Impl->valid = false;
		return;
	}

	if (ApplyWriteKey(m_Impl->document, section, key, value)) m_Impl->changed = true;
}

void Writer::DeleteKey(UStringView section, UStringView key)
{
	if (!m_Impl->valid) return;
	if (!Validate(section) || !Validate(key))
	{
		m_Impl->valid = false;
		return;
	}

	if (ApplyDeleteKey(m_Impl->document, section, key)) m_Impl->changed = true;
}

void Writer::DeleteSection(UStringView section)
{
	if (!m_Impl->valid) return;
	if (!Validate(section))
	{
		m_Impl->valid = false;
		return;
	}

	if (ApplyDeleteSection(m_Impl->document, section)) m_Impl->changed = true;
}

void Writer::WriteSection(UStringView section, const std::vector<UString>& entries)
{
	if (!m_Impl->valid) return;
	if (!Validate(section))
	{
		m_Impl->valid = false;
		return;
	}

	for (const UString& entry : entries)
	{
		if (!Validate(entry))
		{
			m_Impl->valid = false;
			return;
		}
	}

	if (ApplyWriteSection(m_Impl->document, section, entries)) m_Impl->changed = true;
}

bool Writer::Save()
{
	if (!m_Impl->valid) return false;
	if (!m_Impl->changed) return true;
	if (!SaveDocument(m_Impl->path, m_Impl->document)) return false;

	m_Impl->changed = false;
	return true;
}

bool WriteKey(const UString& path, UStringView section, UStringView key, UStringView value)
{
	Writer ini(path);
	ini.WriteKey(section, key, value);
	return ini.Save();
}

bool DeleteKey(const UString& path, UStringView section, UStringView key)
{
	Writer ini(path);
	ini.DeleteKey(section, key);
	return ini.Save();
}

bool DeleteSection(const UString& path, UStringView section)
{
	Writer ini(path);
	ini.DeleteSection(section);
	return ini.Save();
}

bool WriteSection(const UString& path, UStringView section, const std::vector<UString>& entries)
{
	Writer ini(path);
	ini.WriteSection(section, entries);
	return ini.Save();
}

}  // namespace IniFile
