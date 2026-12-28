// Copyright (c) Rainmeter Team. Source code licensed under GNU GPL v2 (see LICENSE file).

#include "StdAfx.h"
#include "../Common/IniFile.h"
#include "../Common/Map.h"
#include "../Common/PathUtil.h"
#include "../Common/StringParser.h"
#include "../Common/StringUtil.h"
#include "CommandHandler.h"
#include "ConfigParser.h"
#include "DialogAbout.h"
#include "DialogDebug.h"
#include "DialogManage.h"
#include "Measure.h"
#include "Meter.h"
#include "Logger.h"
#include "Rainmeter.h"
#include "Skin.h"
#include "System.h"
#include "../Common/Clipboard.h"
#include "TrayIcon.h"
#include "resource.h"

#include <cmath>
#include <limits>

namespace {

struct BangInfo
{
	Bang bang;
	const WCHAR* name;
	uint8_t argCount;
	void (* handlerFunc)(const BangInfo& bangInfo, std::vector<UString>& args, Skin* skin);
};

struct SectionBangInfo
{
	enum class Type : BYTE
	{
		Meter,
		Measure,

		// Aimed at the skin rather than at one of its sections, so |typeId| means nothing.
		Skin
	};

	const WCHAR* name;
	uint8_t argCount;

	Type type;
	UINT typeId;

	union
	{
		MeterBangFunc meterFunc;
		MeasureBangFunc measureFunc;
		SkinBangFunc skinFunc;
	};
};

UString BuildConfigPath(const UString& folderPath, const UString& file)
{
	return UString(folderPath + (file.empty() ? USTR("") : USTR("\\")) + file);
}

bool DoesConfigExist(const UString& folderPath, const UString& file = UString())
{
	if (!folderPath.empty())
	{
		UString path = GetRainmeter().GetSkinPath() + BuildConfigPath(folderPath, file);
		return (_waccess_s(path.c_str(), 0) == 0);
	}
	return false;
}

void DoBang(const BangInfo& bangInfo, std::vector<UString>& args, Skin* skin)
{
	// !SetOption may leave out the section name in favor of the section running the action.
	if (bangInfo.bang == Bang::SetOption && skin && args.size() + 1 == bangInfo.argCount)
	{
		Section* section = skin->GetCurrentSection();
		if (!section)
		{
			LogWarningF(skin, USTR("!%s: Section name required"), bangInfo.name);
			return;
		}

		args.insert(args.begin(), section->GetOriginalName());
	}

	const size_t argsCount = args.size();
	if (argsCount >= bangInfo.argCount)
	{
		if (argsCount == bangInfo.argCount && skin)
		{
			skin->DoBang(bangInfo.bang, args);
		}
		else
		{
			// Use the specified window instead of skin parameter.
			if (argsCount > bangInfo.argCount)
			{
				UString& folderPath = args[bangInfo.argCount];
				if (!folderPath.empty() && (folderPath.length() != 1 || folderPath[0] != USTR('*')))
				{
					Skin* other = GetRainmeter().GetSkin(folderPath);
					if (other)
					{
						other->DoBang(bangInfo.bang, args);
					}
					else if (DoesConfigExist(folderPath))
					{
						LogWarningF(skin, USTR("!%s: Skin \"%s\" is not active"), bangInfo.name, folderPath.c_str());
					}
					else
					{
						LogErrorF(skin, USTR("!%s: Skin \"%s\" does not exist"), bangInfo.name, folderPath.c_str());
					}
					return;
				}
			}

			// No skin defined -> apply to all.
			for (const auto& ip : GetRainmeter().GetAllSkins())
			{
				ip.second->DoBang(bangInfo.bang, args);
			}
		}
	}
	else
	{
		// For backwards compatibility.
		if (bangInfo.bang == Bang::CommandMeasure && argsCount >= 1)
		{
			UString& firstArg = args[0];
			UString::size_type pos = firstArg.find_first_of(USTR(' '));
			if (pos != UString::npos)
			{
				UString newArg = firstArg.substr(0, pos);
				firstArg.erase(0, pos + 1);
				args.insert(args.begin(), newArg);

				LogWarningF(skin, USTR("!%s: Two parameters required, only one given"), bangInfo.name);
				DoBang(bangInfo, args, skin);
				return;
			}
		}

		LogErrorF(skin, USTR("!%s: Incorrect number of arguments"), bangInfo.name);
	}
}

void DoGroupBang(const BangInfo& bangInfo, std::vector<UString>& args, Skin* skin)
{
	if (args.size() > bangInfo.argCount)
	{
		const auto windows = GetRainmeter().GetSkinsByLoadOrder(args[bangInfo.argCount]);

		// Remove extra parameters (including group).
		args.resize(bangInfo.argCount);

		for (const auto& ip : windows)
		{
			DoBang(bangInfo, args, ip.second);
		}
	}
	else
	{
		LogErrorF(skin, USTR("!%s: Incorrect number of arguments"), bangInfo.name);
	}
}

// Runs the bang for each section of |skin| in |group|.
void DoSectionGroupBang(const SectionBangInfo& bangInfo, UStringView group, std::vector<UString>& args, Skin* skin)
{
	const bool isMeter = bangInfo.type == SectionBangInfo::Type::Meter;
	auto handleSection = [&](Section* section)
	{
		if (section->GetTypeID() != bangInfo.typeId || !section->BelongsToGroup(group)) return;

		// The handlers may modify the arguments, so hand each section its own copy.
		std::vector<UString> sectionArgs = args;
		if (isMeter)
		{
			bangInfo.meterFunc((Meter*)section, sectionArgs, skin);
		}
		else
		{
			bangInfo.measureFunc((Measure*)section, sectionArgs, skin);
		}
	};

	if (isMeter)
	{
		for (Meter* meter : skin->GetMeters()) handleSection(meter);
	}
	else
	{
		for (Measure* measure : skin->GetMeasures()) handleSection(measure);
	}
}

void DoSectionBang(const SectionBangInfo& bangInfo, std::vector<UString>& args, Skin* skin)
{
	if (!skin)
	{
		LogErrorF(USTR("!%s: Not run from a skin"), bangInfo.name);
		return;
	}

	if (bangInfo.type == SectionBangInfo::Type::Skin)
	{
		if (args.size() != bangInfo.argCount)
		{
			LogErrorF(skin, USTR("!%s: Incorrect number of arguments"), bangInfo.name);
			return;
		}

		bangInfo.skinFunc(args, skin);
		return;
	}

	Section* section = nullptr;
	if (args.size() == (size_t)bangInfo.argCount + 1U)
	{
		const UString name = std::move(args[0]);
		args.erase(args.begin());

		UStringView group = name;
		if (ConsumeGroupSelector(group))
		{
			DoSectionGroupBang(bangInfo, group, args, skin);
			return;
		}

		section = skin->GetSection(name);
		if (!section)
		{
			const bool isMeter = bangInfo.type == SectionBangInfo::Type::Meter;
			LogErrorF(skin, USTR("!%s: %s [%s] not found"), bangInfo.name, isMeter ? USTR("Meter") : USTR("Measure"), name.c_str());
			return;
		}
	}
	else if (args.size() == bangInfo.argCount)
	{
		section = skin->GetCurrentSection();
		if (!section)
		{
			LogWarningF(skin, USTR("!%s: Section name required"), bangInfo.name);
			return;
		}
	}
	else
	{
		LogErrorF(skin, USTR("!%s: Incorrect number of arguments"), bangInfo.name);
		return;
	}

	if (section->GetTypeID() != bangInfo.typeId)
	{
		LogErrorF(skin, USTR("!%s: Invalid bang for [%s]"), bangInfo.name, section->GetName());
		return;
	}

	if (bangInfo.type == SectionBangInfo::Type::Meter)
	{
		bangInfo.meterFunc((Meter*)section, args, skin);
	}
	else
	{
		bangInfo.measureFunc((Measure*)section, args, skin);
	}
}

void Internal_DoActivateBang(std::vector<UString>& args, Skin* skin, LPCWSTR bangName)
{
	// References: DoActivateSkinBang, DoToggleSkinBang
	UString folderPath;
	UString file;
	const size_t argCount = args.size();
	if (argCount > 0)
	{
		folderPath = args[0];
		if (argCount == 1)
		{
			if (GetRainmeter().ActivateSkin(folderPath)) return;
		}
		else
		{
			file = args[1];
			if (GetRainmeter().ActivateSkin(folderPath, file)) return;
		}
	}

	if (!folderPath.empty())
	{
		UString path = BuildConfigPath(folderPath, file);
		if (DoesConfigExist(folderPath, file))
		{
			LogNoticeF(skin, USTR("!%s: \"%s\" exists, but is not available. Please refresh Rainmeter."), bangName, path.c_str());
		}
		else
		{
			LogErrorF(skin, USTR("!%s: \"%s\" does not exist"), bangName, path.c_str());
		}
		return;
	}

	LogErrorF(skin, USTR("!%s: Invalid parameters"), bangName);
}

}  // namespace

void CommandHandler::ExecuteCommand(const WCHAR* command, Skin* skin, bool multi)
{
	// Remove any leading whitespace
	while (iswspace(command[0])) ++command;

	if (command[0] == USTR('!'))	// Bang
	{
		++command;	// Skip "!"

		if (_wcsnicmp(USTR("Execute"), command, 7) == 0)
		{
			command += 7;
			command = wcschr(command, USTR('['));
			if (!command) return;
		}
		else
		{
			if (_wcsnicmp(command, USTR("Rainmeter"), 9) == 0)
			{
				// Skip "Rainmeter" for backwards compatibility
				command += 9;
			}

			UStringView bang;
			std::vector<UString> args;

			// Find the first space
			const WCHAR* pos = wcschr(command, USTR(' '));
			if (pos)
			{
				bang = UStringView(command, pos - command);
				args = ParseString(pos + 1, skin ? &skin->GetParser() : nullptr);
			}
			else
			{
				bang = command;
			}

			ExecuteBang(bang, args, skin);
			return;
		}
	}

	if (multi && command[0] == USTR('['))	// Multi-bang
	{
		UString bangs = command;
		UString::size_type start = UString::npos;
		int count = 0;
		for (size_t i = 0, isize = bangs.size(); i < isize; ++i)
		{
			if (bangs[i] == USTR('['))
			{
				if (count == 0)
				{
					start = i;
				}
				++count;
			}
			else if (bangs[i] == USTR(']'))
			{
				--count;

				if (count == 0 && start != UString::npos)
				{
					// !Bang found

					// Pre-parse any "bang replacement variables"
					if (skin)
					{
						UString currentBang = bangs.substr(start, i - start + 1);
						if (ConfigParser::IsSectionVariableKey(currentBang[1]) &&
							skin->GetParser().ReplaceMeasures(currentBang))
						{
							// Surround the replacement bang with brackets (if needed) since
							// there could be more trailing bangs from the original
							if (currentBang[0] != USTR('['))
							{
								currentBang.insert(0, USTR("["));
								currentBang.append(USTR("]"));
							}

							currentBang.append(bangs.substr(i + 1));  // Append trailing bangs
							ExecuteCommand(currentBang.c_str(), skin, true);
							return;
						}
					}

					// Change ] to nullptr
					bangs[i] = USTR('\0');

					// Skip whitespace
					start = bangs.find_first_not_of(USTR(" \t\r\n"), start + 1, 4);

					const WCHAR* newCommand = bangs.c_str() + start;
					if (skin && _wcsnicmp(newCommand, USTR("!Delay "), wcslen(USTR("!Delay "))) == 0)
					{
						auto args = ParseString(newCommand + wcslen(USTR("!Delay ")), &skin->GetParser());
						if (args.size() == 1)
						{
							auto delay = skin->GetParser().ParseUInt(args[0].c_str(), 0);
							skin->DoDelayedCommand(bangs.c_str() + i + 1, delay);
							return;
						}
					}
					else
					{
						ExecuteCommand(newCommand, skin, false);
					}
				}
			}
			else if (bangs[i] == USTR('"') && isize > (i + 2) && bangs[i + 1] == USTR('"') && bangs[i + 2] == USTR('"'))
			{
				i += 3;

				UString::size_type pos = bangs.find(USTR("\"\"\""), i);
				if (pos != UString::npos)
				{
					i = pos + 2;	// Skip "", loop will skip last "
				}
			}
		}
	}
	else
	{
		// Check for built-ins
		if (_wcsnicmp(USTR("PLAY"), command, 4) == 0)
		{
			if (command[4] == USTR(' ') ||                      // PLAY
				_wcsnicmp(USTR("LOOP "), &command[4], 5) == 0)  // PLAYLOOP
			{
				command += 4;	// Skip PLAY

				DWORD flags = SND_FILENAME | SND_ASYNC;

				if (command[0] != USTR(' '))
				{
					flags |= SND_LOOP | SND_NODEFAULT;
					command += 4;	// Skip LOOP
				}

				++command;	// Skip the space
				if (command[0] != USTR('\0'))
				{
					UString sound = command;

					// Strip the quotes
					UString::size_type len = sound.length();
					if (len >= 2 && sound[0] == USTR('"') && sound[len - 1] == USTR('"'))
					{
						len -= 2;
						sound.assign(sound, 1, len);
					}

					if (skin)
					{
						skin->GetParser().ReplaceMeasures(sound);
						skin->MakePathAbsolute(sound);
					}

					PlaySound(sound.c_str(), nullptr, flags);
				}
				return;
			}
			else if (_wcsnicmp(USTR("STOP"), &command[4], 4) == 0)  // PLAYSTOP
			{
				PlaySound(nullptr, nullptr, SND_PURGE);
				return;
			}
		}

		// Run command
		UString tmpSz = command;
		if (skin)
		{
			// If the command is a section variable or a new style variable,
			// surround the command with brackets and replace it with the variable.
			// This allows for section variables to completely replace a bang sequence.
			// ex. LeftMouseUpAction=[SomeMeasureName]  or  LeftMouseUpAction=[#NewStyleVar]
			// Note: This assumes the |command| does not start with a variable key (&, #, $, \)
			bool isVar = (ConfigParser::IsSectionVariableKey(tmpSz[0]) || skin->GetMeasure(tmpSz));
			if (isVar)
			{
				tmpSz.insert(0, USTR("["));
				tmpSz.append(USTR("]"));
			}

			if (skin->GetParser().ReplaceMeasures(tmpSz) && isVar)
			{
				ExecuteCommand(tmpSz.c_str(), skin, true);
				return;
			}
		}

		RunCommand(tmpSz);
	}
}

void CommandHandler::RunCommand(UString command)
{
	UString args;

	size_t notwhite = command.find_first_not_of(USTR(" \t\r\n"));
	command.erase(0, notwhite);

	size_t quotePos = command.find(USTR('"'));
	if (quotePos == 0)
	{
		size_t quotePos2 = command.find(USTR('"'), quotePos + 1);
		if (quotePos2 != UString::npos)
		{
			args.assign(command, quotePos2 + 1, command.length() - (quotePos2 + 1));
			command.assign(command, quotePos + 1, quotePos2 - quotePos - 1);
		}
		else
		{
			command.erase(0, 1);
		}
	}
	else
	{
		size_t spacePos = command.find(USTR(' '));
		if (spacePos != UString::npos)
		{
			args.assign(command, spacePos + 1, command.length() - (spacePos + 1));
			command.erase(spacePos);
		}
	}

	if (!command.empty())
	{
		RunFile(command, args);
	}
}

void CommandHandler::RunFile(const UString& file, const UString& args)
{
	// RestartRainmeter.exe is no longer shipped, but skins may still try to run it.
	const auto separatorPos = file.find_last_of(USTR("\\/"));
	const auto name = UStringView(file).substr(separatorPos == UString::npos ? 0 : separatorPos + 1);
	if (name == USTR("RestartRainmeter.exe"))
	{
		GetRainmeter().RestartApp();
		return;
	}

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

std::vector<UString> CommandHandler::ParseString(const WCHAR* str, ConfigParser* parser)
{
	std::vector<UString> result;

	if (str)
	{
		UString arg = str;

		// Split the argument between first space.
		// Or if string is in quotes, the after the second quote.

		auto addResult = [&](UString& string, bool stripQuotes)
		{
			if (stripQuotes)
			{
				size_t pos = 0;
				do
				{
					pos = string.find(USTR('"'), pos);
					if (pos != UString::npos)
					{
						string.erase(pos, 1);
					}
				}
				while (pos != UString::npos);
			}

			if (parser)
			{
				parser->ReplaceMeasures(string);
			}

			result.push_back(string);
		};

		size_t pos;
		UString newStr;
		while ((pos = arg.find_first_not_of(USTR(' '))) != UString::npos)
		{
			size_t extra = 1;
			if (arg[pos] == USTR('"'))
			{
				if (arg.size() > (pos + 2) &&
					arg[pos + 1] == USTR('"') && arg[pos + 2] == USTR('"'))
				{
					// Eat found quotes and finding ending """
					arg.erase(0, pos + 3);

					extra = 4;
					if ((pos = arg.find(USTR("\"\"\" "))) == UString::npos)
					{
						extra = 3;
						pos = arg.rfind(USTR("\"\"\""));  // search backward
					}
				}
				else
				{
					// Eat found quote and find ending quote
					arg.erase(0, pos + 1);
					pos = arg.find_first_of(USTR('"'));
				}
			}
			else
			{
				if (pos > 0)
				{
					// Eat everything until non-space (and non-quote) char
					arg.erase(0, pos);
				}

				// Find the second quote
				pos = arg.find_first_of(USTR(' '));
			}

			if (pos != UString::npos)
			{
				newStr.assign(arg, 0, pos);
				arg.erase(0, pos + extra);

				addResult(newStr, extra == 1);
			}
			else  // quote or space not found
			{
				addResult(arg, extra == 1);
				arg.clear();
				break;
			}
		}

		if (!arg.empty() && result.empty())
		{
			addResult(arg, true);
		}
	}

	return result;
}

namespace {

void DoActivateSkinBang(const BangInfo& bangInfo, std::vector<UString>& args, Skin* skin)
{
	Internal_DoActivateBang(args, skin, bangInfo.name);
}

void DoDeactivateSkinBang(const BangInfo& bangInfo, std::vector<UString>& args, Skin* skin)
{
	if (!args.empty())
	{
		if (args[0] == USTR("*"))
		{
			const auto windows = GetRainmeter().GetSkinsByLoadOrder();
			for (const auto& [_, targetSkin] : windows)
			{
				GetRainmeter().DeactivateSkin(targetSkin, -1);
			}
			return;
		}

		skin = GetRainmeter().GetSkin(args[0]);
		if (!skin)
		{
			if (!DoesConfigExist(args[0]))
			{
				LogErrorF(USTR("!%s: \"%s\" does not exist"), bangInfo.name, args[0].c_str());
			}
			return;
		}
	}

	if (skin)
	{
		GetRainmeter().DeactivateSkin(skin, -1);
	}
	else
	{
		LogErrorF(USTR("!%s: Invalid parameters"), bangInfo.name);
	}
}

void DoToggleSkinBang(const BangInfo& bangInfo, std::vector<UString>& args, Skin* skin)
{
	if (args.size() >= 1)
	{
		Skin* other = GetRainmeter().GetSkin(args[0]);
		if (other)
		{
			GetRainmeter().DeactivateSkin(other, -1);
			return;
		}

		// If the skin wasn't active, activate it.
		Internal_DoActivateBang(args, other, bangInfo.name);
	}
	else
	{
		LogErrorF(skin, USTR("!%s: Invalid parameters"), bangInfo.name);
	}
}

void DoDeactivateSkinGroupBang(const BangInfo& bangInfo, std::vector<UString>& args, Skin* skin)
{
	if (!args.empty())
	{
		const auto windows = GetRainmeter().GetSkinsByLoadOrder(args[0]);
		for (const auto& ip : windows)
		{
			GetRainmeter().DeactivateSkin(ip.second, -1);
		}
	}
	else
	{
		LogErrorF(skin, USTR("!DeactivateConfigGroup: Invalid parameters"));
	}
}

void DoLoadLayoutBang(const BangInfo& bangInfo, std::vector<UString>& args, Skin* skin)
{
	if (args.size() == 1)
	{
		if (skin)
		{
			// Delay to avoid loading theme in the middle of an update.
			UString command = USTR("!LoadLayout \"");
			command += args[0];
			command += USTR('"');
			GetRainmeter().DelayedExecuteCommand(command.c_str());
		}
		else
		{
			// Not called from a skin (or called with delay).
			GetRainmeter().LoadLayout(args[0]);
		}
	}
}

void DoSetClipBang(const BangInfo& bangInfo, std::vector<UString>& args, Skin* skin)
{
	if (!args.empty())
	{
		Clipboard::SetText(args[0]);
	}
	else
	{
		LogErrorF(skin, USTR("!SetClip: Invalid parameter"));
	}
}

void DoSendKeyBang(const BangInfo& bangInfo, std::vector<UString>& args, Skin* skin)
{
	if (args.size() != 1)
	{
		LogErrorF(skin, USTR("!SendKey: Incorrect number of arguments"));
		return;
	}

	static const struct
	{
		const WCHAR* name;
		WORD key;
	} keys[] =
	{
		{ USTR("MediaNextTrack"), VK_MEDIA_NEXT_TRACK },
		{ USTR("MediaPrevTrack"), VK_MEDIA_PREV_TRACK },
		{ USTR("MediaStop"), VK_MEDIA_STOP },
		{ USTR("MediaPlayPause"), VK_MEDIA_PLAY_PAUSE },
		{ USTR("VolumeMute"), VK_VOLUME_MUTE },
		{ USTR("VolumeDown"), VK_VOLUME_DOWN },
		{ USTR("VolumeUp"), VK_VOLUME_UP }
	};

	for (const auto& key : keys)
	{
		if (_wcsicmp(args[0].c_str(), key.name) == 0)
		{
			if (!System::SendKey(key.key))
			{
				LogErrorF(skin, USTR("!SendKey: Failed to send key: %s"), key.name);
			}

			return;
		}
	}

	LogErrorF(skin, USTR("!SendKey: Unknown key: %s"), args[0].c_str());
}

void DoSetWallpaperBang(const BangInfo& bangInfo, std::vector<UString>& args, Skin* skin)
{
	const size_t argsSize = args.size();
	if (argsSize >= 1 && argsSize <= 2)
	{
		UString& file = args[0];
		const UString& style = (argsSize == 2) ? args[1] : USTR("");

		if (skin)
		{
			skin->MakePathAbsolute(file);
		}

		System::SetWallpaper(file, style);
	}
	else
	{
		LogErrorF(skin, USTR("!SetWallpaper: Invalid parameters"));
	}
}

void DoAboutBang(const BangInfo& bangInfo, std::vector<UString>& args, Skin* skin)
{
	if (!args.empty())
	{
		if (_wcsicmp(args[0].c_str(), USTR("Version")) == 0)
		{
			DialogAbout::Open();
		}
		else
		{
			DialogDebug::Open(args[0].c_str());
		}
	}
	else
	{
		DialogDebug::Open();
	}
}

void DoDebugBang(const BangInfo& bangInfo, std::vector<UString>& args, Skin* skin)
{
	if (args.empty())
	{
		DialogDebug::Open();
	}
	else if (args.size() == 1)
	{
		DialogDebug::Open(args[0].c_str());
	}
	else if (args.size() == 2 && _wcsicmp(args[0].c_str(), USTR("Skin")) == 0)
	{
		if (auto* selectedSkin = GetRainmeter().GetSkin(args[1]))
		{
			DialogDebug::OpenSkin(selectedSkin);
		}
		else
		{
			LogErrorF(skin, USTR("!Debug: Config not active: %s"), args[1].c_str());
		}
	}
	else
	{
		LogErrorF(skin, USTR("!Debug: Invalid parameters"));
	}
}

void DoManageBang(const BangInfo& bangInfo, std::vector<UString>& args, Skin* skin)
{
	const size_t argsSize = args.size();
	if (argsSize >= 2 && argsSize <= 3)
	{
		DialogManage::Open(args[0].c_str(),
			args[1].c_str(),
			(argsSize == 3) ? args[2].c_str() : USTR(""));
	}
	else if (argsSize <= 1)
	{
		DialogManage::Open(args.empty() ? USTR("") : args[0].c_str());
	}
	else
	{
		LogErrorF(skin, USTR("!Manage: Invalid parameters"));
	}
}

void DoSkinMenuBang(const BangInfo& bangInfo, std::vector<UString>& args, Skin* skin)
{
	if (!args.empty())
	{
		skin = GetRainmeter().GetSkin(args[0]);
		if (!skin)
		{
			if (DoesConfigExist(args[0]))
			{
				LogWarningF(USTR("!SkinMenu: \"%s\" is not active"), args[0].c_str());
			}
			else
			{
				LogErrorF(USTR("!SkinMenu: \"%s\" does not exist"), args[0].c_str());
			}
			return;
		}
	}

	if (skin)
	{
		POINT pos = System::GetCursorPosition();
		GetRainmeter().ShowContextMenu(pos, skin);
	}
	else
	{
		LogErrorF(USTR("!SkinMenu: Invalid parameter"));
	}
}

void DoTrayMenuBang(const BangInfo& bangInfo, std::vector<UString>& args, Skin* skin)
{
	POINT pos = System::GetCursorPosition();
	GetRainmeter().ShowContextMenu(pos, nullptr);
}

void DoResetStatsBang(const BangInfo& bangInfo, std::vector<UString>& args, Skin* skin)
{
	GetRainmeter().ResetStats();
}

void DoWriteKeyValueBang(const BangInfo& bangInfo, std::vector<UString>& args, Skin* skin)
{
	if (args.size() == 3 && skin)
	{
		// Add the skin file path to the args
		args.push_back(skin->GetFilePath());
	}
	else if (args.size() < 4)
	{
		LogErrorF(skin, USTR("!WriteKeyValue: Invalid parameters"));
		return;
	}

	UString& strIniFile = args[3];
	if (skin)
	{
		skin->MakePathAbsolute(strIniFile);
	}

	const WCHAR* iniFile = strIniFile.c_str();

	if (strIniFile.find(USTR("..\\")) != UString::npos || strIniFile.find(USTR("../")) != UString::npos)
	{
		LogErrorF(skin, USTR("!WriteKeyValue: Illegal path: %s"), iniFile);
		return;
	}

	const UString& skinPath = GetRainmeter().GetSkinPath();
	const UString& settingsPath = GetRainmeter().GetSettingsPath();
	if (_wcsnicmp(iniFile, skinPath.c_str(), skinPath.size()) != 0 &&
		_wcsnicmp(iniFile, settingsPath.c_str(), settingsPath.size()) != 0)
	{
		LogErrorF(skin, USTR("!WriteKeyValue: Illegal path: %s"), iniFile);
		return;
	}

	// Verify whether the file exists.
	if (_waccess_s(iniFile, 0) != 0)
	{
		LogErrorF(skin, USTR("!WriteKeyValue: File not found: %s"), iniFile);
		return;
	}

	// Verify whether the file is read-only.
	DWORD attr = GetFileAttributes(iniFile);
	if (attr == -1 || (attr & FILE_ATTRIBUTE_READONLY))
	{
		LogWarningF(skin, USTR("!WriteKeyValue: File is read-only: %s"), iniFile);
		return;
	}

	if (GetRainmeter().GetDebug())
	{
		LogDebugF(skin, USTR("!WriteKeyValue: Writing to: %s"), iniFile);
	}

	const WCHAR* section = args[0].c_str();
	const WCHAR* key = args[1].c_str();
	const UString& strValue = args[2];

	bool formula = false;
	bool write = false;

	if (skin)
	{
		double value;
		formula = skin->GetParser().ParseFormula(strValue, &value);
		if (formula)
		{
			WCHAR buffer[256];
			int len = _snwprintf_s(buffer, _TRUNCATE, USTR("%.5f"), value);
			Measure::RemoveTrailingZero(buffer, len);

			write = IniFile::WriteKey(strIniFile, section, key, buffer);
		}
	}

	if (!formula)
	{
		size_t pos = strValue.find_first_of(USTR("\r\n"));
		if (pos != UString::npos)
		{
			UString escapedValue = strValue;
			do
			{
				size_t length = (escapedValue[pos] == USTR('\r') && pos + 1 < escapedValue.size() && escapedValue[pos + 1] == USTR('\n')) ? 2 : 1;
				escapedValue.replace(pos, length, USTR("#CRLF#"));
				pos = escapedValue.find_first_of(USTR("\r\n"), pos + 6);
			} while (pos != UString::npos);

			write = IniFile::WriteKey(strIniFile, section, key, escapedValue);
		}
		else
		{
			write = IniFile::WriteKey(strIniFile, section, key, strValue);
		}
	}

	if (!write)
	{
		LogErrorF(skin, USTR("!WriteKeyValue: Failed to write to: %s"), iniFile);
	}
}

void DoLogBang(const BangInfo& bangInfo, std::vector<UString>& args, Skin* skin)
{
	if (!args.empty())
	{
		Logger::Level level = Logger::Level::Notice;
		if (args.size() > 1)
		{
			const WCHAR* type = args[1].c_str();
			if (_wcsicmp(type, USTR("ERROR")) == 0)
			{
				level = Logger::Level::Error;
			}
			else if (_wcsicmp(type, USTR("WARNING")) == 0)
			{
				level = Logger::Level::Warning;
			}
			else if (_wcsicmp(type, USTR("DEBUG")) == 0)
			{
				level = Logger::Level::Debug;
			}
			else if (_wcsicmp(type, USTR("NOTICE")) != 0)
			{
				LogErrorF(skin, USTR("!Log: Invalid type"));
				return;
			}
		}

		UString source;
		if (skin)
		{
			source = skin->GetSkinPath();
		}

		GetLogger().Log(level, source.c_str(), args[0].c_str());
	}
}

void DoRefreshApp(const BangInfo& bangInfo, std::vector<UString>& args, Skin* skin)
{
	// Refresh needs to be delayed since it crashes if done during Update().
	PostMessage(GetRainmeter().GetWindow(), WM_RAINMETER_DELAYED_REFRESH_ALL, 0, 0);
}

void DoQuitBang(const BangInfo& bangInfo, std::vector<UString>& args, Skin* skin)
{
	// Quit needs to be delayed since it crashes if done during Update().
	PostMessage(GetRainmeter().GetTrayIcon()->GetWindow(), WM_COMMAND, MAKEWPARAM(IDM_QUIT, 0), 0);
}

void DoRestartBang(const BangInfo& bangInfo, std::vector<UString>& args, Skin* skin)
{
	// Restart needs to be delayed since it crashes if done during Update().
	PostMessage(GetRainmeter().GetTrayIcon()->GetWindow(), WM_COMMAND, MAKEWPARAM(IDM_RESTART, 0), 0);
}

void DoEditSkinBang(const BangInfo& bangInfo, std::vector<UString>& args, Skin* skin)
{
	const size_t argSize = args.size();
	if (argSize > 1)
	{
		const SkinRegistry::Indexes indexes = GetRainmeter().GetSkinRegistry().FindIndexes(args[0], args[1]);
		if (indexes.IsValid())
		{
			GetRainmeter().EditSkinFile(args[0], args[1]);
		}
		else
		{
			LogErrorF(skin, USTR("!%s: Invalid parameters"), bangInfo.name);
		}
	}
	else if (argSize == 1)
	{
		UString& config = args[0];
		Skin* other = GetRainmeter().GetSkin(config);
		if (other)
		{
			GetRainmeter().EditSkinFile(other->GetFolderPath(), other->GetFileName());
		}
		else if (DoesConfigExist(config))
		{
			LogWarningF(skin, USTR("!%s: \"%s\" is not active"), bangInfo.name, config.c_str());
		}
		else
		{
			LogErrorF(skin, USTR("!%s: \"%s\" does not exist"), bangInfo.name, config.c_str());
		}
	}
	else if (argSize == 0 && skin)
	{
		GetRainmeter().EditSkinFile(skin->GetFolderPath(), skin->GetFileName());
	}
	else
	{
		LogErrorF(skin, USTR("!%s: Invalid parameters"), bangInfo.name);
	}
}

void DoSetWindowPositionBang(const BangInfo& bangInfo, std::vector<UString>& args, Skin* skin)
{
	// Two variations:
	//  #1: !SetWindowPosition WindowX WindowY (config)
	//  #2: !SetWindowPosition WindowX WindowY AnchorX AnchorY (config)

	Skin* other = nullptr;

	size_t argCount = args.size();
	if (argCount == 5 || argCount == 3)
	{
		UString& folderPath = args[argCount - 1];
		other = GetRainmeter().GetSkin(folderPath);
		if (!other)
		{
			LogErrorF(skin, USTR("!SetWindowPosition: Skin \"%s\" not found"), folderPath.c_str());
			return;
		}

		args.pop_back();  // Remove "config"
		--argCount;
	}

	if (argCount == 4 || argCount == 2)
	{
		if (other)
		{
			other->DoBang(Bang::SetWindowPosition, args);
			return;
		}
		else if (skin)
		{
			skin->DoBang(Bang::SetWindowPosition, args);
			return;
		}
	}

	LogErrorF(skin, USTR("!SetWindowPosition: Invalid parameters"));
}

void DoLsBoxHookBang(const BangInfo& bangInfo, std::vector<UString>& args, Skin* skin)
{
	// Deprecated.
}

const BangInfo g_Bangs[] =
{
	{ Bang::Refresh, USTR("Refresh"), 0, DoBang },
	{ Bang::Redraw, USTR("Redraw"), 0, DoBang },
	{ Bang::Update, USTR("Update"), 0, DoBang },
	{ Bang::SetUpdate, USTR("SetUpdate"), 1, DoBang },
	{ Bang::ForceEnableVisibleMode, USTR("ForceEnableVisibleMode"), 0, DoBang },
	{ Bang::Hide, USTR("Hide"), 0, DoBang },
	{ Bang::Show, USTR("Show"), 0, DoBang },
	{ Bang::Toggle, USTR("Toggle"), 0, DoBang },
	{ Bang::HideFade, USTR("HideFade"), 0, DoBang },
	{ Bang::ShowFade, USTR("ShowFade"), 0, DoBang },
	{ Bang::ToggleFade, USTR("ToggleFade"), 0, DoBang },
	{ Bang::FadeDuration, USTR("FadeDuration"), 1, DoBang },
	{ Bang::HideMeter, USTR("HideMeter"), 1, DoBang },
	{ Bang::ShowMeter, USTR("ShowMeter"), 1, DoBang },
	{ Bang::ToggleMeter, USTR("ToggleMeter"), 1, DoBang },
	{ Bang::MoveMeter, USTR("MoveMeter"), 3, DoBang },
	{ Bang::UpdateMeter, USTR("UpdateMeter"), 1, DoBang },
	{ Bang::DisableMouseAction, USTR("DisableMouseAction"), 2, DoBang },
	{ Bang::ClearMouseAction, USTR("ClearMouseAction"), 2, DoBang },
	{ Bang::EnableMouseAction, USTR("EnableMouseAction"), 2, DoBang },
	{ Bang::ToggleMouseAction, USTR("ToggleMouseAction"), 2, DoBang },
	{ Bang::DisableMeasure, USTR("DisableMeasure"), 1, DoBang },
	{ Bang::EnableMeasure, USTR("EnableMeasure"), 1, DoBang },
	{ Bang::ToggleMeasure, USTR("ToggleMeasure"), 1, DoBang },
	{ Bang::PauseMeasure, USTR("PauseMeasure"), 1, DoBang },
	{ Bang::UnpauseMeasure, USTR("UnpauseMeasure"), 1, DoBang },
	{ Bang::TogglePauseMeasure, USTR("TogglePauseMeasure"), 1, DoBang },
	{ Bang::UpdateMeasure, USTR("UpdateMeasure"), 1, DoBang },
	{ Bang::CommandMeasure, USTR("CommandMeasure"), 2, DoBang },
	{ Bang::PluginBang, USTR("PluginBang"), 1, DoBang },
	{ Bang::ShowBlur, USTR("ShowBlur"), 0, DoBang },
	{ Bang::HideBlur, USTR("HideBlur"), 0, DoBang },
	{ Bang::ToggleBlur, USTR("ToggleBlur"), 0, DoBang },
	{ Bang::AddBlur, USTR("AddBlur"), 1, DoBang },
	{ Bang::RemoveBlur, USTR("RemoveBlur"), 1, DoBang },
	{ Bang::Move, USTR("Move"), 2, DoBang },
	{ Bang::SetAnchor, USTR("SetAnchor"), 2, DoBang },
	{ Bang::SetZoomFactor, USTR("SetZoomFactor"), 1, DoBang },
	{ Bang::ZPos, USTR("ZPos"), 1, DoBang },
	{ Bang::ZPos, USTR("ChangeZPos"), 1, DoBang },  // For backwards compatibility.
	{ Bang::ClickThrough, USTR("ClickThrough"), 1, DoBang },
	{ Bang::Draggable, USTR("Draggable"), 1, DoBang },
	{ Bang::SnapEdges, USTR("SnapEdges"), 1, DoBang },
	{ Bang::KeepOnScreen, USTR("KeepOnScreen"), 1, DoBang },
	{ Bang::AutoSelectScreen, USTR("AutoSelectScreen"), 1, DoBang },
	{ Bang::SetTransparency, USTR("SetTransparency"), 1, DoBang },
	{ Bang::SetVariable, USTR("SetVariable"), 2, DoBang },
	{ Bang::SetOption, USTR("SetOption"), 3, DoBang },
	{ Bang::SetOptionGroup, USTR("SetOptionGroup"), 3, DoBang },
	{ Bang::HideMeterGroup, USTR("HideMeterGroup"), 1, DoBang },
	{ Bang::ShowMeterGroup, USTR("ShowMeterGroup"), 1, DoBang },
	{ Bang::ToggleMeterGroup, USTR("ToggleMeterGroup"), 1, DoBang },
	{ Bang::UpdateMeterGroup, USTR("UpdateMeterGroup"), 1, DoBang },
	{ Bang::DisableMouseActionGroup, USTR("DisableMouseActionGroup"), 2, DoBang },
	{ Bang::ClearMouseActionGroup, USTR("ClearMouseActionGroup"), 2, DoBang },
	{ Bang::EnableMouseActionGroup, USTR("EnableMouseActionGroup"), 2, DoBang },
	{ Bang::ToggleMouseActionGroup, USTR("ToggleMouseActionGroup"), 2, DoBang },
	{ Bang::DisableMeasureGroup, USTR("DisableMeasureGroup"), 1, DoBang },
	{ Bang::EnableMeasureGroup, USTR("EnableMeasureGroup"), 1, DoBang },
	{ Bang::ToggleMeasureGroup, USTR("ToggleMeasureGroup"), 1, DoBang },
	{ Bang::PauseMeasureGroup, USTR("PauseMeasureGroup"), 1, DoBang },
	{ Bang::UnpauseMeasureGroup, USTR("UnpauseMeasureGroup"), 1, DoBang },
	{ Bang::TogglePauseMeasureGroup, USTR("TogglePauseMeasureGroup"), 1, DoBang },
	{ Bang::UpdateMeasureGroup, USTR("UpdateMeasureGroup"), 1, DoBang },
	{ Bang::CommandMeasureGroup, USTR("CommandMeasureGroup"), 2, DoBang },
	{ Bang::SkinCustomMenu, USTR("SkinCustomMenu"), 0, DoBang },

	// Group bangs.
	{ Bang::Refresh, USTR("RefreshGroup"), 0, DoGroupBang },
	{ Bang::Update, USTR("UpdateGroup"), 0, DoGroupBang },
	{ Bang::Redraw, USTR("RedrawGroup"), 0, DoGroupBang },
	{ Bang::Hide, USTR("HideGroup"), 0, DoGroupBang },
	{ Bang::Show, USTR("ShowGroup"), 0, DoGroupBang },
	{ Bang::Toggle, USTR("ToggleGroup"), 0, DoGroupBang },
	{ Bang::HideFade, USTR("HideFadeGroup"), 0, DoGroupBang },
	{ Bang::ShowFade, USTR("ShowFadeGroup"), 0, DoGroupBang },
	{ Bang::ToggleFade, USTR("ToggleFadeGroup"), 0, DoGroupBang },
	{ Bang::ZPos, USTR("ZPosGroup"), 1, DoGroupBang },
	{ Bang::ClickThrough, USTR("ClickThroughGroup"), 1, DoGroupBang },
	{ Bang::Draggable, USTR("DraggableGroup"), 1, DoGroupBang },
	{ Bang::SnapEdges, USTR("SnapEdgesGroup"), 1, DoGroupBang },
	{ Bang::FadeDuration, USTR("FadeDurationGroup"), 1, DoGroupBang },
	{ Bang::KeepOnScreen, USTR("KeepOnScreenGroup"), 1, DoGroupBang },
	{ Bang::AutoSelectScreen, USTR("AutoSelectScreenGroup"), 1, DoGroupBang },
	{ Bang::SetTransparency, USTR("SetTransparencyGroup"), 1, DoGroupBang },
	{ Bang::SetVariable, USTR("SetVariableGroup"), 2, DoGroupBang },
	{ Bang::DisableMouseActionSkinGroup, USTR("DisableMouseActionSkinGroup"), 1, DoGroupBang },
	{ Bang::ClearMouseActionSkinGroup, USTR("ClearMouseActionSkinGroup"), 1, DoGroupBang },
	{ Bang::EnableMouseActionSkinGroup, USTR("EnableMouseActionSkinGroup"), 1, DoGroupBang },
	{ Bang::ToggleMouseActionSkinGroup, USTR("ToggleMouseActionSkinGroup"), 1, DoGroupBang },

	// Bangs handled using a custom handler function with its own argument checking.
	{ Bang::ActivateConfig, USTR("ActivateConfig"), 0, DoActivateSkinBang },
	{ Bang::DeactivateConfig, USTR("DeactivateConfig"), 0, DoDeactivateSkinBang },
	{ Bang::ToggleConfig, USTR("ToggleConfig"), 0, DoToggleSkinBang },
	{ Bang::DeactivateConfigGroup, USTR("DeactivateConfigGroup"), 0, DoDeactivateSkinGroupBang },
	{ Bang::WriteKeyValue, USTR("WriteKeyValue"), 0, DoWriteKeyValueBang },
	{ Bang::LoadLayout, USTR("LoadLayout"), 0, DoLoadLayoutBang },
	{ Bang::SetClip, USTR("SetClip"), 0, DoSetClipBang },
	{ Bang::SendKey, USTR("SendKey"), 0, DoSendKeyBang },
	{ Bang::SetWallpaper, USTR("SetWallpaper"), 0, DoSetWallpaperBang },
	{ Bang::About, USTR("About"), 0, DoAboutBang },
	{ Bang::Debug, USTR("Debug"), 0, DoDebugBang },
	{ Bang::Manage, USTR("Manage"), 0, DoManageBang },
	{ Bang::SkinMenu, USTR("SkinMenu"), 0, DoSkinMenuBang },
	{ Bang::TrayMenu, USTR("TrayMenu"), 0, DoTrayMenuBang },
	{ Bang::ResetStats, USTR("ResetStats"), 0, DoResetStatsBang },
	{ Bang::Log, USTR("Log"), 0, DoLogBang },
	{ Bang::RefreshApp, USTR("RefreshApp"), 0, DoRefreshApp },
	{ Bang::Quit, USTR("Quit"), 0, DoQuitBang },
	{ Bang::Restart, USTR("Restart"), 0, DoRestartBang },
	{ Bang::EditSkin, USTR("EditSkin"), 0, DoEditSkinBang },
	{ Bang::LsBoxHook, USTR("LsBoxHook"), 0, DoLsBoxHookBang },
	{ Bang::SetWindowPosition, USTR("SetWindowPosition"), 0, DoSetWindowPositionBang },

	// The same bangs in the "Skin:" namespace.
	{ Bang::ActivateConfig, USTR("Skin:Load"), 0, DoActivateSkinBang },
	{ Bang::DeactivateConfig, USTR("Skin:Unload"), 0, DoDeactivateSkinBang },
	{ Bang::ToggleConfig, USTR("Skin:Toggle"), 0, DoToggleSkinBang },
	{ Bang::EditSkin, USTR("Skin:Edit"), 0, DoEditSkinBang }
};

UStringView BuildBangMapKey(UStringView name, WCHAR* buffer, size_t bufferCount)
{
	if (!StringUtil::ToUpperCase(name, buffer, bufferCount)) return {};
	return UStringView(buffer, name.length());
}

// Maps uppercased bang names to their entry in |g_Bangs|.
const StringMap<const BangInfo*>& GetBangMap()
{
	static const StringMap<const BangInfo*> s_Map = []()
	{
		StringMap<const BangInfo*> map;
		map.rehash(_countof(g_Bangs));

		for (const auto& bangInfo : g_Bangs)
		{
			WCHAR buffer[64];
			const auto key = BuildBangMapKey(bangInfo.name, buffer, _countof(buffer));
			map.emplace(UString(key), &bangInfo);
		}

		return map;
	} ();

	return s_Map;
}

StringMap<SectionBangInfo>& GetSectionBangMap()
{
	static StringMap<SectionBangInfo> s_Map;
	return s_Map;
}

void RegisterSectionBang(const SectionBangInfo& bangInfo)
{
	WCHAR buffer[64];
	const auto key = BuildBangMapKey(bangInfo.name, buffer, _countof(buffer));
	if (key.empty())
	{
		LogErrorF(USTR("Invalid bang name: !%s"), bangInfo.name);
		return;
	}

	// A built-in bang of the same name would be found first, leaving this one unreachable.
	if (GetBangMap().contains(key))
	{
		LogErrorF(USTR("Bang already exists: !%s"), bangInfo.name);
		return;
	}

	GetSectionBangMap().emplace(UString(key), bangInfo);
}

void DoSkinBang(UStringView originalBang, UStringView bang, std::vector<UString>& args, Skin* skin)
{
	if (bang.empty())
	{
		LogErrorF(skin, USTR("!%.*s: Bang name required"), (int)originalBang.length(), originalBang.data());
		return;
	}

	if (args.empty())
	{
		LogErrorF(skin, USTR("!%.*s: Incorrect number of arguments"), (int)originalBang.length(), originalBang.data());
		return;
	}

	const UString target = std::move(args[0]);
	args.erase(args.begin());

	UStringView group = target;
	if (ConsumeGroupSelector(group))
	{
		const auto skins = GetRainmeter().GetSkinsByLoadOrder(group);
		for (const auto& ip : skins)
		{
			// The handlers may modify the arguments, so hand each skin its own copy.
			std::vector<UString> skinArgs = args;
			GetRainmeter().ExecuteBang(bang, skinArgs, ip.second, BangTarget::Skin);
		}

		return;
	}

	Skin* other = GetRainmeter().GetSkin(target);
	if (!other)
	{
		if (DoesConfigExist(target))
		{
			LogWarningF(skin, USTR("!%.*s: Skin \"%s\" is not active"),
				(int)originalBang.length(), originalBang.data(), target.c_str());
		}
		else
		{
			LogErrorF(skin, USTR("!%.*s: Skin \"%s\" does not exist"),
				(int)originalBang.length(), originalBang.data(), target.c_str());
		}
		return;
	}

	GetRainmeter().ExecuteBang(bang, args, other, BangTarget::Skin);
}

}  // namespace

void CommandHandler::ExecuteBang(UStringView name, std::vector<UString>& args, Skin* skin, BangTarget target)
{
	WCHAR buffer[64];
	const auto key = BuildBangMapKey(name, buffer, _countof(buffer));

	const auto& bangMap = GetBangMap();
	const auto iter = bangMap.find(key);
	if (iter != bangMap.end())
	{
		const BangInfo& bangInfo = *iter->second;
		if (target == BangTarget::Skin && bangInfo.handlerFunc != DoBang)
		{
			LogErrorF(skin, USTR("!%s: Bang does not apply to a skin"), bangInfo.name);
			return;
		}

		bangInfo.handlerFunc(bangInfo, args, skin);
		return;
	}

	// A "Skin:" prefix aims the rest of the bang at the skin(s) named by the first argument.
	// Bangs registered in the namespace are found above, so they take precedence.
	auto skinBang = name;
	if (target == BangTarget::Default && StringUtil::ConsumePrefixIgnoreCase(skinBang, USTR("Skin:")))
	{
		DoSkinBang(name, skinBang, args, skin);
		return;
	}

	const auto& sectionBangMap = GetSectionBangMap();
	const auto sectionIter = sectionBangMap.find(key);
	if (sectionIter != sectionBangMap.end())
	{
		DoSectionBang(sectionIter->second, args, skin);
		return;
	}

	LogErrorF(skin, USTR("Invalid bang: !%.*s"), (int)name.length(), name.data());
}

const ConfigParser& CommandHandler::GetBangParser(Skin* skin)
{
	return skin->GetParser();
}

void CommandHandler::ReportInvalidBangArgument(Section* section, size_t index, const UString& argument)
{
	LogErrorF(section, USTR("Invalid numeric bang argument %zu: %s"), index + 1, argument.c_str());
}

void CommandHandler::ReportInvalidBangArgument(Skin* skin, size_t index, const UString& argument)
{
	LogErrorF(skin, USTR("Invalid numeric bang argument %zu: %s"), index + 1, argument.c_str());
}

std::optional<BangNumber> CommandHandler::ParseBangNumber(const ConfigParser& parser, UStringView argument, bool allowRelative)
{
	StringParser input(argument);
	input.ConsumeWhitespace();
	const bool negative = input.Consume(USTR('-'));
	const bool signedValue = negative || input.Consume(USTR('+'));
	if (signedValue && (input.Remaining().starts_with(USTR('+')) || input.Remaining().starts_with(USTR('-')))) return std::nullopt;

	const auto value = input.ConsumeRestDoubleOrFormula(parser.GetMathParser(), StringParser::SkipWhitespace);
	if (!value || !std::isfinite(*value)) return std::nullopt;

	return BangNumber{ negative ? -*value : *value, allowRelative && signedValue };
}

std::optional<BangInteger> CommandHandler::ParseBangInteger(const ConfigParser& parser, UStringView argument, bool allowRelative)
{
	const auto number = ParseBangNumber(parser, argument, allowRelative);
	if (!number) return std::nullopt;

	const double value = std::trunc(number->value);
	if (value < (double)(std::numeric_limits<int>::min)() || value > (double)(std::numeric_limits<int>::max)()) return std::nullopt;

	return BangInteger{ (int)value, number->relative };
}

std::optional<UINT> CommandHandler::ParseBangUInt(const ConfigParser& parser, UStringView argument)
{
	const auto number = ParseBangNumber(parser, argument);
	if (!number) return std::nullopt;

	const double value = std::trunc(number->value);
	if (value < 0.0 || value > (double)(std::numeric_limits<UINT>::max)()) return std::nullopt;

	return (UINT)value;
}

void CommandHandler::RegisterMeterBang(UINT typeId, const WCHAR* name, uint8_t argCount, MeterBangFunc handlerFunc)
{
	RegisterSectionBang({
		.name = name,
		.argCount = argCount,
		.type = SectionBangInfo::Type::Meter,
		.typeId = typeId,
		.meterFunc = handlerFunc
	});
}

void CommandHandler::RegisterMeasureBang(UINT typeId, const WCHAR* name, uint8_t argCount, MeasureBangFunc handlerFunc)
{
	RegisterSectionBang({
		.name = name,
		.argCount = argCount,
		.type = SectionBangInfo::Type::Measure,
		.typeId = typeId,
		.measureFunc = handlerFunc
	});
}

void CommandHandler::RegisterSkinBang(const WCHAR* name, uint8_t argCount, SkinBangFunc handlerFunc)
{
	RegisterSectionBang({
		.name = name,
		.argCount = argCount,
		.type = SectionBangInfo::Type::Skin,
		.skinFunc = handlerFunc
	});
}
