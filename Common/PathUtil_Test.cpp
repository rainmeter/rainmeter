// Copyright (c) Rainmeter Team. Source code licensed under GNU GPL v2 (see LICENSE file).

#include "String.h"
#include "PathUtil.h"
#include "UnitTest.h"
#include <Shlobj.h>

namespace PathUtil {

TEST_CLASS(Common_PathUtil_Test)
{
public:
	TEST_METHOD(TestIsSeparator)
	{
		Assert::IsTrue(IsSeparator(USTR('\\')));
		Assert::IsTrue(IsSeparator(USTR('/')));
		Assert::IsFalse(IsSeparator(USTR('.')));
	}

	TEST_METHOD(TestIsDotOrDotDot)
	{
		Assert::IsTrue(IsDotOrDotDot(USTR(".")));
		Assert::IsTrue(IsDotOrDotDot(USTR("..")));
		Assert::IsFalse(IsDotOrDotDot(USTR("...")));
		Assert::IsFalse(IsDotOrDotDot(USTR("")));
	}

	TEST_METHOD(TestIsUNC)
	{
		Assert::IsTrue(IsUNC(USTR("\\\\server")));
		Assert::IsTrue(IsUNC(USTR("//server")));
	}

	TEST_METHOD(TestIsAbsolute)
	{
		Assert::IsTrue(IsAbsolute(USTR("\\\\server")));
		Assert::IsTrue(IsAbsolute(USTR("C:\\test")));
		Assert::IsTrue(IsAbsolute(USTR("C:/test")));
		Assert::IsFalse(IsAbsolute(USTR("C:")));
	}

	TEST_METHOD(TestAppendBackslashIfMissing)
	{
		UString path;
		AppendBackslashIfMissing(path);
		Assert::IsTrue(path.empty());

		UString path2 = USTR("C:\\test");
		AppendBackslashIfMissing(path2);
		Assert::IsTrue(path2 == USTR("C:\\test\\"));

		UString path3 = USTR("C:\\test\\");
		AppendBackslashIfMissing(path3);
		Assert::IsTrue(path3 == USTR("C:\\test\\"));
	}

	TEST_METHOD(TestGetFolderFromFilePath)
	{
		Assert::IsTrue(GetFolderFromFilePath(USTR("C:\\test.txt")) == USTR("C:\\"));
	}

	TEST_METHOD(TestGetFileNameWithoutExtension)
	{
		Assert::IsTrue(GetFileNameWithoutExtension(USTR("C:\\test.txt")) == USTR("test"));
		Assert::IsTrue(GetFileNameWithoutExtension(USTR("C:/folder.name/test")) == USTR("test"));
		Assert::IsTrue(GetFileNameWithoutExtension(USTR(".gitignore")).empty());
	}

	TEST_METHOD(TestGetVolume)
	{
		Assert::IsTrue(GetVolume(USTR("C:\\test.txt")) == USTR("C:"));
		Assert::IsTrue(GetVolume(USTR("\\\\server\\share\\")) == USTR("\\\\server\\share"));
		Assert::IsTrue(GetVolume(USTR("\\\\server\\C:\\path\\")) == USTR("\\\\server\\C:"));
	}

	TEST_METHOD(TestExpandEnvironmentVariables)
	{
		WCHAR appdataPath[MAX_PATH];
		SHGetFolderPath(nullptr, CSIDL_APPDATA, nullptr, SHGFP_TYPE_CURRENT, appdataPath);

		WCHAR windirPath[MAX_PATH];
		ExpandEnvironmentStrings(USTR("%WINDIR%"), windirPath, MAX_PATH);

		UString test = USTR("%APPDATA%");
		PathUtil::ExpandEnvironmentVariables(test);
		Assert::IsTrue(test == appdataPath);

		UString test2 = USTR("%APPDATA%%WINDIR%");
		PathUtil::ExpandEnvironmentVariables(test2);
		Assert::IsTrue(test2 == ((UString)appdataPath + windirPath));

		UString test3 = USTR("%APPDATA%%WINDIR%%APPDATA%");
		PathUtil::ExpandEnvironmentVariables(test3);
		Assert::IsTrue(test3 == ((UString)appdataPath + windirPath + appdataPath));
	}
};

}  // namespace PathUtil
