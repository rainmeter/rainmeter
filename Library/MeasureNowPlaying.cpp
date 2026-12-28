// Copyright (c) Rainmeter Team. Source code licensed under GNU GPL v2 (see LICENSE file).

#include "StdAfx.h"
#include "../Common/WindowsTheme.h"
#include "MeasureNowPlaying.h"
#include "CommandHandler.h"
#include "Rainmeter.h"
#include "../Common/StringUtil.h"
#include "NowPlaying/PlayerAIMP.h"
#include "NowPlaying/PlayerCAD.h"
#include "NowPlaying/PlayerITunes.h"
#include "NowPlaying/PlayerSMTC.h"
#include "NowPlaying/PlayerWinamp.h"
#include "NowPlaying/PlayerWLM.h"
#include "NowPlaying/PlayerWMP.h"

#include <cmath>
#include <limits>

struct ParentMeasure
{
	ParentMeasure() :
		player(),
		owner(),
		measureCount(1),
		trackCount(0),
		disableLeadingZero(false)
	{}

	Player* player;
	MeasureNowPlaying* owner;
	UString trackChangeAction;
	UString playerPath;
	UINT measureCount;
	UINT trackCount;
	bool disableLeadingZero;
};

HINSTANCE g_Instance = nullptr;

MeasureNowPlaying::MeasureNowPlaying(Skin* skin, const WCHAR* name) : Measure(skin, name),
	m_Type(MEASURE_NONE),
	m_Parent()
{
	static const bool s_BangsRegistered = []()
	{
		REGISTER_MEASURE_BANG(MeasureNowPlaying, Play, USTR("NowPlaying:Play"));
		REGISTER_MEASURE_BANG(MeasureNowPlaying, Pause, USTR("NowPlaying:Pause"));
		REGISTER_MEASURE_BANG(MeasureNowPlaying, PlayPause, USTR("NowPlaying:TogglePlay"));
		REGISTER_MEASURE_BANG(MeasureNowPlaying, Stop, USTR("NowPlaying:Stop"));
		REGISTER_MEASURE_BANG(MeasureNowPlaying, Next, USTR("NowPlaying:Next"));
		REGISTER_MEASURE_BANG(MeasureNowPlaying, Previous, USTR("NowPlaying:Previous"));
		REGISTER_MEASURE_BANG(MeasureNowPlaying, OpenPlayer, USTR("NowPlaying:OpenPlayer"));
		REGISTER_MEASURE_BANG(MeasureNowPlaying, ClosePlayer, USTR("NowPlaying:ClosePlayer"));
		REGISTER_MEASURE_BANG(MeasureNowPlaying, TogglePlayer, USTR("NowPlaying:TogglePlayer"));
		REGISTER_MEASURE_BANG(MeasureNowPlaying, SetPosition, USTR("NowPlaying:SetPosition"));
		REGISTER_MEASURE_BANG(MeasureNowPlaying, SetRating, USTR("NowPlaying:SetRating"));
		REGISTER_MEASURE_BANG(MeasureNowPlaying, SetVolume, USTR("NowPlaying:SetVolume"));
		REGISTER_MEASURE_BANG(MeasureNowPlaying, SetShuffle, USTR("NowPlaying:SetShuffle"));
		REGISTER_MEASURE_BANG(MeasureNowPlaying, SetRepeat, USTR("NowPlaying:SetRepeat"));
		return true;
	} ();
}

MeasureNowPlaying::~MeasureNowPlaying()
{
	if (m_Parent)
	{
		Player* player = m_Parent->player;
		if (--m_Parent->measureCount == 0)
		{
			player->RemoveInstance();

			delete m_Parent;
			m_Parent = nullptr;
		}
	}
}

void MeasureNowPlaying::ReadOptions(ConfigParser::OptionReader& reader)
{
	Measure::ReadOptions(reader);

	// Data is stored in two structs: Measure and ParentMeasure. ParentMeasure is created for measures
	// with PlayerName=someplayer. Measure is created for all measures and points to ParentMeasure as
	// referenced in PlayerName=[section].

	// Read settings from the ini-file
	const UStringView playerName = reader.ReadString<"PlayerName">(USTR(""), { .sectionVariables = false });
	if (playerName.starts_with(USTR('[')))
	{
		if (m_Parent)
		{
			// Don't let a measure measure change its parent
		}
		else
		{
			// PlayerName starts with [ so use the ParentMeasure of the referenced section
			if (m_Skin && playerName.length() >= 3 && playerName.back() == USTR(']'))
			{
				const UStringView name = playerName.substr(1, playerName.length() - 2);
				Measure* measure = m_Skin->GetMeasure(name);
				if (measure && measure->GetTypeID() == TypeID<MeasureNowPlaying>())
				{
					auto* referenced = (MeasureNowPlaying*)measure;
					if (referenced->m_Parent && referenced->m_Parent->owner == referenced)
					{
						m_Parent = referenced->m_Parent;
						++m_Parent->measureCount;
					}
				}

				if (!m_Parent)
				{
					// The referenced section doesn't exist, or is not a player measure
					LogWarningF(this, USTR("Invalid PlayerName=%.*s"), (int)playerName.length(), playerName.data());
					return;
				}
			}
		}
	}
	else
	{
		// ParentMeasure is created when PlayerName is an actual player (and not a reference)
		Player* oldPlayer = nullptr;
		if (m_Parent)
		{
			if (m_Parent->owner != this)
			{
				// Don't let a measure-only measure become a parent measure
				return;
			}

			oldPlayer = m_Parent->player;
		}
		else
		{
			m_Parent = new ParentMeasure;
			m_Parent->owner = this;
		}

		if (StringUtil::EqualsIgnoreCase(playerName, USTR("AIMP")))
		{
			m_Parent->player = PlayerAIMP::Create();
		}
		else if (StringUtil::EqualsIgnoreCase(playerName, USTR("CAD")))
		{
			m_Parent->player = PlayerCAD::Create();
		}
		else if (StringUtil::EqualsIgnoreCase(playerName, USTR("foobar2000")))
		{
			HWND fooWindow = FindWindow(USTR("foo_rainmeter_class"), nullptr);
			if (fooWindow)
			{
				const WCHAR* error = USTR("Your foobar2000 plugin is out of date.\n\nDo you want to update the plugin now?");
				if (WindowsTheme::ShowMessageBox(nullptr, error, USTR("Rainmeter"), MB_YESNO | MB_ICONINFORMATION | MB_TOPMOST) == IDYES)
				{
					ShellExecute(nullptr, USTR("open"), USTR("http://github.com/poiru/foo-cad#readme"), nullptr, nullptr, SW_SHOWNORMAL);
				}
			}

			m_Parent->player = PlayerCAD::Create();
		}
		else if (StringUtil::EqualsIgnoreCase(playerName, USTR("iTunes")))
		{
			m_Parent->player = PlayerITunes::Create();
		}
		else if (StringUtil::EqualsIgnoreCase(playerName, USTR("MediaMonkey")))
		{
			m_Parent->player = PlayerWinamp::Create(WA_MEDIAMONKEY);
		}
		else if (StringUtil::EqualsIgnoreCase(playerName, USTR("Windows")) || StringUtil::EqualsIgnoreCase(playerName, USTR("Spotify")))
		{
			m_Parent->player = PlayerSMTC::Create();
		}
		else if (StringUtil::EqualsIgnoreCase(playerName, USTR("WinAmp")))
		{
			m_Parent->player = PlayerWinamp::Create(WA_WINAMP);
		}
		else if (StringUtil::EqualsIgnoreCase(playerName, USTR("WMP")))
		{
			m_Parent->player = PlayerWMP::Create();
		}
		else
		{
			// Default to WLM
			m_Parent->player = PlayerWLM::Create();

			if (!StringUtil::EqualsIgnoreCase(playerName, USTR("WLM")))
			{
				LogErrorF(this, USTR("Invalid PlayerName=%.*s"), (int)playerName.length(), playerName.data());
			}
		}

		m_Parent->player->AddInstance();
		reader.ReadString<"PlayerPath">(m_Parent->playerPath, USTR(""));
		reader.ReadActionString<"TrackChangeAction">(m_Parent->trackChangeAction);
		m_Parent->disableLeadingZero = reader.ReadBool<"DisableLeadingZero">(false);

		if (oldPlayer)
		{
			m_Parent->player->SetMeasures(oldPlayer->GetMeasures());

			// Remove instance here so that player doesn't have to reinitialize if PlayerName was
			// not changed.
			oldPlayer->RemoveInstance();
		}
	}

	static constexpr ConfigParser::EnumOption<MeasureType> s_PlayerTypes[] =
	{
		{ USTR("ARTIST"), MEASURE_ARTIST },
		{ USTR("TITLE"), MEASURE_TITLE },
		{ USTR("ALBUM"), MEASURE_ALBUM },
		{ USTR("COVER"), MEASURE_COVER },
		{ USTR("DURATION"), MEASURE_DURATION },
		{ USTR("POSITION"), MEASURE_POSITION },
		{ USTR("PROGRESS"), MEASURE_PROGRESS },
		{ USTR("RATING"), MEASURE_RATING },
		{ USTR("STATE"), MEASURE_STATE },
		{ USTR("STATUS"), MEASURE_STATUS },
		{ USTR("VOLUME"), MEASURE_VOLUME },
		{ USTR("SHUFFLE"), MEASURE_SHUFFLE },
		{ USTR("REPEAT"), MEASURE_REPEAT },
		{ USTR("LYRICS"), MEASURE_LYRICS },
		{ USTR("FILE"), MEASURE_FILE },
		{ USTR("NUMBER"), MEASURE_NUMBER },
		{ USTR("YEAR"), MEASURE_YEAR },
		{ USTR("GENRE"), MEASURE_GENRE },
	};
	m_Type = reader.ReadEnum<"PlayerType">(MEASURE_NONE, s_PlayerTypes);

	if (m_Type == MEASURE_PROGRESS || m_Type == MEASURE_VOLUME)
	{
		m_MaxValue = 100.0;
	}
	else if (m_Type == MEASURE_RATING)
	{
		m_MaxValue = 5.0;
	}

	m_Parent->player->AddMeasure(m_Type);
}

void MeasureNowPlaying::UpdateValue()
{
	m_Value = 0.0;
	if (!m_Parent)
	{
		return;
	}

	Player* player = m_Parent->player;

	// Only allow parent measure to update
	if (m_Parent->owner == this)
	{
		player->UpdateMeasure();

		// Execute TrackChangeAction= if necessary
		if (!m_Parent->trackChangeAction.empty() &&
			m_Parent->trackCount != player->GetTrackCount())
		{
			GetRainmeter().DelayedExecuteCommand(m_Parent->trackChangeAction.c_str(), GetSkin());
			m_Parent->trackCount = player->GetTrackCount();
		}
	}

	switch (m_Type)
	{
	case MEASURE_DURATION:
		m_Value = player->GetDuration();
		break;
	case MEASURE_POSITION:
		m_Value = player->GetPosition();
		break;
	case MEASURE_PROGRESS:
		if (player->GetDuration())
		{
			m_Value = ((double)player->GetPosition() * 100.0) / player->GetDuration();
		}
		break;
	case MEASURE_RATING:
		m_Value = player->GetRating();
		break;
	case MEASURE_VOLUME:
		m_Value = player->GetVolume();
		break;
	case MEASURE_STATE:
		m_Value = player->GetState();
		break;
	case MEASURE_STATUS:
		m_Value = player->IsInitialized();
		break;
	case MEASURE_SHUFFLE:
		m_Value = player->GetShuffle();
		break;
	case MEASURE_REPEAT:
		m_Value = player->GetRepeat();
		break;
	case MEASURE_NUMBER:
		m_Value = player->GetNumber();
		break;
	case MEASURE_YEAR:
		m_Value = player->GetYear();
		break;
	}
}

std::optional<UStringView> MeasureNowPlaying::GetStringValue()
{
	if (!m_Parent) return std::nullopt;

	const Player* player = m_Parent->player;
	static WCHAR buffer[32];
	const WCHAR* str = nullptr;
	switch (m_Type)
	{
	case MEASURE_ARTIST:
		str = player->GetArtist();
		break;

	case MEASURE_TITLE:
		str = player->GetTitle();
		break;

	case MEASURE_ALBUM:
		str = player->GetAlbum();
		break;

	case MEASURE_LYRICS:
		str = player->GetLyrics();
		break;

	case MEASURE_COVER:
		str = player->GetCoverPath();
		break;

	case MEASURE_FILE:
		str = player->GetFilePath();
		break;

	case MEASURE_DURATION:
		SecondsToTime(player->GetDuration(), m_Parent->disableLeadingZero, buffer);
		str = buffer;
		break;

	case MEASURE_POSITION:
		SecondsToTime(player->GetPosition(), m_Parent->disableLeadingZero, buffer);
		str = buffer;
		break;

	case MEASURE_GENRE:
		str = player->GetGenre();
		break;
	}

	if (str) return CheckSubstitute(str);
	return std::nullopt;
}

Player* MeasureNowPlaying::GetInitializedPlayer() const
{
	if (!m_Parent) return nullptr;

	Player* player = m_Parent->player;
	return player->IsInitialized() ? player : nullptr;
}

void MeasureNowPlaying::Play()
{
	Player* player = GetInitializedPlayer();
	if (player) player->Play();
}

void MeasureNowPlaying::Pause()
{
	Player* player = GetInitializedPlayer();
	if (player) player->Pause();
}

void MeasureNowPlaying::PlayPause()
{
	Player* player = GetInitializedPlayer();
	if (player) (player->GetState() != STATE_PLAYING) ? player->Play() : player->Pause();
}

void MeasureNowPlaying::Stop()
{
	Player* player = GetInitializedPlayer();
	if (player) player->Stop();
}

void MeasureNowPlaying::Next()
{
	Player* player = GetInitializedPlayer();
	if (player) player->Next();
}

void MeasureNowPlaying::Previous()
{
	Player* player = GetInitializedPlayer();
	if (player) player->Previous();
}

void MeasureNowPlaying::OpenPlayer()
{
	if (m_Parent) m_Parent->player->OpenPlayer(m_Parent->playerPath);
}

void MeasureNowPlaying::ClosePlayer()
{
	Player* player = GetInitializedPlayer();
	if (player) player->ClosePlayer();
}

void MeasureNowPlaying::TogglePlayer()
{
	GetInitializedPlayer() ? ClosePlayer() : OpenPlayer();
}

void MeasureNowPlaying::SetPosition(BangNumber arg)
{
	Player* player = GetInitializedPlayer();
	if (!player) return;

	if (!std::isfinite(arg.value)) return;
	double position = std::trunc(arg.value * (double)player->GetDuration() / 100);
	if (arg.relative)
	{
		position += player->GetPosition();
	}

	player->SetPosition((int)std::clamp(position, (double)(std::numeric_limits<int>::min)(), (double)(std::numeric_limits<int>::max)()));
}

void MeasureNowPlaying::SetRating(int rating)
{
	Player* player = GetInitializedPlayer();
	if (!player) return;

	if (rating >= 0 && rating <= 5)
	{
		player->SetRating(rating);
	}
}

void MeasureNowPlaying::SetVolume(BangInteger arg)
{
	Player* player = GetInitializedPlayer();
	if (!player) return;

	long long volume = arg.value;
	if (arg.relative)
	{
		volume += player->GetVolume();
	}

	player->SetVolume((int)std::clamp(volume, (long long)0, (long long)100));
}

void MeasureNowPlaying::SetShuffle(int state)
{
	Player* player = GetInitializedPlayer();
	if (!player) return;

	if (state == -1)
	{
		player->SetShuffle(!player->GetShuffle());
	}
	else if (state == 0 || state == 1)
	{
		player->SetShuffle(state != 0);
	}
}

void MeasureNowPlaying::SetRepeat(int state)
{
	Player* player = GetInitializedPlayer();
	if (!player) return;

	if (state == -1)
	{
		player->SetRepeat(!player->GetRepeat());
	}
	else if (state == 0 || state == 1)
	{
		player->SetRepeat(state != 0);
	}
}

void MeasureNowPlaying::Command(const UString& command)
{
	const WCHAR* args = command.c_str();

	if (_wcsicmp(args, USTR("Pause")) == 0)
	{
		Pause();
	}
	else if (_wcsicmp(args, USTR("Play")) == 0)
	{
		Play();
	}
	else if (_wcsicmp(args, USTR("PlayPause")) == 0)
	{
		PlayPause();
	}
	else if (_wcsicmp(args, USTR("Next")) == 0)
	{
		Next();
	}
	else if (_wcsicmp(args, USTR("Previous")) == 0)
	{
		Previous();
	}
	else if (_wcsicmp(args, USTR("Stop")) == 0)
	{
		Stop();
	}
	else if (_wcsicmp(args, USTR("OpenPlayer")) == 0)
	{
		OpenPlayer();
	}
	else if (_wcsicmp(args, USTR("ClosePlayer")) == 0)
	{
		ClosePlayer();
	}
	else if (_wcsicmp(args, USTR("TogglePlayer")) == 0)
	{
		TogglePlayer();
	}
	else
	{
		LPCWSTR arg = wcschr(args, USTR(' '));

		if (arg)
		{
			++arg;	// Skip the space

			if (_wcsnicmp(args, USTR("SetPosition"), 11) == 0)
			{
				SetPosition(BangNumber{ _wtof(arg), arg[0] == USTR('+') || arg[0] == USTR('-') });
			}
			else if (_wcsnicmp(args, USTR("SetRating"), 9) == 0)
			{
				SetRating(_wtoi(arg));
			}
			else if (_wcsnicmp(args, USTR("SetVolume"), 9) == 0)
			{
				SetVolume(BangInteger{ _wtoi(arg), arg[0] == USTR('+') || arg[0] == USTR('-') });
			}
			else if (_wcsnicmp(args, USTR("SetShuffle"), 9) == 0)
			{
				SetShuffle(_wtoi(arg));
			}
			else if (_wcsnicmp(args, USTR("SetRepeat"), 9) == 0)
			{
				SetRepeat(_wtoi(arg));
			}
			else
			{
				LogWarningF(this, USTR("Invalid !CommandMeasure"));
			}
		}
		else
		{
			LogWarningF(this, USTR("Invalid !CommandMeasure"));
		}
	}
}

void SecondsToTime(UINT seconds, bool leadingZero, WCHAR* buffer)
{
	int hours = seconds;
	int mins = seconds;
	hours /= 3600;
	mins %= 3600;
	int secs = mins;
	mins /= 60;
	secs %= 60;

	if (seconds < 0)
	{
		hours = mins = secs = 0;
	}

	if (hours)
	{
		_snwprintf_s(buffer, 32, _TRUNCATE, leadingZero ? USTR("%i:%02i:%02i") : USTR("%02i:%02i:%02i"), hours, mins, secs);
	}
	else
	{
		_snwprintf_s(buffer, 32, _TRUNCATE, leadingZero ? USTR("%i:%02i") : USTR("%02i:%02i"), mins, secs);
	}
}
