// Copyright (c) Rainmeter Team. Source code licensed under GNU GPL v2 (see LICENSE file).

#pragma once

// TagLib
#include "../../Common/String.h"
#include "fileref.h"
#include "apefile.h"
#include "apetag.h"
#include "asffile.h"
#include "attachedpictureframe.h"
#include "commentsframe.h"
#include "flacfile.h"
#include "id3v1genres.h"
#include "id3v2tag.h"
#include "mpcfile.h"
#include "mpegfile.h"
#include "mp4file.h"
#include "tag.h"
#include "taglib.h"
#include "textidentificationframe.h"
#include "tstring.h"
#include "vorbisfile.h"

class CCover
{
public:
	static std::optional<UString> GetLocal(UStringView filename, UStringView folder);
	static bool GetEmbedded(const TagLib::FileRef& fr, const UString& target);
	static UString GetFileFolder(const UString& file);
};
