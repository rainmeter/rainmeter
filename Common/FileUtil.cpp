// Copyright (c) Rainmeter Team. Source code licensed under GNU GPL v2 (see LICENSE file).

#include "StdAfx.h"
#include "FileUtil.h"
#include <climits>

namespace FileUtil {

Encoding GetEncoding(const BYTE* buffer, const size_t& size)
{
	if (size >= 3 && buffer[0] == 0xEF && buffer[1] == 0xBB && buffer[2] == 0xBF) return Encoding::UTF8;
	if (size >= 2 && buffer[0] == 0xFF && buffer[1] == 0xFE)                      return Encoding::UTF16LE;

	return Encoding::ANSI;
}

bool DecodeTextWithAnsiFallback(const BYTE* buffer, size_t size, UString& text)
{
	if (size > INT_MAX) return false;

	const Encoding encoding = GetEncoding(buffer, size);
	const bool utf16 = encoding == Encoding::UTF16LE;
	if (utf16 && size % sizeof(WCHAR) != 0) return false;

	const size_t offset = utf16 ? 2 : encoding == Encoding::UTF8 ? 3 : 0;
	const size_t length = size - offset;
	if (length == 0)
	{
		text.clear();
		return true;
	}

	UString decoded(utf16 ? length / sizeof(WCHAR) : length, USTR('\0'));
	size_t count = DecodeText(buffer + offset, length, utf16 ? Encoding::UTF16LE : Encoding::UTF8, decoded.data());
	if (!count && encoding == Encoding::ANSI)
	{
		count = DecodeText(buffer, size, Encoding::ANSI, decoded.data());
	}

	if (!count) return false;

	decoded.resize(count);
	text = std::move(decoded);
	return true;
}

bool ReadTextFileWithAnsiFallback(const UString& path, UString& text)
{
	size_t size;
	std::unique_ptr<BYTE[]> buffer = ReadFullFile(path, &size);
	return buffer && DecodeTextWithAnsiFallback(buffer.get(), size, text);
}

} // namespace FileUtil
