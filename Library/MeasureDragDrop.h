// Copyright (c) Rainmeter Team. Source code licensed under GNU GPL v2 (see LICENSE file).

#pragma once

#include "../Common/String.h"
#include "Measure.h"

class SkinDropTarget;

class MeasureDragDrop : public Measure
{
public:
	MeasureDragDrop(Skin* skin, const WCHAR* name);
	virtual ~MeasureDragDrop();

	MeasureDragDrop(const MeasureDragDrop& other) = delete;
	MeasureDragDrop& operator=(MeasureDragDrop other) = delete;

	virtual UINT GetTypeID() { return TypeID<MeasureDragDrop>(); }

	virtual std::optional<UStringView> GetStringValue();

	bool ContainsPoint(const POINTL& screenPoint) const;
	DWORD GetDropEffect() const;

	void HandleDragEnter(const std::vector<UString>& files, const POINTL& screenPoint);
	void HandleDragOver(const std::vector<UString>& files, const POINTL& screenPoint);
	void HandleDragLeave(const std::vector<UString>& files);
	void HandleDrop(const std::vector<UString>& files, const POINTL& screenPoint);

protected:
	void ReadOptions(ConfigParser::OptionReader& reader) override;
	virtual void UpdateValue();

private:
	enum class DropAction
	{
		None,
		Move,
		Copy,
		Delete,
		Shortcut,
		Path
	};

	bool ResolveBounds(RECT& bounds) const;
	bool ExecuteAction(const UString& action, const std::vector<UString>& files, const POINTL& screenPoint, bool isDrop);
	bool ExecuteSingleAction(const UString& action, const UString& file, const POINTL& screenPoint, int number, bool isDrop);
	bool PerformDropAction(const UString& file, const UString& destinationFile, bool isFolder);
	bool CopyDirectory(const UString& from, const UString& to);
	bool CreateShortcut(const UString& targetFile, const UString& shortcutFile);

	DropAction m_Action;
	UString m_Path;
	UString m_OnDropAction;
	UString m_OnEnterAction;
	UString m_OnOverAction;
	UString m_OnLeaveAction;

	UString m_BoundsMeter;
	std::array<UString, 4> m_BoundsFormulas;

	bool m_DropActive;
	bool m_ProcessAllFiles;
	bool m_OverrideExisting;
	bool m_Silent;
	bool m_UsingFixedBounds;

	Microsoft::WRL::ComPtr<SkinDropTarget> m_DropTarget;

	UString m_StringValue;
};
