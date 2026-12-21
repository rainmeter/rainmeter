// Copyright (c) Rainmeter Team. Source code licensed under GNU GPL v2 (see LICENSE file).

#pragma once

#include "../Common/String.h"
#include "Measure.h"
#include "Net.h"

struct ProxySetting
{
	UString agent;
	UString server;
	HINTERNET handle;

	ProxySetting() : handle() {}
};

class MeasureWebParser : public Measure
{
public:
	MeasureWebParser(Skin* skin, const WCHAR* name);
	virtual ~MeasureWebParser();

	MeasureWebParser(const MeasureWebParser& other) = delete;
	MeasureWebParser& operator=(MeasureWebParser other) = delete;

	UINT GetTypeID() override { return TypeID<MeasureWebParser>(); }

	std::optional<UStringView> GetStringValue() override;

	void AdvanceUpdateCounter(UINT count) override;

protected:
	void ReadOptions(ConfigParser::OptionReader& reader) override;
	void UpdateValue() override;
	void Command(const UString& command) override;

private:
	void RequestRefetch();
	void ClearResults();

	enum class ParseType : BYTE
	{
		RegExp,
		JsonPointer
	};

	void HandleFetchResult(BYTE* data, DWORD dataSize, DWORD errorCode);

	void StartDownloadTask();
	void HandleDownloadResult(const UString&, HRESULT result);

	void ParseData(const BYTE* rawData, DWORD rawSize, bool utf16Data = false);
	bool ParseRegExp(UStringView data);
	bool ParseJsonPointer(UStringView data);

	struct ReferenceMatch
	{
		MeasureWebParser* measure;
		size_t position;
		size_t length;
	};

	ReferenceMatch FindMeasureUrlReference(Measure* measure) const;

	LocaleUtil::NumberFormat m_NumberFormat;
	UString m_Url;
	UString m_Expression;
	UString m_ResultString;
	UString m_ErrorString;
	UString m_FinishAction;
	UString m_OnRegExpErrAction;
	UString m_OnConnectErrAction;
	UString m_OnDownloadErrAction;
	UString m_DownloadFolder;
	UString m_DownloadFile;
	UString m_DownloadedFile;
	UString m_DebugFileLocation;
	UString m_Headers;
	std::unique_ptr<ProxySetting> m_Proxy;
	ParseType m_ParseType;
	int m_Codepage;
	int m_StringIndex;
	int m_StringIndex2;
	int m_DecodeCharacterReference;
	bool m_DecodeCodePoints;
	int m_Debug;
	UINT m_UpdateRate;
	UINT m_UpdateRateCounter;
	bool m_Download;
	bool m_ForceReload;
	bool m_LogSubstringErrors;
	DWORD m_InternetOpenUrlFlags;
	Net::FetchTask* m_FetchTask;
	Net::DownloadTask* m_DownloadTask;
};
