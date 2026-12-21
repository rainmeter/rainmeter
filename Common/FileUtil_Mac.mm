// Copyright (c) Rainmeter Team. Source code licensed under GNU GPL v2 (see LICENSE file).

#import <Foundation/Foundation.h>

#include "FileUtil.h"
#include "../Mac/NSStringUtil.h"

#include <sys/stat.h>
#include <climits>

namespace FileUtil {

const Encoding DefaultEncoding = Encoding::UTF8;

PathType GetPathType(const UString& path)
{
	NSString* name = ToNSString(path);
	if (!name || path.find(USTR('\0')) != UString::npos) return PathType::Error;

	struct stat info;
	if (stat(name.fileSystemRepresentation, &info) != 0)
	{
		return errno == ENOENT ? PathType::Missing : PathType::Error;
	}

	if (S_ISDIR(info.st_mode)) return PathType::Directory;
	return S_ISREG(info.st_mode) ? PathType::File : PathType::Error;
}

std::unique_ptr<BYTE[]> ReadFullFile(const UString& path, size_t* size)
{
	if (GetPathType(path) != PathType::File) return nullptr;

	NSData* data = [NSData dataWithContentsOfFile:ToNSString(path) options:NSDataReadingMappedIfSafe error:nil];
	if (!data || data.length > SIZE_MAX - 3) return nullptr;

	std::unique_ptr<BYTE[]> buffer(new (std::nothrow) BYTE[data.length + 3]);
	if (!buffer) return nullptr;

	[data getBytes:buffer.get() length:data.length];

	// Triple null terminate the buffer for the shared file parser.
	memset(buffer.get() + data.length, 0, 3);
	if (size) *size = data.length;

	return buffer;
}

bool WriteFullFile(const UString& path, const std::vector<BYTE>& bytes)
{
	NSString* name = ToNSString(path);
	if (!name || path.find(USTR('\0')) != UString::npos) return false;

	NSData* data = [NSData dataWithBytesNoCopy:(void*)bytes.data() length:bytes.size() freeWhenDone:NO];
	return [data writeToFile:name atomically:NO];
}

bool LooksLikeUtf16LE(const BYTE* data, size_t size)
{
	// ASCII headers and line breaks have a zero high byte in UTF-16LE.
	const size_t limit = std::min<size_t>(size, 512);
	size_t ascii = 0;

	for (size_t i = 0; i + 1 < limit; i += 2)
	{
		if (data[i + 1] != 0) continue;
		if (data[i] == '\r' || data[i] == '\n' || data[i] == '\t') return true;
		if (data[i] >= ' ' && data[i] < 127) ++ascii;
	}

	return ascii > 0 && ascii == limit / 2;
}

static NSStringEncoding GetStringEncoding(Encoding encoding)
{
	if (encoding == Encoding::UTF16LE) return NSUTF16LittleEndianStringEncoding;
	if (encoding == Encoding::UTF8) return NSUTF8StringEncoding;

	// Use Windows-1252 for legacy ANSI skin files.
	return NSWindowsCP1252StringEncoding;
}

size_t DecodeText(const BYTE* data, size_t size, Encoding encoding, WCHAR* output)
{
	NSString* text = [[NSString alloc] initWithBytes:data length:size encoding:GetStringEncoding(encoding)];
	NSData* decoded = [text dataUsingEncoding:NSUTF16LittleEndianStringEncoding];
	if (!decoded) return 0;

	[decoded getBytes:output length:decoded.length];
	return decoded.length / sizeof(WCHAR);
}

bool AppendEncodedText(UStringView text, Encoding encoding, std::vector<BYTE>& bytes)
{
	if (text.empty()) return true;

	NSData* data = [ToNSString(text) dataUsingEncoding:GetStringEncoding(encoding) allowLossyConversion:encoding == Encoding::ANSI];
	if (!data || data.length > SIZE_MAX - bytes.size()) return false;

	const size_t offset = bytes.size();
	bytes.resize(offset + data.length);
	[data getBytes:bytes.data() + offset length:data.length];
	return true;
}

}  // namespace FileUtil
