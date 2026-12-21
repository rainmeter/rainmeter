// Copyright (c) Rainmeter Team. Source code licensed under GNU GPL v2 (see LICENSE file).

#pragma once

#include <windows.h>
#include "../Common/String.h"
#include <vector>

class Language
{
public:
	static Language& GetInstance();

	struct Info
	{
		UString englishName;
		UString nativeName;
		LCID lcid;
	};

	Language(const Language&) = delete;
	Language& operator=(const Language&) = delete;

	bool Load(const UString& directory, const UString& language);
	bool LoadFromSettings(const UString& directory, const UString& iniFile);
	bool IsLoaded() const { return m_Data != nullptr; }

	LCID GetLCID() const { return m_LCID; }

	const WCHAR* GetString(UINT id) const;
	unsigned short GetButtonWidth() const { return m_ButtonWidth; }
	unsigned short GetLabelWidth() const { return m_LabelWidth; }
	bool IsRTL() const { return m_IsRTL; }

	static std::vector<Info> GetAvailable(const UString& directory);

private:
	Language();
	~Language();

	void Unload();

	LCID m_LCID;
	HANDLE m_FileMapping;
	const BYTE* m_Data;
	ankerl::unordered_dense::map<UINT, const WCHAR*> m_Strings;
	unsigned short m_ButtonWidth;
	unsigned short m_LabelWidth;
	bool m_IsRTL;
};

inline Language& GetLanguage() { return Language::GetInstance(); }
