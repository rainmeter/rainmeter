// Copyright (c) Rainmeter Team. Source code licensed under GNU GPL v2 (see LICENSE file).

#pragma once

#include <cstdint>
#include "String.h"

class Platform
{
public:
	static Platform& GetInstance();

	bool Is64Bit() { return m_Is64Bit; }
	bool IsEmulatedOnArm64() { return m_IsEmulatedOnArm64; }

	UString GetName() { return m_Name; }
	UString GetFriendlyName() { return m_FriendlyName; }
	UString GetReleaseID() { return m_DisplayVersion; }  // Can be empty
	UString GetRawVersion() { return m_RawVersion; }  // ex. 10.0.10240
	uint32_t GetBuildNumber();
	UString GetProductName() { return m_ProductName; }
	UString GetUserLanguage() { return m_UserLanguage; }

private:
	Platform();
	~Platform();

	Platform(const Platform& other) = delete;
	Platform& operator=(Platform other) = delete;

	void Initialize();

	bool m_Is64Bit;
	bool m_IsEmulatedOnArm64;

	UString m_Name;
	UString m_FriendlyName;
	UString m_DisplayVersion;
	UString m_RawVersion;
	UString m_ProductName;
	UString m_UserLanguage;
};

// Convenience function.
inline Platform& GetPlatform() { return Platform::GetInstance(); }
