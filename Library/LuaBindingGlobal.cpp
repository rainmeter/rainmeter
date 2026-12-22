// Copyright (c) Rainmeter Team. Source code licensed under GNU GPL v2 (see LICENSE file).

#include "StdAfx.h"
#include "LuaHelper.h"
#include "LuaScript.h"
#include "Logger.h"
#include "../Common/StringUtil.h"
#include "../Common/FileUtil.h"

static int Print(lua_State* L)
{
	// Modified version of luaB_print()
	std::string message;

	int n = lua_gettop(L);		// Number of arguments
	lua_getglobal(L, "tostring");

	for (int i = 1; i <= n; ++i)
	{
		lua_pushvalue(L, -1);	// Function to be called
		lua_pushvalue(L, i);	// Value to print
		lua_call(L, 1, 1);

		// Get result
		const char* s = lua_tostring(L, -1);
		if (s == nullptr)
		{
			return luaL_error(L, LUA_QL("tostring") " must return a string to " LUA_QL("print"));
		}

		if (i > 1)
		{
			// Debug dialog List View doesn't like tabs, just use 4 spaces instead
			message += "    ";
		}

		message += s;

		// Pop result
		lua_pop(L, 1);
	}

	LogDebug(LuaStateScope::GetCurrent()->IsUnicode() ?
		StringUtil::WidenUTF8(message).c_str() : StringUtil::Widen(message).c_str());

	return 0;
}

// Modified version of luaB_dofile()
static int Dofile(lua_State* L)
{
	const auto currentRef = LuaStateScope::GetCurrent()->GetRef();
	const char* fname = luaL_optstring(L, 1, NULL);
	std::wstring path = LuaStateScope::GetCurrent()->IsUnicode() ? StringUtil::WidenUTF8(fname) : StringUtil::Widen(fname);

	int n = lua_gettop(L);

	size_t fileSize = 0;
	auto fileData = FileUtil::ReadFullFile(path, &fileSize);
	if (!fileData)
	{
		LogErrorF(L"Script: Unable to open the file: %s", path.c_str());
		return 0;
	}

	// Treat the script as Unicode if it has a BOM.
	const auto encoding = FileUtil::GetEncoding(fileData.get(), fileSize);
	const bool unicode = encoding != FileUtil::Encoding::ANSI;

	std::wstring tmp = std::wstring(path, path.find_last_of(L'\\') + 1);
	std::string file = unicode ? StringUtil::NarrowUTF8(tmp) : StringUtil::Narrow(tmp);
	file.insert(0, "@");

	bool scriptLoaded = false;
	if (encoding == FileUtil::Encoding::UTF16LE)
	{
		const auto utf8Data = StringUtil::NarrowUTF8((WCHAR*)(fileData.get() + 2), (int)((fileSize - 2) / sizeof(WCHAR)));
		scriptLoaded = luaL_loadbuffer(L, utf8Data.c_str(), utf8Data.length(), file.c_str()) == 0;
	}
	else
	{
		// A UTF-8 script is already in the encoding Lua reads, but its BOM is not part of the chunk.
		const size_t offset = (encoding == FileUtil::Encoding::UTF8) ? 3 : 0;
		scriptLoaded = luaL_loadbuffer(L, (char*)fileData.get() + offset, fileSize - offset, file.c_str()) == 0;
	}

	if (scriptLoaded)
	{
		int result;
		{
			LuaStateScope script(L, unicode, currentRef);
			lua_rawgeti(L, LUA_GLOBALSINDEX, script.GetRef());
			lua_setfenv(L, -2);

			result = lua_pcall(L, 0, LUA_MULTRET, 0);
		}
		if (result != 0) return lua_error(L);
		return lua_gettop(L) - n;
	}
	else
	{
		LuaHelper::LogAndPopError();
	}

	return 0;
}

static int tolua_cast(lua_State* L)
{
	// Simply push first argument onto stack.
	lua_pushvalue(L, 1);
	return 1;
}

void LuaScript::RegisterGlobal(lua_State* L)
{
	lua_register(L, "print", Print);
	lua_register(L, "dofile", Dofile);

	// Register tolua.cast() for backwards compatibility.
	const luaL_Reg toluaFuncs[] =
	{
		{ "cast", tolua_cast },
		{ nullptr, nullptr }
	};

	luaL_register(L, "tolua", toluaFuncs);
}
