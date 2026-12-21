// Copyright (c) Rainmeter Team. Source code licensed under GNU GPL v2 (see LICENSE file).

#pragma once

#include "String.h"
#include <memory>

namespace FileUtil {

enum class Encoding : BYTE
{
	ANSI,
	UTF8,
	UTF16LE
};

Encoding GetEncoding(const BYTE* buffer, const size_t& size);

std::unique_ptr<BYTE[]> ReadFullFile(const UString& path, size_t* size = nullptr);

// Reads |path| as text. The BOM of the file determines the encoding, and a file without one is
// read as UTF-8. Both functions below open the file in text mode, so a CRLF is read back as a
// lone LF and an LF is written out as a CRLF.
bool ReadTextFile(const UString& path, UString& text);

// Decodes/reads UTF-8 and UTF-16LE text, falling back to the active ANSI codepage when a file
// without a BOM is not valid UTF-8. Line endings are preserved.
bool DecodeTextWithAnsiFallback(const BYTE* buffer, size_t size, UString& text);
bool ReadTextFileWithAnsiFallback(const UString& path, UString& text);

// Writes |text| to |path| in |encoding|, prepending a BOM for the Unicode encodings.
bool WriteTextFile(const UString& path, UStringView text, Encoding encoding);

bool GetBinaryFileBitness(const WCHAR* path, WORD& bitness);

void SetFilePinnedAttribute(const WCHAR* path);

} // namespace FileUtil
