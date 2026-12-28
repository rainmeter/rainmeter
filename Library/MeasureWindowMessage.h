// Copyright (c) Rainmeter Team. Source code licensed under GNU GPL v2 (see LICENSE file).

#pragma once

#include "../Common/String.h"
#include "Measure.h"

class MeasureWindowMessage : public Measure
{
public:
	MeasureWindowMessage(Skin* skin, const WCHAR* name);
	virtual ~MeasureWindowMessage();

	MeasureWindowMessage(const MeasureWindowMessage& other) = delete;
	MeasureWindowMessage& operator=(MeasureWindowMessage other) = delete;

	virtual UINT GetTypeID() { return TypeID<MeasureWindowMessage>(); }

	virtual std::optional<UStringView> GetStringValue();

protected:
	void ReadOptions(ConfigParser::OptionReader& reader) override;
	virtual void UpdateValue();
	virtual void Command(const UString& command);

private:
	void Send(UINT message, UINT wParam, UINT lParam);
	HWND FindTargetWindow() const;

	UString m_WindowName;
	UString m_WindowClass;
	UString m_StringValue;
	WPARAM m_WParam;
	LPARAM m_LParam;
	UINT m_Message;
};
