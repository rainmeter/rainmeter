// Copyright (c) Rainmeter Team. Source code licensed under GNU GPL v2 (see LICENSE file).

#include "StdAfx.h"
#include "CommandUtil.h"
#include "PathUtil.h"
#include <Shellapi.h>
#include <Mmsystem.h>

namespace CommandUtil {

void Execute(const UString& file, const UString& args)
{
	SHELLEXECUTEINFO si = {sizeof(SHELLEXECUTEINFO)};
	si.lpVerb = USTR("open");
	si.lpFile = file.c_str();
	si.nShow = SW_SHOWNORMAL;

	DWORD type = GetFileAttributes(si.lpFile);
	if (type & FILE_ATTRIBUTE_DIRECTORY && type != 0xFFFFFFFF)
	{
		ShellExecute(si.hwnd, si.lpVerb, si.lpFile, nullptr, nullptr, si.nShow);
	}
	else
	{
		UString dir = PathUtil::GetFolderFromFilePath(file);
		si.lpDirectory = dir.c_str();
		si.lpParameters = args.empty() ? nullptr : args.c_str();
		si.fMask = SEE_MASK_DOENVSUBST | SEE_MASK_FLAG_NO_UI;
		ShellExecuteEx(&si);
	}
}

void PlaySoundFile(const UString& file, bool loop)
{
	DWORD flags = SND_FILENAME | SND_ASYNC;
	if (loop) flags |= SND_LOOP | SND_NODEFAULT;
	::PlaySound(file.c_str(), nullptr, flags);
}

void StopSound()
{
	::PlaySound(nullptr, nullptr, SND_PURGE);
}

}  // namespace CommandUtil
