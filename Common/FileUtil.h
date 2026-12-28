// Copyright (c) Rainmeter Team. Source code licensed under GNU GPL v2 (see LICENSE file).

#pragma once

#include "String.h"
#include <windows.h>
#include <cstdint>
#include <memory>
#include <optional>
#include <vector>

namespace FileUtil {

enum class Encoding : BYTE
{
	ANSI,
	UTF8,
	UTF16LE
};

enum class PathType
{
	Missing,
	File,
	Directory,
	Error
};

extern const Encoding DefaultEncoding;

PathType GetPathType(const UString& path);

bool RemoveFile(const UString& path);

struct FileInfo
{
	uint64_t size;
	uint64_t lastWriteTime;

	bool operator==(const FileInfo&) const = default;
};

// The timestamp is in platform-specific units and can be used to detect file changes.
std::optional<FileInfo> GetFileInfo(const UString& path);

using EnumerateFolderCallback = void (*)(UString path, void* context);

// Filters match file names case-insensitively using * and ?. An empty list matches all files.
// Calls onFile synchronously with the path of each matching file.
void EnumerateFolder(const UString& path, const std::vector<UString>& filters, bool subfolders, EnumerateFolderCallback onFile, void* context);

bool ReadBytes(const UString& path, std::vector<BYTE>& bytes);
bool WriteFullFile(const UString& path, const std::vector<BYTE>& bytes);
bool LooksLikeUtf16LE(const BYTE* data, size_t size);

// The caller supplies space for one WCHAR per byte, or one per two bytes for UTF-16LE.
size_t DecodeText(const BYTE* data, size_t size, Encoding encoding, WCHAR* output);
bool AppendEncodedText(UStringView text, Encoding encoding, std::vector<BYTE>& bytes);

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
