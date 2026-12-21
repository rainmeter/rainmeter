// Copyright (c) Rainmeter Team. Source code licensed under GNU GPL v2 (see LICENSE file).

#ifndef __LUASCRIPT_H__
#define __LUASCRIPT_H__

#include "../Common/String.h"
#include "LuaHelper.h"

class MathParser;

struct LuaResult
{
	static LuaResult Success() { return {}; }

	static LuaResult Fail(UString error)
	{
		LuaResult result;
		result.error = std::make_unique<UString>(std::move(error));
		return std::move(result);
	}

	const bool DidSucceed() { return !error; }
	const bool DidFail() { return !!error; }
	const wchar_t* GetError() { return error ? error->c_str() : USTR(""); }

private:
	std::unique_ptr<UString> error;
};

class LuaScript
{
public:
	LuaScript(const MathParser& mathParser);
	~LuaScript();

	bool Initialize(const UString& scriptFile);
	void Uninitialize();
	bool IsInitialized() { return m_State != nullptr; }

	const UString& GetFile() { return m_File; }
	int GetRef() { return m_Ref; }
	bool IsUnicode() const { return m_Unicode; }

	LuaStateScope GetState() { return LuaStateScope(m_State, m_Unicode, m_Ref); }

	bool IsFunction(const char* funcName);
	LuaResult RunFunction(const char* funcName);
	LuaResult RunFunctionWithReturn(const char* funcName, int& valueType, double& numValue, UString& strValue);
	LuaResult RunString(const UString& str);
	bool RunCustomFunction(UStringView funcName, const std::vector<UStringView>& args, UString& strValue);
	bool GetLuaVariable(UStringView varName, UString& strValue);

protected:
	static void RegisterGlobal(lua_State* L);
	static void RegisterMeasure(lua_State* L);
	static void RegisterMeter(lua_State* L);
	static void RegisterSkin(lua_State* L);

	UString m_File;
	bool m_Unicode;
	int m_Ref;
	lua_State* m_State;
	const MathParser& m_MathParser;
};

#endif
