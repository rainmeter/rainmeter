// Copyright (c) Rainmeter Team. Source code licensed under GNU GPL v2 (see LICENSE file).

#pragma once

#include <Windows.h>
#include "../Common/String.h"
#include <vector>
#include <memory>
#include <cstdint>
#include "../Common/CriticalSection.h"
#include "ankerl/unordered_dense.h"

class DirectoryWatcher;

// Reprsents a hierarchy of skin folders (reprsented by the Folder struct) and the names of their
// respective files.
class SkinRegistry
{
public:
	SkinRegistry();
	~SkinRegistry();
	SkinRegistry(const SkinRegistry& other) = delete;
	SkinRegistry& operator=(SkinRegistry other) = delete;

	struct File
	{
		UString filename;
		bool isFavorite;

		File() : isFavorite(false) {}
		~File() {}

		File(UString name) : filename(name), isFavorite(false) {}

		const bool operator==(const File& rhs) const
		{
			return (rhs.filename == filename) && (rhs.isFavorite == isFavorite);
		}
	};

	struct Folder
	{
		UString name;
		std::vector<SkinRegistry::File> files;
		UINT baseID;

		int16_t active;
		int16_t level;

		bool hasFavorite;

		Folder() : baseID(0), active(0), level(0), hasFavorite(false) {}
		~Folder() {}

		Folder(Folder&& r) noexcept :
			name(std::move(r.name)),
			files(std::move(r.files)),
			baseID(r.baseID),
			active(r.active),
			level(r.level),
			hasFavorite(r.hasFavorite)
		{
		}

		Folder& operator=(Folder&& r) noexcept
		{
			name = std::move(r.name);
			files = std::move(r.files);
			baseID = r.baseID;
			active = r.active;
			level = r.level;
			hasFavorite = r.hasFavorite;
			return *this;
		}
	};

	struct Indexes
	{
		int folder;
		int file;

		Indexes(int folderIndex = 0, int fileIndex = 0) : folder(folderIndex), file(fileIndex) {}

		bool IsValid() const { return folder != -1; }

		static Indexes Invalid() { return Indexes(-1, 0); }
	};

	int FindFolderIndex(UString folderPath) const;
	Folder* FindFolder(const UString& folderPath);

	Indexes FindIndexes(const UString& folderPath, const UString& file);
	Indexes FindIndexesForID(UINT id);

	UString GetFolderPath(int folderIndex) const;

	Folder& GetFolder(int index) { return m_Folders[index]; }
	int GetFolderCount() const { return (int)m_Folders.size(); }
	bool IsEmpty() const { return m_Folders.empty(); }

	void Populate(const UString& path, std::vector<UString>& favorites);
	void PopulateChanged(const UString& path, std::vector<UString>& favorites);

	bool HasChanges(UString folderPath = USTR(""));
	void StartWatching(const UString& path);

	std::vector<UString> UpdateFavorite(const UString& config, const UString& filename, bool favorite);

private:
	int PopulateRecursive(const UString& path, std::vector<UString>& favorites, UString base, int index, UINT level);
	void UpdateBaseIDs();
	void HandleDirectoryChange(const WCHAR* path, DWORD action, DWORD attributes);

	std::vector<UString> ValidateFavorites();

	// Contains a sequential list of Folders. The folders are arranged as follows:
	//   A         (index: 0, level: 1)
	//     B       (index: 1, level: 2)
	//       C     (index: 2, level: 3)
	//     D       (index: 3, level: 2)
	std::vector<Folder> m_Folders;

	CriticalSection m_ChangesLock;
	ankerl::unordered_dense::set<UString> m_ChangedRootFolders;
	std::unique_ptr<DirectoryWatcher> m_ChangeWatcher;
};
