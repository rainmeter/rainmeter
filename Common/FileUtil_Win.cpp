// Copyright (c) Rainmeter Team. Source code licensed under GNU GPL v2 (see LICENSE file).

#include "StdAfx.h"
#include "FileUtil.h"
#include "ScopedFunction.h"
#include "StringUtil.h"

#include <climits>
#include <Imagehlp.h>
#include <Shlwapi.h>

namespace FileUtil {

const Encoding DefaultEncoding = Encoding::ANSI;

PathType GetPathType(const UString& path)
{
	const DWORD attributes = GetFileAttributes(path.c_str());
	if (attributes == INVALID_FILE_ATTRIBUTES)
	{
		const DWORD error = GetLastError();
		return error == ERROR_FILE_NOT_FOUND || error == ERROR_PATH_NOT_FOUND ? PathType::Missing : PathType::Error;
	}

	return attributes & FILE_ATTRIBUTE_DIRECTORY ? PathType::Directory : PathType::File;
}

bool RemoveFile(const UString& path)
{
	return DeleteFile(path.c_str()) != FALSE;
}

std::optional<FileInfo> GetFileInfo(const UString& path)
{
	WIN32_FILE_ATTRIBUTE_DATA data;
	if (!GetFileAttributesEx(path.c_str(), GetFileExInfoStandard, &data) ||
		(data.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY)) return std::nullopt;

	return FileInfo{
		((uint64_t)data.nFileSizeHigh << 32) | data.nFileSizeLow,
		((uint64_t)data.ftLastWriteTime.dwHighDateTime << 32) | data.ftLastWriteTime.dwLowDateTime
	};
}

void EnumerateFolder(const UString& path, const std::vector<UString>& filters, bool subfolders, EnumerateFolderCallback onFile, void* context)
{
	if (path.empty()) return;

	UString folder = path;
	if (folder.back() != USTR('\\') && folder.back() != USTR('/')) folder += USTR('\\');

	WIN32_FIND_DATA data;
	HANDLE search = FindFirstFile((folder + USTR("*")).c_str(), &data);
	if (search == INVALID_HANDLE_VALUE) return;
	const auto closeSearch = Scoped([&] { FindClose(search); });

	do
	{
		if (data.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY)
		{
			if (subfolders && wcscmp(data.cFileName, USTR(".")) != 0 && wcscmp(data.cFileName, USTR("..")) != 0)
			{
				EnumerateFolder(folder + data.cFileName, filters, subfolders, onFile, context);
			}
		}
		else if (filters.empty() || std::any_of(filters.begin(), filters.end(), [&](const UString& filter)
		{
			return !filter.empty() && PathMatchSpec(data.cFileName, filter.c_str());
		}))
		{
			onFile(folder + data.cFileName, context);
		}
	}
	while (FindNextFile(search, &data));
}

bool LooksLikeUtf16LE(const BYTE* data, size_t size)
{
	// The statistics flag can mistake plain ASCII for UTF-16.
	int flags = IS_TEXT_UNICODE_ASCII16 | IS_TEXT_UNICODE_CONTROLS;
	return IsTextUnicode(data, (int)std::min<size_t>(size, INT_MAX), &flags) != FALSE;
}

size_t DecodeText(const BYTE* data, size_t size, Encoding encoding, WCHAR* output)
{
	if (encoding == Encoding::UTF16LE)
	{
		if (size % sizeof(WCHAR)) return 0;
		memcpy(output, data, size);
		return size / sizeof(WCHAR);
	}

	if (size > INT_MAX) return 0;

	const bool utf8 = encoding == Encoding::UTF8;
	return MultiByteToWideChar(utf8 ? CP_UTF8 : CP_ACP, utf8 ? MB_ERR_INVALID_CHARS : 0, (const char*)data, (int)size, output, (int)size);
}

bool AppendEncodedText(UStringView text, Encoding encoding, std::vector<BYTE>& bytes)
{
	if (text.empty()) return true;

	const size_t offset = bytes.size();
	if (encoding == Encoding::UTF16LE)
	{
		if (text.size() > (SIZE_MAX - offset) / sizeof(WCHAR)) return false;

		bytes.resize(offset + text.size() * sizeof(WCHAR));
		memcpy(bytes.data() + offset, text.data(), text.size() * sizeof(WCHAR));
		return true;
	}

	if (text.size() > INT_MAX) return false;

	const UINT cp = encoding == Encoding::UTF8 ? CP_UTF8 : CP_ACP;
	const DWORD flags = encoding == Encoding::UTF8 ? WC_ERR_INVALID_CHARS : 0;
	const int size = WideCharToMultiByte(cp, flags, text.data(), (int)text.size(), nullptr, 0, nullptr, nullptr);
	if (!size || (size_t)size > SIZE_MAX - offset) return false;

	bytes.resize(offset + size);
	return WideCharToMultiByte(cp, flags, text.data(), (int)text.size(), (char*)bytes.data() + offset, size, nullptr, nullptr) == size;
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

bool WriteFullFile(const UString& path, const std::vector<BYTE>& bytes)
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

// Reads and allocates memory for file in path. Returns unique_ptr containing address to allocated memory.
std::unique_ptr<BYTE[]> ReadFullFile(const UString& path, size_t* size)
{
	FILE* file;
	if (_wfopen_s(&file, path.c_str(), L"rb") != 0)
	{
		return nullptr;
	}

	fseek(file, 0L, SEEK_END);
	size_t fileSize = ftell(file);
	fseek(file, 0L, SEEK_SET);

	std::unique_ptr<BYTE[]> buffer(new (std::nothrow) BYTE[fileSize + 3]);
	if (buffer)
	{
		fread_s(buffer.get(), fileSize + 3, 1, fileSize, file);

		// Triple null terminate the buffer
		buffer[fileSize] = 0;
		buffer[fileSize + 1] = 0;
		buffer[fileSize + 2] = 0;
	}
	fclose(file);

	if (size)
	{
		*size = fileSize;
	}

	return buffer;
}

bool ReadTextFile(const UString& path, UString& text)
{
	// The BOM of an existing file overrides the encoding given here, so this is the encoding of a
	// file which does not have one.
	FILE* file;
	if (_wfopen_s(&file, path.c_str(), L"r, ccs=UTF-8") != 0)
	{
		return false;
	}

	WCHAR buffer[4096];
	while (fgetws(buffer, _countof(buffer), file))
	{
		text += buffer;
	}

	const bool result = ferror(file) == 0;
	fclose(file);

	return result;
}

// A text mode stream turns an LF into a CRLF, which would leave a CR of its own in front of any
// CRLF the text already has. Reduce the line endings to LF so that each ends up as one CRLF.
static UString ToLineFeeds(UStringView text)
{
	UString result;
	result.reserve(text.length());

	for (size_t i = 0, length = text.length(); i < length; ++i)
	{
		if (text[i] == L'\r' && i + 1 < length && text[i + 1] == L'\n') continue;

		result += text[i];
	}

	return result;
}

bool WriteTextFile(const UString& path, UStringView text, Encoding encoding)
{
	UString mode = L"w";
	switch (encoding)
	{
	case Encoding::UTF8:
		mode += L", ccs=UTF-8";
		break;

	case Encoding::UTF16LE:
		mode += L", ccs=UTF-16LE";
		break;
	}

	FILE* file;
	if (_wfopen_s(&file, path.c_str(), mode.c_str()) != 0)
	{
		return false;
	}

	const UString lines = ToLineFeeds(text);

	// A stream without a ccs is byte oriented, and fputws() would convert the text through the
	// locale of the CRT rather than the active code page, which is only set for LC_NUMERIC here.
	const bool result = (encoding == Encoding::ANSI) ?
		fputs(StringUtil::Narrow(lines).c_str(), file) >= 0 :
		fputws(lines.c_str(), file) >= 0;

	fclose(file);

	return result;
}

bool GetBinaryFileBitness(const WCHAR* path, WORD& bitness)
{
	HANDLE hFile = INVALID_HANDLE_VALUE;
	HANDLE hMapping = INVALID_HANDLE_VALUE;
	LPVOID addrMapping = nullptr;

	auto cleanUp = [&](bool ret) -> bool
	{
		if (addrMapping)
		{
			UnmapViewOfFile(addrMapping);
			addrMapping = nullptr;
		}

		if (hMapping)
		{
			CloseHandle(hMapping);
			hMapping = nullptr;
		}

		if (hFile)
		{
			CloseHandle(hFile);
			hFile = nullptr;
		}

		return ret;
	};

	hFile = CreateFile(path, GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_READONLY, nullptr);
	if (!hFile || hFile == INVALID_HANDLE_VALUE) return cleanUp(false);

	hMapping = CreateFileMapping(hFile, nullptr, PAGE_READONLY | SEC_IMAGE, 0, 0, nullptr);
	if (!hMapping || hMapping == INVALID_HANDLE_VALUE) return cleanUp(false);

	addrMapping = MapViewOfFile(hMapping, FILE_MAP_READ, 0, 0, 0);
	if (!addrMapping) return cleanUp(false);

	PIMAGE_NT_HEADERS pHeader = ImageNtHeader(addrMapping);
	if (!pHeader) return cleanUp(false);

	bitness = pHeader->FileHeader.Machine;

	return cleanUp(true);
}

void SetFilePinnedAttribute(const WCHAR* path)
{
	DWORD attrs = GetFileAttributes(path);
	if (attrs == INVALID_FILE_ATTRIBUTES) return;

	attrs |= FILE_ATTRIBUTE_PINNED;
	attrs &= ~FILE_ATTRIBUTE_UNPINNED;
	SetFileAttributes(path, attrs);
}

} // namespace FileUtil
