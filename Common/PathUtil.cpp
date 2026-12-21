// Copyright (c) Rainmeter Team. Source code licensed under GNU GPL v2 (see LICENSE file).

#include "StdAfx.h"
#include "PathUtil.h"

namespace PathUtil {

bool IsSeparator(WCHAR ch)
{
	return ch == L'\\' || ch == L'/';
}

bool IsDotOrDotDot(const WCHAR* path)
{
	return path[0] == L'.' && (path[1] == L'\0' || (path[1] == L'.' && path[2] == L'\0'));
}

bool IsUNC(const UString& path)
{
	return path.length() >= 2 && IsSeparator(path[0]) && IsSeparator(path[1]);
}

bool IsAbsolute(const UString& path)
{
	return (path.find(L":\\") != UString::npos ||
		path.find(L":/") != UString::npos ||
		IsUNC(path));
}

void AppendBackslashIfMissing(UString& path)
{
	if (!path.empty() && !IsSeparator(path[path.length() - 1]))
	{
		path += L'\\';
	}
}

void RemoveLeadingBackslash(UString& path)
{
	if (!path.empty() && IsSeparator(path[0]))
	{
		path.erase(path.begin());
	}
}

void RemoveTrailingBackslash(UString& path)
{
	if (!path.empty() && IsSeparator(path[path.length() - 1]))
	{
		path.pop_back();
	}
}

void RemoveLeadingAndTrailingBackslash(UString& path)
{
	RemoveLeadingBackslash(path);
	RemoveTrailingBackslash(path);
}

UString GetFolderFromFilePath(const UString& filePath)
{
	UString::size_type pos = filePath.find_last_of(L"\\/");
	if (pos != UString::npos)
	{
		return filePath.substr(0, pos + 1);
	}
	return L".\\";
}

UStringView GetFileNameWithoutExtension(UStringView path)
{
	const auto fileNamePos = path.find_last_of(L"\\/");
	if (fileNamePos != UStringView::npos) path.remove_prefix(fileNamePos + 1);

	const auto extensionPos = path.find_last_of(L'.');
	if (extensionPos != UStringView::npos) path.remove_suffix(path.size() - extensionPos);

	return path;
}

// Extracts volume path from program path.
// E.g.:
//   "C:\path\" to "C:"
//   "\\server\share\" to "\\server\share"
//   "\\server\C:\path\" to "\\server\C:"
UString GetVolume(const UString& path)
{
	UString::size_type pos;
	if ((pos = path.find_first_of(L':')) != UString::npos)
	{
		return path.substr(0, pos + 1);
	}
	else if (IsUNC(path))
	{
		if ((pos = path.find_first_of(L"\\/", 2)) != UString::npos)
		{
			UString::size_type pos2;
			if ((pos2 = path.find_first_of(L"\\/", pos + 1)) != UString::npos ||
				pos != (path.length() - 1))
			{
				pos = pos2;
			}
		}

		return path.substr(0, pos);
	}

	return UString();
}

void ExpandEnvironmentVariables(UString& path, UString::size_type start)
{
	UString::size_type pos;
	if ((pos = path.find(L'%', start)) != UString::npos &&
		path.find(L'%', pos + 2) != UString::npos)
	{
		DWORD bufSize = 4096;
		WCHAR* buffer = new WCHAR[bufSize];

		// %APPDATA% is a special case.
		pos = path.find(L"%APPDATA%", pos);
		if (pos != UString::npos)
		{
			HRESULT hr = SHGetFolderPath(nullptr, CSIDL_APPDATA, nullptr, SHGFP_TYPE_CURRENT, buffer);
			if (SUCCEEDED(hr))
			{
				size_t len = wcslen(buffer);
				do
				{
					path.replace(pos, 9, buffer, len);
				}
				while ((pos = path.find(L"%APPDATA%", pos + len)) != UString::npos);
			}
		}

		if ((pos = path.find(L'%', start)) != UString::npos &&
			path.find(L'%', pos + 2) != UString::npos)
		{
			// Expand the environment variables.
			do
			{
				DWORD ret = ExpandEnvironmentStrings(path.c_str(), buffer, bufSize);
				if (ret == 0)  // Error
				{
					break;
				}
				if (ret <= bufSize)  // Fits in the buffer
				{
					path.assign(buffer, ret - 1);
					break;
				}

				delete [] buffer;
				buffer = nullptr;
				bufSize = ret;
				buffer = new WCHAR[bufSize];
			}
			while (true);
		}

		delete [] buffer;
		buffer = nullptr;
	}
}

}  // namespace PathUtil
