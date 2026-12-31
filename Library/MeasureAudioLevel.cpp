// Copyright (c) Rainmeter Team. Source code licensed under GNU GPL v2 (see LICENSE file).

#include "StdAfx.h"
#include "MeasureAudioLevel.h"
#include "ConfigParser.h"
#include "Logger.h"
#include "Skin.h"
#include "Rainmeter.h"

#include <AudioClient.h>
#include <AudioPolicy.h>
#include <FunctionDiscoveryKeys_devpkey.h>
#include <MMDeviceApi.h>
#include <mutex>
#include <numbers>
#include <process.h>
#include <utility>
#include <vector>
#include <wrl/client.h>

// Overview: Audio level measurement from the Window Core Audio API
// See: http://msdn.microsoft.com/en-us/library/windows/desktop/dd370800%28v=vs.85%29.aspx

// Sample skin:
/*
	[mAudio_Raw]
	Measure=AudioLevel
	Port=Output

	[mAudio_RMS_L]
	Measure=AudioLevel
	Parent=mAudio_Raw
	Type=RMS
	Channel=L

	[mAudio_RMS_R]
	Measure=AudioLevel
	Parent=mAudio_Raw
	Type=RMS
	Channel=R
*/

// REFERENCE_TIME time units per second and per millisecond
#define REFTIMES_PER_SEC		10000000
#define EXIT_ON_ERROR(hres)		if (FAILED(hres)) { goto Exit; }
#define SAFE_RELEASE(p)			if ((p) != NULL) { (p)->Release(); (p) = NULL; }

#define EMPTY_TIMEOUT			0.500
#define DEVICE_TIMEOUT			1.500
#define QUERY_TIMEOUT			(1.0 / 60)

const CLSID CLSID_MMDeviceEnumerator = __uuidof(MMDeviceEnumerator);
const IID IID_IMMDeviceEnumerator = __uuidof(IMMDeviceEnumerator);
const IID IID_IAudioClient = __uuidof(IAudioClient);
const IID IID_IAudioCaptureClient = __uuidof(IAudioCaptureClient);

class AudioLevelDeviceNotificationClient final : public IMMNotificationClient
{
public:
	AudioLevelDeviceNotificationClient(EDataFlow flow) : m_Flow(flow) {}

	bool GetDefaultDeviceChanged()
	{
		return m_DefaultDeviceChanged.exchange(false);
	}

	HRESULT STDMETHODCALLTYPE QueryInterface(REFIID riid, void** object) override
	{
		if (!object) return E_POINTER;

		if (riid == __uuidof(IUnknown) || riid == __uuidof(IMMNotificationClient))
		{
			*object = static_cast<IMMNotificationClient*>(this);
			AddRef();
			return S_OK;
		}

		*object = nullptr;
		return E_NOINTERFACE;
	}

	ULONG STDMETHODCALLTYPE AddRef() override
	{
		return ++m_RefCount;
	}

	ULONG STDMETHODCALLTYPE Release() override
	{
		const ULONG refCount = --m_RefCount;
		if (refCount == 0) delete this;
		return refCount;
	}

	HRESULT STDMETHODCALLTYPE OnDefaultDeviceChanged(EDataFlow flow, ERole role, LPCWSTR) override
	{
		if (flow == m_Flow && role == eConsole) m_DefaultDeviceChanged = true;
		return S_OK;
	}

	HRESULT STDMETHODCALLTYPE OnDeviceAdded(LPCWSTR) override { return S_OK; }
	HRESULT STDMETHODCALLTYPE OnDeviceRemoved(LPCWSTR) override { return S_OK; }
	HRESULT STDMETHODCALLTYPE OnDeviceStateChanged(LPCWSTR, DWORD) override { return S_OK; }
	HRESULT STDMETHODCALLTYPE OnPropertyValueChanged(LPCWSTR, const PROPERTYKEY) override { return S_OK; }

private:
	std::atomic<ULONG> m_RefCount = 1;
	EDataFlow m_Flow;
	std::atomic<bool> m_DefaultDeviceChanged = false;
};

class AudioLevelSessionMonitor final : public IAudioSessionNotification, public IAudioSessionEvents
{
	using SessionPtr = Microsoft::WRL::ComPtr<IAudioSessionControl>;

public:
	AudioLevelSessionMonitor() :
		m_Skin(nullptr),
		m_AudioActive(false),
		m_StateInitialized(false),
		m_Thread(nullptr),
		m_StopEvent(CreateEvent(nullptr, TRUE, FALSE, nullptr)),
		m_SessionEvent(CreateEvent(nullptr, FALSE, FALSE, nullptr))
	{
	}

	~AudioLevelSessionMonitor()
	{
		Stop();
		if (m_SessionEvent) CloseHandle(m_SessionEvent);
		if (m_StopEvent) CloseHandle(m_StopEvent);
	}

	bool Start(const UString& deviceId, Skin* skin, const UString& startAction, const UString& endAction)
	{
		if (!m_StopEvent || !m_SessionEvent) return false;

		m_DeviceId = deviceId;
		m_Skin = skin;
		m_StartAction = startAction;
		m_EndAction = endAction;
		m_StateInitialized = false;
		m_Stopping = false;
		ResetEvent(m_StopEvent);

		const uintptr_t thread = _beginthreadex(nullptr, 0, [](void* context) -> unsigned
		{
			static_cast<AudioLevelSessionMonitor*>(context)->Run();
			return 0;
		}, this, 0, nullptr);
		if (!thread) return false;

		m_Thread = reinterpret_cast<HANDLE>(thread);
		return true;
	}

	void Stop()
	{
		if (m_Thread)
		{
			m_Stopping = true;
			SetEvent(m_StopEvent);
			WaitForSingleObject(m_Thread, INFINITE);
			CloseHandle(m_Thread);
			m_Thread = nullptr;
		}
		m_Skin = nullptr;
	}

	HRESULT STDMETHODCALLTYPE QueryInterface(REFIID riid, void** object) override
	{
		if (!object) return E_POINTER;

		if (riid == __uuidof(IUnknown) || riid == __uuidof(IAudioSessionNotification))
		{
			*object = static_cast<IAudioSessionNotification*>(this);
		}
		else if (riid == __uuidof(IAudioSessionEvents))
		{
			*object = static_cast<IAudioSessionEvents*>(this);
		}
		else
		{
			*object = nullptr;
			return E_NOINTERFACE;
		}

		AddRef();
		return S_OK;
	}

	ULONG STDMETHODCALLTYPE AddRef() override
	{
		return ++m_RefCount;
	}

	ULONG STDMETHODCALLTYPE Release() override
	{
		const ULONG refCount = --m_RefCount;
		if (refCount == 0) delete this;
		return refCount;
	}

	HRESULT STDMETHODCALLTYPE OnSessionCreated(IAudioSessionControl* session) override
	{
		if (!session || m_Stopping) return S_OK;

		SessionPtr sessionPtr(session);
		{
			std::lock_guard lock(m_PendingSessionsLock);
			if (!m_Stopping) m_PendingSessions.push_back(std::move(sessionPtr));
		}

		if (!m_Stopping) SetEvent(m_SessionEvent);
		return S_OK;
	}

	HRESULT STDMETHODCALLTYPE OnStateChanged(AudioSessionState) override
	{
		if (!m_Stopping) SetEvent(m_SessionEvent);
		return S_OK;
	}

	HRESULT STDMETHODCALLTYPE OnSessionDisconnected(AudioSessionDisconnectReason) override
	{
		if (!m_Stopping) SetEvent(m_SessionEvent);
		return S_OK;
	}

	HRESULT STDMETHODCALLTYPE OnDisplayNameChanged(LPCWSTR, LPCGUID) override { return S_OK; }
	HRESULT STDMETHODCALLTYPE OnIconPathChanged(LPCWSTR, LPCGUID) override { return S_OK; }
	HRESULT STDMETHODCALLTYPE OnSimpleVolumeChanged(float, BOOL, LPCGUID) override { return S_OK; }
	HRESULT STDMETHODCALLTYPE OnChannelVolumeChanged(DWORD, float[], DWORD, LPCGUID) override { return S_OK; }
	HRESULT STDMETHODCALLTYPE OnGroupingParamChanged(LPCGUID, LPCGUID) override { return S_OK; }

private:
	void RegisterSession(SessionPtr session, std::vector<SessionPtr>& sessions)
	{
		if (!session) return;

		Microsoft::WRL::ComPtr<IAudioSessionControl2> session2;
		DWORD processId = 0;
		if (session.As(&session2) == S_OK) session2->GetProcessId(&processId);
		// Do not treat AudioLevel's own loopback session as active playback.
		if (processId == GetCurrentProcessId()) return;

		Microsoft::WRL::ComPtr<IUnknown> identity;
		if (session.As(&identity) == S_OK)
		{
			for (const auto& registeredSession : sessions)
			{
				Microsoft::WRL::ComPtr<IUnknown> registeredIdentity;
				if (registeredSession.As(&registeredIdentity) == S_OK && identity.Get() == registeredIdentity.Get()) return;
			}
		}

		if (session->RegisterAudioSessionNotification(this) == S_OK) sessions.push_back(std::move(session));
	}

	void RegisterPendingSessions(std::vector<SessionPtr>& sessions)
	{
		std::vector<SessionPtr> pendingSessions;
		{
			std::lock_guard lock(m_PendingSessionsLock);
			pendingSessions.swap(m_PendingSessions);
		}

		for (auto& session : pendingSessions)
		{
			RegisterSession(std::move(session), sessions);
		}
	}

	void ClearPendingSessions()
	{
		std::vector<SessionPtr> pendingSessions;
		std::lock_guard lock(m_PendingSessionsLock);
		pendingSessions.swap(m_PendingSessions);
	}

	void UpdateAudioState(const std::vector<SessionPtr>& sessions)
	{
		bool audioActive = false;
		for (const auto& session : sessions)
		{
			AudioSessionState state;
			if (session->GetState(&state) == S_OK && state == AudioSessionStateActive)
			{
				audioActive = true;
				break;
			}
		}

		if (!m_StateInitialized)
		{
			m_StateInitialized = true;
			m_AudioActive = audioActive;
			if (!audioActive) return;
		}
		else if (audioActive == m_AudioActive)
		{
			return;
		}
		else
		{
			m_AudioActive = audioActive;
		}

		const UString& action = audioActive ? m_StartAction : m_EndAction;
		if (!action.empty() && m_Skin) GetRainmeter().DelayedExecuteCommand(action.c_str(), m_Skin);
	}

	void Run()
	{
		const HRESULT initializeResult = CoInitializeEx(nullptr, COINIT_MULTITHREADED);
		if (FAILED(initializeResult)) return;

		Microsoft::WRL::ComPtr<IMMDeviceEnumerator> deviceEnumerator;
		Microsoft::WRL::ComPtr<IMMDevice> device;
		Microsoft::WRL::ComPtr<IAudioSessionManager2> manager;
		Microsoft::WRL::ComPtr<IAudioSessionEnumerator> sessionEnumerator;
		std::vector<SessionPtr> sessions;
		bool notificationRegistered = false;

		if (CoCreateInstance(CLSID_MMDeviceEnumerator, nullptr, CLSCTX_ALL, IID_PPV_ARGS(deviceEnumerator.GetAddressOf())) == S_OK &&
			deviceEnumerator->GetDevice(m_DeviceId.c_str(), device.GetAddressOf()) == S_OK &&
			device->Activate(__uuidof(IAudioSessionManager2), CLSCTX_ALL, nullptr, reinterpret_cast<void**>(manager.GetAddressOf())) == S_OK &&
			manager->GetSessionEnumerator(sessionEnumerator.GetAddressOf()) == S_OK &&
			manager->RegisterSessionNotification(this) == S_OK)
		{
			notificationRegistered = true;

			int count = 0;
			if (sessionEnumerator->GetCount(&count) == S_OK)
			{
				for (int i = 0; i < count; ++i)
				{
					SessionPtr session;
					if (sessionEnumerator->GetSession(i, session.GetAddressOf()) == S_OK) RegisterSession(std::move(session), sessions);
				}
			}
			UpdateAudioState(sessions);

			HANDLE events[] = { m_StopEvent, m_SessionEvent };
			while (WaitForMultipleObjects(_countof(events), events, FALSE, INFINITE) == WAIT_OBJECT_0 + 1)
			{
				RegisterPendingSessions(sessions);
				UpdateAudioState(sessions);
			}
		}

		if (notificationRegistered) manager->UnregisterSessionNotification(this);
		ClearPendingSessions();
		for (const auto& session : sessions)
		{
			session->UnregisterAudioSessionNotification(this);
		}
		sessions.clear();
		sessionEnumerator.Reset();
		manager.Reset();
		device.Reset();
		deviceEnumerator.Reset();

		CoUninitialize();
	}

	std::atomic<ULONG> m_RefCount = 1;
	std::atomic<bool> m_Stopping = false;
	Skin* m_Skin;
	bool m_AudioActive;
	bool m_StateInitialized;
	HANDLE m_Thread;
	HANDLE m_StopEvent;
	HANDLE m_SessionEvent;
	std::mutex m_PendingSessionsLock;
	UString m_DeviceId;
	UString m_StartAction;
	UString m_EndAction;
	std::vector<SessionPtr> m_PendingSessions;
};

MeasureAudioLevel::MeasureAudioLevel(Skin* skin, const WCHAR* name) : Measure(skin, name),
	m_Port(PORT_OUTPUT),
	m_Channel(CHANNEL_SUM),
	m_Type(TYPE_RMS),
	m_Format(FMT_INVALID),
	m_FFTSize(0),
	m_FFTOverlap(0),
	m_FFTIdx(-1),
	m_NBands(0),
	m_BandIdx(-1),
	m_GainRMS(1.0),
	m_GainPeak(1.0),
	m_FreqMin(20.0),
	m_FreqMax(20000.0),
	m_Sensitivity(35.0),
	m_Parent(nullptr),
	m_SessionMonitor(nullptr),
	m_Enum(nullptr),
	m_NotificationClient(nullptr),
	m_Dev(nullptr),
	m_Wfx(nullptr),
	m_ClAudio(nullptr),
	m_ClCapture(nullptr),
	m_CaptureEvent(nullptr),
	m_FFTKWdw(nullptr),
	m_FFTTmpIn(nullptr),
	m_FFTTmpOut(nullptr),
	m_FFTBufW(0),
	m_FFTBufP(0),
	m_BandFreq(nullptr)
{
	m_EnvRMS[0] = 300;
	m_EnvRMS[1] = 300;
	m_EnvPeak[0] = 50;
	m_EnvPeak[1] = 2500;
	m_EnvFFT[0] = 300;
	m_EnvFFT[1] = 300;
	m_KRMS[0] = 0.0f;
	m_KRMS[1] = 0.0f;
	m_KPeak[0] = 0.0f;
	m_KPeak[1] = 0.0f;
	m_KFFT[0] = 0.0f;
	m_KFFT[1] = 0.0f;

	for (int iChan = 0; iChan < MAX_CHANNELS; ++iChan)
	{
		m_RMS[iChan] = 0.0;
		m_Peak[iChan] = 0.0;
		m_FFTCfg[iChan] = nullptr;
		m_FFTIn[iChan] = nullptr;
		m_FFTOut[iChan] = nullptr;
		m_BandOut[iChan] = nullptr;
	}

	LARGE_INTEGER pcFreq;
	QueryPerformanceFrequency(&pcFreq);
	m_PcMult = 1.0 / (double)pcFreq.QuadPart;
}

MeasureAudioLevel::~MeasureAudioLevel()
{
	if (m_NotificationClient)
	{
		if (m_Enum)
		{
			m_Enum->UnregisterEndpointNotificationCallback(m_NotificationClient);
		}
		m_NotificationClient->Release();
		m_NotificationClient = nullptr;
	}

	DeviceRelease();
	SAFE_RELEASE(m_Enum);
	if (m_CaptureEvent) CloseHandle(m_CaptureEvent);
}

void MeasureAudioLevel::Initialize()
{
	Measure::Initialize();

	if (m_Parent)
	{
		return;
	}

	if (CoCreateInstance(CLSID_MMDeviceEnumerator, nullptr, CLSCTX_ALL, IID_IMMDeviceEnumerator, (void**)&m_Enum) == S_OK)
	{
		if (m_ReqID.empty())
		{
			m_NotificationClient = new AudioLevelDeviceNotificationClient(m_Port == PORT_OUTPUT ? eRender : eCapture);
			if (m_Enum->RegisterEndpointNotificationCallback(m_NotificationClient) != S_OK)
			{
				m_NotificationClient->Release();
				m_NotificationClient = nullptr;
			}
		}

		// Init the device. It is OK if it fails; UpdateValue() keeps checking. Subsequent
		// attempts are not logged since losing the device (e.g. an unplugged microphone) is
		// normal and would otherwise spam the log.
		const HRESULT hr = m_Disabled ? S_OK : DeviceInit();
		if (FAILED(hr) && GetRainmeter().GetDebug())
		{
			LogWarningF(this, USTR("Unable to initialize audio %s device '%s' (error 0x%08x)."),
				m_Port == PORT_OUTPUT ? USTR("output") : USTR("input"), m_ReqID.empty() ? USTR("default") : m_ReqID.c_str(), hr);
		}

		return;
	}

	SAFE_RELEASE(m_Enum);
}

void MeasureAudioLevel::Disable()
{
	DeviceRelease();
	Measure::Disable();
}

void MeasureAudioLevel::ResolveParent(ConfigParser::OptionReader& reader)
{
	UString parentName = reader.ReadString<"Parent">(USTR(""));
	if (parentName.empty())
	{
		m_Parent = nullptr;
		return;
	}

	for (Measure* measure : m_Skin->GetMeasures())
	{
		if (measure != this &&
			measure->GetTypeID() == TypeID<MeasureAudioLevel>() &&
			_wcsicmp(measure->GetName(), parentName.c_str()) == 0)
		{
			MeasureAudioLevel* parent = (MeasureAudioLevel*)measure;
			if (!parent->m_Parent)
			{
				m_Parent = parent;
				return;
			}
		}
	}

	LogErrorF(this, USTR("Couldn't find Parent measure '%s'."), parentName.c_str());
}

void MeasureAudioLevel::ReadOptions(ConfigParser::OptionReader& reader)
{
	static const LPCWSTR s_typeName[MeasureAudioLevel::NUM_TYPES] =
	{
		USTR("RMS"), // TYPE_RMS
		USTR("Peak"), // TYPE_PEAK
		USTR("FFT"), // TYPE_FFT
		USTR("Band"), // TYPE_BAND
		USTR("FFTFreq"), // TYPE_FFTFREQ
		USTR("BandFreq"), // TYPE_BANDFREQ
		USTR("Format"), // TYPE_FORMAT
		USTR("DeviceStatus"), // TYPE_DEV_STATUS
		USTR("DeviceName"), // TYPE_DEV_NAME
		USTR("DeviceID"), // TYPE_DEV_ID
		USTR("DeviceList"), // TYPE_DEV_LIST
	};

	static const LPCWSTR s_chanName[MeasureAudioLevel::CHANNEL_SUM + 1][3] =
	{
		{ USTR("L"), USTR("FL"), USTR("0"), }, // CHANNEL_FL
		{ USTR("R"), USTR("FR"), USTR("1"), }, // CHANNEL_FR
		{ USTR("C"), USTR(""), USTR("2"), }, // CHANNEL_C
		{ USTR("LFE"), USTR("Sub"), USTR("3"), }, // CHANNEL_LFE
		{ USTR("BL"), USTR(""), USTR("4"), }, // CHANNEL_BL
		{ USTR("BR"), USTR(""), USTR("5"), }, // CHANNEL_BR
		{ USTR("SL"), USTR(""), USTR("6"), }, // CHANNEL_SL
		{ USTR("SR"), USTR(""), USTR("7"), }, // CHANNEL_SR
		{ USTR("Sum"), USTR("Avg"), USTR(""), }, // CHANNEL_SUM
	};

	Measure::ReadOptions(reader);
	ApplyDefaultMaxValue(reader);

	if (!m_Initialized)
	{
		ResolveParent(reader);
		if (!m_Parent)
		{
			reader.ReadActionString<"OnAudioStartAction">(m_OnAudioStartAction);
			reader.ReadActionString<"OnAudioEndAction">(m_OnAudioEndAction);
		}

		static constexpr ConfigParser::EnumOption<Port> s_Ports[] =
		{
			{ USTR("Output"), PORT_OUTPUT },
			{ USTR("Input"), PORT_INPUT },
		};
		m_Port = reader.ReadEnum<"Port">(PORT_OUTPUT, s_Ports);

		// Parse requested device ID (optional).
		reader.ReadString<"ID">(m_ReqID, USTR(""));

		// Initialize FFT data.
		m_FFTSize = reader.ReadInt<"FFTSize">(m_FFTSize);
		if (m_FFTSize < 0 || m_FFTSize & 1)
		{
			LogErrorF(this, USTR("Invalid FFTSize %ld: must be an even integer >= 0. (powers of 2 work best)"), m_FFTSize);
			m_FFTSize = 0;
		}

		if (m_FFTSize)
		{
			m_FFTOverlap = reader.ReadInt<"FFTOverlap">(m_FFTOverlap);
			if (m_FFTOverlap < 0 || m_FFTOverlap >= m_FFTSize)
			{
				LogErrorF(this, USTR("Invalid FFTOverlap %ld: must be an integer between 0 and FFTSize(%ld)."), m_FFTOverlap, m_FFTSize);
				m_FFTOverlap = 0;
			}
		}

		// Initialize frequency bands.
		m_NBands = reader.ReadInt<"Bands">(m_NBands);
		if (m_NBands < 0)
		{
			LogErrorF(this, USTR("AudioLevel: Invalid Bands %ld: must be an integer >= 0."), m_NBands);
			m_NBands = 0;
		}

		m_FreqMin = std::max(0.0, reader.ReadFloat<"FreqMin">(m_FreqMin));
		m_FreqMax = std::max(0.0, reader.ReadFloat<"FreqMax">(m_FreqMax));

		// Initialize the watchdog timer.
		QueryPerformanceCounter(&m_PcPoll);
	}

	// parse channel specifier
	const WCHAR* channel = reader.ReadString<"Channel">(USTR("")).c_str();
	if (*channel)
	{
		bool found = false;
		for (int iChan = 0; iChan <= MeasureAudioLevel::CHANNEL_SUM && !found; ++iChan)
		{
			for (int j = 0; j < 3; ++j)
			{
				if (_wcsicmp(channel, s_chanName[iChan][j]) == 0)
				{
					m_Channel = (Channel)iChan;
					found = true;
					break;
				}
			}
		}

		if (!found)
		{
			UString chanNames = s_chanName[0][0];
			for (size_t i = 1; i <= MeasureAudioLevel::CHANNEL_SUM; ++i)
			{
				chanNames += USTR(", ");
				chanNames += s_chanName[i][0];
			}

			LogErrorF(this, USTR("Invalid Channel: '%s', must be a number between 0 and %i, or one of: %s"),
				channel, MeasureAudioLevel::MAX_CHANNELS - 1, chanNames.c_str());
		}
	}

	// parse data type
	const WCHAR* type = reader.ReadString<"Type">(USTR("")).c_str();
	if (*type)
	{
		int iType;
		for (iType = 0; iType < MeasureAudioLevel::NUM_TYPES; ++iType)
		{
			if (_wcsicmp(type, s_typeName[iType]) == 0)
			{
				m_Type = (Type)iType;
				break;
			}
		}

		if (!(iType < MeasureAudioLevel::NUM_TYPES))
		{
			UString typeNames = s_typeName[0];
			for (size_t i = 1; i < MeasureAudioLevel::NUM_TYPES; ++i)
			{
				typeNames += USTR(", ");
				typeNames += s_typeName[i];
			}

			LogErrorF(this, USTR("Invalid Type: '%s', must be one of: %s"), type, typeNames.c_str());
		}
	}

	// parse FFT index request
	const int fftIdxMax = (m_Parent ? m_Parent->m_FFTSize : m_FFTSize) / 2;
	m_FFTIdx = std::clamp(reader.ReadInt<"FFTIdx">(m_FFTIdx), 0, fftIdxMax);

	// parse band index request
	const int bandIdxMax = m_Parent ? m_Parent->m_NBands : m_NBands;
	m_BandIdx = std::clamp(reader.ReadInt<"BandIdx">(m_BandIdx), 0, bandIdxMax);

	// parse envelope values on parents only
	if (!m_Parent)
	{
		// (re)parse envelope values
		m_EnvRMS[0] = std::max(0, reader.ReadInt<"RMSAttack">(m_EnvRMS[0]));
		m_EnvRMS[1] = std::max(0, reader.ReadInt<"RMSDecay">(m_EnvRMS[1]));
		m_EnvPeak[0] = std::max(0, reader.ReadInt<"PeakAttack">(m_EnvPeak[0]));
		m_EnvPeak[1] = std::max(0, reader.ReadInt<"PeakDecay">(m_EnvPeak[1]));
		m_EnvFFT[0] = std::max(0, reader.ReadInt<"FFTAttack">(m_EnvFFT[0]));
		m_EnvFFT[1] = std::max(0, reader.ReadInt<"FFTDecay">(m_EnvFFT[1]));

		// (re)parse gain constants
		m_GainRMS = std::max(0.0, reader.ReadFloat<"RMSGain">(m_GainRMS));
		m_GainPeak = std::max(0.0, reader.ReadFloat<"PeakGain">(m_GainPeak));
		m_Sensitivity = std::max(1.0, reader.ReadFloat<"Sensitivity">(m_Sensitivity));

		UpdateFilterConstants();
	}
}

void MeasureAudioLevel::UpdateFilterConstants()
{
	if (!m_Wfx)
	{
		return;
	}

	const double freq = m_Wfx->nSamplesPerSec;
	m_KRMS[0] = (float) exp(log10(0.01) / (freq * (double)m_EnvRMS[0] * 0.001));
	m_KRMS[1] = (float) exp(log10(0.01) / (freq * (double)m_EnvRMS[1] * 0.001));
	m_KPeak[0] = (float) exp(log10(0.01) / (freq * (double)m_EnvPeak[0] * 0.001));
	m_KPeak[1] = (float) exp(log10(0.01) / (freq * (double)m_EnvPeak[1] * 0.001));

	if (m_FFTSize)
	{
		m_KFFT[0] = (float) exp(log10(0.01) / (freq / (m_FFTSize - m_FFTOverlap) * (double)m_EnvFFT[0] * 0.001));
		m_KFFT[1] = (float) exp(log10(0.01) / (freq / (m_FFTSize - m_FFTOverlap) * (double)m_EnvFFT[1] * 0.001));
	}
}


void MeasureAudioLevel::UpdateValue()
{
	m_Value = UpdateAudioValue();
}

double MeasureAudioLevel::UpdateAudioValue()
{
	MeasureAudioLevel* m = this;
	MeasureAudioLevel* parent = m_Parent ? m_Parent : this;
	LARGE_INTEGER pcCur;
	QueryPerformanceCounter(&pcCur);

	if (!m->m_Parent && m->m_NotificationClient && m->m_NotificationClient->GetDefaultDeviceChanged())
	{
		m->DeviceRelease();
		m->DeviceInit();
		m->m_PcPoll = pcCur;
	}

	const double pollElapsed = (pcCur.QuadPart - m->m_PcPoll.QuadPart) * m->m_PcMult;
	const bool samplesReady = m->m_CaptureEvent && WaitForSingleObject(m->m_CaptureEvent, 0) == WAIT_OBJECT_0;

	// query the buffer
	if (m->m_ClCapture && (samplesReady || pollElapsed >= (m->m_Port == PORT_OUTPUT ? DEVICE_TIMEOUT : QUERY_TIMEOUT)))
	{
		BYTE* buffer;
		UINT32 nFrames;
		DWORD flags;
		UINT64 pos;
		HRESULT hr;

		while ((hr = m->m_ClCapture->GetBuffer(&buffer, &nFrames, &flags, &pos, NULL)) == S_OK)
		{
			// measure RMS and peak levels
			float rms[MeasureAudioLevel::MAX_CHANNELS];
			float peak[MeasureAudioLevel::MAX_CHANNELS];
			for (int iChan = 0; iChan < MeasureAudioLevel::MAX_CHANNELS; ++iChan)
			{
				rms[iChan] = (float)m->m_RMS[iChan];
				peak[iChan] = (float)m->m_Peak[iChan];
			}

			// loops unrolled for float, 16b and mono, stereo
			if (flags & AUDCLNT_BUFFERFLAGS_SILENT)
			{
				for (int iChan = 0; iChan < MeasureAudioLevel::MAX_CHANNELS; ++iChan)
				{
					rms[iChan] *= powf(m->m_KRMS[1], (float)nFrames);
					peak[iChan] *= powf(m->m_KPeak[1], (float)nFrames);
				}
			}
			else if (m->m_Format == MeasureAudioLevel::FMT_PCM_F32)
			{
				float* s = (float*)buffer;
				if (m->m_Wfx->nChannels == 1)
				{
					for (unsigned int iFrame = 0; iFrame < nFrames; ++iFrame)
					{
						float xL = (float)*s++;
						float sqrL = xL * xL;
						float absL = abs(xL);
						rms[0] = sqrL + m->m_KRMS[(sqrL < rms[0])] * (rms[0] - sqrL);
						peak[0] = absL + m->m_KPeak[(absL < peak[0])] * (peak[0] - absL);
						rms[1] = rms[0];
						peak[1] = peak[0];
					}
				}
				else if (m->m_Wfx->nChannels == 2)
				{
					for (unsigned int iFrame = 0; iFrame < nFrames; ++iFrame)
					{
						float xL = (float)*s++;
						float xR = (float)*s++;
						float sqrL = xL * xL;
						float sqrR = xR * xR;
						float absL = abs(xL);
						float absR = abs(xR);
						rms[0] = sqrL + m->m_KRMS[(sqrL < rms[0])] * (rms[0] - sqrL);
						rms[1] = sqrR + m->m_KRMS[(sqrR < rms[1])] * (rms[1] - sqrR);
						peak[0] = absL + m->m_KPeak[(absL < peak[0])] * (peak[0] - absL);
						peak[1] = absR + m->m_KPeak[(absR < peak[1])] * (peak[1] - absR);
					}
				}
				else
				{
					for (unsigned int iFrame = 0; iFrame < nFrames; ++iFrame)
					{
						for (unsigned int iChan = 0; iChan < m->m_Wfx->nChannels; ++iChan)
						{
							float x = (float)*s++;
							float sqrX = x * x;
							float absX = abs(x);
							rms[iChan] = sqrX + m->m_KRMS[(sqrX < rms[iChan])] * (rms[iChan] - sqrX);
							peak[iChan] = absX + m->m_KPeak[(absX < peak[iChan])] * (peak[iChan] - absX);
						}
					}
				}
			}
			else if (m->m_Format == MeasureAudioLevel::FMT_PCM_S16)
			{
				INT16* s = (INT16*)buffer;
				if (m->m_Wfx->nChannels == 1)
				{
					for (unsigned int iFrame = 0; iFrame < nFrames; ++iFrame)
					{
						float xL = (float)*s++ * 1.0f / 0x7fff;
						float sqrL = xL * xL;
						float absL = abs(xL);
						rms[0] = sqrL + m->m_KRMS[(sqrL < rms[0])] * (rms[0] - sqrL);
						peak[0] = absL + m->m_KPeak[(absL < peak[0])] * (peak[0] - absL);
						rms[1] = rms[0];
						peak[1] = peak[0];
					}
				}
				else if (m->m_Wfx->nChannels == 2)
				{
					for (unsigned int iFrame = 0; iFrame < nFrames; ++iFrame)
					{
						float xL = (float)*s++ * 1.0f / 0x7fff;
						float xR = (float)*s++ * 1.0f / 0x7fff;
						float sqrL = xL * xL;
						float sqrR = xR * xR;
						float absL = abs(xL);
						float absR = abs(xR);
						rms[0] = sqrL + m->m_KRMS[(sqrL < rms[0])] * (rms[0] - sqrL);
						rms[1] = sqrR + m->m_KRMS[(sqrR < rms[1])] * (rms[1] - sqrR);
						peak[0] = absL + m->m_KPeak[(absL < peak[0])] * (peak[0] - absL);
						peak[1] = absR + m->m_KPeak[(absR < peak[1])] * (peak[1] - absR);
					}
				}
				else
				{
					for (unsigned int iFrame = 0; iFrame < nFrames; ++iFrame)
					{
						for (unsigned int iChan = 0; iChan < m->m_Wfx->nChannels; ++iChan)
						{
							float x = (float)*s++ * 1.0f / 0x7fff;
							float sqrX = x * x;
							float absX = abs(x);
							rms[iChan] = sqrX + m->m_KRMS[(sqrX < rms[iChan])] * (rms[iChan] - sqrX);
							peak[iChan] = absX + m->m_KPeak[(absX < peak[iChan])] * (peak[iChan] - absX);
						}
					}
				}
			}

			for (int iChan = 0; iChan < MeasureAudioLevel::MAX_CHANNELS; ++iChan)
			{
				m->m_RMS[iChan] = rms[iChan];
				m->m_Peak[iChan] = peak[iChan];
			}

			// process FFTs (optional)
			if (m->m_FFTSize)
			{
				float* sF32 = (float*)buffer;
				INT16* sI16 = (INT16*)buffer;
				const float	scalar = (float)(1.0 / sqrt(m->m_FFTSize));

				for (unsigned int iFrame = 0; iFrame < nFrames; ++iFrame)
				{
					// fill ring buffers (demux streams)
					for (unsigned int iChan = 0; iChan < m->m_Wfx->nChannels; ++iChan)
					{
						float sample = 0.0f;
						if (!(flags & AUDCLNT_BUFFERFLAGS_SILENT))
						{
							sample = m->m_Format == MeasureAudioLevel::FMT_PCM_F32 ? *sF32++ : (float)*sI16++ * 1.0f / 0x7fff;
						}
						(m->m_FFTIn[iChan])[m->m_FFTBufW] = sample;
					}

					m->m_FFTBufW = (m->m_FFTBufW + 1) % m->m_FFTSize;

					// if overlap limit reached, process FFTs for each channel
					if (!--m->m_FFTBufP)
					{
						for (unsigned int iChan = 0; iChan < m->m_Wfx->nChannels; ++iChan)
						{
							if (flags & AUDCLNT_BUFFERFLAGS_SILENT)
							{
								memset(m->m_FFTTmpOut, 0, m->m_FFTSize * sizeof(kiss_fft_cpx));
							}
							else
							{
								// copy from the ring buffer to temp space
								memcpy(&m->m_FFTTmpIn[0], &(m->m_FFTIn[iChan])[m->m_FFTBufW], (m->m_FFTSize - m->m_FFTBufW) * sizeof(float));
								memcpy(&m->m_FFTTmpIn[m->m_FFTSize - m->m_FFTBufW], &m->m_FFTIn[iChan][0], m->m_FFTBufW * sizeof(float));

								// apply the windowing function
								for (int iBin = 0; iBin < m->m_FFTSize; ++iBin)
								{
									m->m_FFTTmpIn[iBin] *= m->m_FFTKWdw[iBin];
								}

								kiss_fftr(m->m_FFTCfg[iChan], m->m_FFTTmpIn, m->m_FFTTmpOut);
							}

							// filter the bin levels as with peak measurements
							for (int iBin = 0; iBin < m->m_FFTSize; ++iBin)
							{
								float x0 = (m->m_FFTOut[iChan])[iBin];
								float x1 = (m->m_FFTTmpOut[iBin].r * m->m_FFTTmpOut[iBin].r + m->m_FFTTmpOut[iBin].i * m->m_FFTTmpOut[iBin].i) * scalar;
								x0 = x1 + m->m_KFFT[(x1 < x0)] * (x0 - x1);
								(m->m_FFTOut[iChan])[iBin] = x0;
							}
						}

						m->m_FFTBufP = m->m_FFTSize - m->m_FFTOverlap;
					}
				}

				// integrate FFT results into log-scale frequency bands
				if (m->m_NBands)
				{
					const float df = (float)m->m_Wfx->nSamplesPerSec / m->m_FFTSize;
					const float scalar = 2.0f / (float)m->m_Wfx->nSamplesPerSec;
					for (unsigned int iChan = 0; iChan < m->m_Wfx->nChannels; ++iChan)
					{
						memset(m->m_BandOut[iChan], 0, m->m_NBands * sizeof(float));
						int iBin = (int)roundf((float)m->m_FreqMin / df);
						int iBand = 0;
						float f0 = (float)m->m_FreqMin;

						while (iBin <= (m->m_FFTSize / 2) && iBand < m->m_NBands)
						{
							float fLin1 = ((float)iBin + 0.5f) * df;
							float fLog1 = m->m_BandFreq[iBand];
							float x = (m->m_FFTOut[iChan])[iBin];
							float& y = (m->m_BandOut[iChan])[iBand];

							if (fLin1 <= fLog1)
							{
								y += (fLin1 - f0) * x * scalar;
								f0 = fLin1;
								iBin += 1;
							}
							else
							{
								y += (fLog1 - f0) * x * scalar;
								f0 = fLog1;
								iBand += 1;
							}
						}
					}
				}
			}

			// release the buffer
			m->m_ClCapture->ReleaseBuffer(nFrames);

			// mark the time of last buffer update
			m->m_PcFill = pcCur;
		}
		// detect device disconnection
		switch (hr)
		{
		case AUDCLNT_S_BUFFER_EMPTY:
			break;

		case AUDCLNT_E_BUFFER_ERROR:
		case AUDCLNT_E_DEVICE_INVALIDATED:
		case AUDCLNT_E_RESOURCES_INVALIDATED:
		case AUDCLNT_E_SERVICE_NOT_RUNNING:
			m->DeviceRelease();
			break;
		}

		m->m_PcPoll = pcCur;

	}
	else if (!m->m_Parent && !m->m_ClCapture && pollElapsed >= DEVICE_TIMEOUT)
	{
		// poll for new devices
		assert(m->m_Enum);
		assert(!m->m_Dev);
		m->DeviceInit();
		m->m_PcPoll = pcCur;
	}

	// Windows sometimes leaves the last buffer populated after playback stops.
	if (m->m_ClCapture && (pcCur.QuadPart - m->m_PcFill.QuadPart) * m->m_PcMult >= EMPTY_TIMEOUT)
	{
		for (int iChan = 0; iChan < MeasureAudioLevel::MAX_CHANNELS; ++iChan)
		{
			m->m_RMS[iChan] = 0.0;
			m->m_Peak[iChan] = 0.0;
			if (m->m_FFTIn[iChan]) memset(m->m_FFTIn[iChan], 0, m->m_FFTSize * sizeof(float));
			if (m->m_FFTOut[iChan]) memset(m->m_FFTOut[iChan], 0, m->m_FFTSize * sizeof(float));
			if (m->m_BandOut[iChan]) memset(m->m_BandOut[iChan], 0, m->m_NBands * sizeof(float));
		}
	}

	switch (m->m_Type)
	{
	case MeasureAudioLevel::TYPE_RMS:
		if (m->m_Channel == MeasureAudioLevel::CHANNEL_SUM)
		{
			return std::clamp((sqrt(parent->m_RMS[0]) + sqrt(parent->m_RMS[1])) * 0.5 * parent->m_GainRMS, 0.0, 1.0);
		}
		else
		{
			return std::clamp(sqrt(parent->m_RMS[m->m_Channel]) * parent->m_GainRMS, 0.0, 1.0);
		}
		break;

	case MeasureAudioLevel::TYPE_PEAK:
		if (m->m_Channel == MeasureAudioLevel::CHANNEL_SUM)
		{
			return std::clamp((parent->m_Peak[0] + parent->m_Peak[1]) * 0.5 * parent->m_GainPeak, 0.0, 1.0);
		}
		else
		{
			return std::clamp(parent->m_Peak[m->m_Channel] * parent->m_GainPeak, 0.0, 1.0);
		}
		break;

	case MeasureAudioLevel::TYPE_FFT:
		if (parent->m_ClCapture && parent->m_FFTSize)
		{
			double x = 0.0;
			const int iFFT = m->m_FFTIdx;
			if (m->m_Channel == MeasureAudioLevel::CHANNEL_SUM)
			{
				if (parent->m_Wfx->nChannels >= 2)
				{
					x = (parent->m_FFTOut[0][iFFT] + parent->m_FFTOut[1][iFFT]) * 0.5;
				}
				else
				{
					x = parent->m_FFTOut[0][iFFT];
				}
			}
			else if (m->m_Channel < parent->m_Wfx->nChannels)
			{
				x = parent->m_FFTOut[m->m_Channel][iFFT];
			}

			x = std::clamp(x, 0.0, 1.0);
			x = std::max(0.0, 10.0 / parent->m_Sensitivity * log10(x) + 1.0);
			return x;
		}
		break;

	case MeasureAudioLevel::TYPE_BAND:
		if (parent->m_ClCapture && parent->m_NBands)
		{
			double x = 0.0;
			const int iBand = m->m_BandIdx;
			if (m->m_Channel == MeasureAudioLevel::CHANNEL_SUM)
			{
				if (parent->m_Wfx->nChannels >= 2)
				{
					x = (parent->m_BandOut[0][iBand] + parent->m_BandOut[1][iBand]) * 0.5;
				}
				else
				{
					x = parent->m_BandOut[0][iBand];
				}
			}
			else if (m->m_Channel < parent->m_Wfx->nChannels)
			{
				x = parent->m_BandOut[m->m_Channel][iBand];
			}

			x = std::clamp(x, 0.0, 1.0);
			x = std::max(0.0, 10.0 / parent->m_Sensitivity * log10(x) + 1.0);
			return x;
		}
		break;

	case MeasureAudioLevel::TYPE_FFTFREQ:
		if (parent->m_ClCapture && parent->m_FFTSize && m->m_FFTIdx <= (parent->m_FFTSize / 2))
		{
			return (m->m_FFTIdx * parent->m_Wfx->nSamplesPerSec / parent->m_FFTSize);
		}
		break;

	case MeasureAudioLevel::TYPE_BANDFREQ:
		if (parent->m_ClCapture && parent->m_NBands && m->m_BandIdx < parent->m_NBands)
		{
			return parent->m_BandFreq[m->m_BandIdx];
		}
		break;

	case MeasureAudioLevel::TYPE_DEV_STATUS:
		if (parent->m_Dev)
		{
			DWORD state;
			if (parent->m_Dev->GetState(&state) == S_OK && state == DEVICE_STATE_ACTIVE)
			{
				return 1.0;
			}
		}
		break;
	}

	return 0.0;
}


std::optional<UStringView> MeasureAudioLevel::GetStringValue()
{
	static WCHAR s_Buffer[1024];
	s_Buffer[0] = USTR('\0');

	MeasureAudioLevel* parent = m_Parent ? m_Parent : this;

	const WCHAR* s_fmtName[MeasureAudioLevel::NUM_FORMATS] =
	{
		USTR("<invalid>"),	// FMT_INVALID
		USTR("PCM 16b"),		// FMT_PCM_S16
		USTR("PCM 32b"),		// FMT_PCM_F32
	};

	switch (m_Type)
	{
	default:
		// Return no string value for numeric values, so Rainmeter can auto-convert them.
		return std::nullopt;

	case MeasureAudioLevel::TYPE_FORMAT:
		if (parent->m_Wfx)
		{
			_snwprintf_s(s_Buffer, _TRUNCATE, USTR("%dHz %s %dch"), parent->m_Wfx->nSamplesPerSec, s_fmtName[parent->m_Format], parent->m_Wfx->nChannels);
		}
		break;

	case MeasureAudioLevel::TYPE_DEV_NAME:
		return CheckSubstitute(parent->m_DevName);

	case MeasureAudioLevel::TYPE_DEV_ID:
		if (parent->m_Dev)
		{
			LPWSTR pwszID = nullptr;
			if (parent->m_Dev->GetId(&pwszID) == S_OK)
			{
				wcscpy_s(s_Buffer, pwszID);
				CoTaskMemFree(pwszID);
			}
		}
		break;

	case MeasureAudioLevel::TYPE_DEV_LIST:
		if (parent->m_Enum)
		{
			IMMDeviceCollection* collection = nullptr;
			if (parent->m_Enum->EnumAudioEndpoints(parent->m_Port == MeasureAudioLevel::PORT_OUTPUT ? eRender : eCapture,
				DEVICE_STATE_ACTIVE | DEVICE_STATE_UNPLUGGED, &collection) == S_OK)
			{
				UINT nDevices;
				collection->GetCount(&nDevices);

				UString strDevices;

				for (ULONG iDevice = 0; iDevice < nDevices; ++iDevice)
				{
					IMMDevice* device = nullptr;
					IPropertyStore* props = nullptr;
					if (collection->Item(iDevice, &device) == S_OK && device->OpenPropertyStore(STGM_READ, &props) == S_OK)
					{
						LPWSTR id = nullptr;
						PROPVARIANT	varName;
						PropVariantInit(&varName);

						if (device->GetId(&id) == S_OK && props->GetValue(PKEY_Device_FriendlyName, &varName) == S_OK)
						{
							strDevices += (iDevice > 0) ? USTR("\n") : USTR("");
							strDevices += id;
							strDevices += USTR(": ");
							strDevices += varName.pwszVal;
						}

						if (id) CoTaskMemFree(id);

						PropVariantClear(&varName);
					}

					SAFE_RELEASE(props);
					SAFE_RELEASE(device);
				}

				wcscpy_s(s_Buffer, strDevices.c_str());
			}

			SAFE_RELEASE(collection);
		}
		break;
	}

	return CheckSubstitute(s_Buffer);
}


HRESULT MeasureAudioLevel::DeviceInit()
{
	HRESULT hr;
	REFERENCE_TIME hnsRequestedDuration = REFTIMES_PER_SEC;
	IPropertyStore* props = nullptr;
	const DWORD streamFlags = m_Port == PORT_OUTPUT ? AUDCLNT_STREAMFLAGS_LOOPBACK | AUDCLNT_STREAMFLAGS_EVENTCALLBACK : 0;

	// get the device handle
	assert(m_Enum && !m_Dev);

	// if a specific ID was requested, search for that one, otherwise get the default
	if (!m_ReqID.empty())
	{
		hr = m_Enum->GetDevice(m_ReqID.c_str(), &m_Dev);
	}
	else
	{
		hr = m_Enum->GetDefaultAudioEndpoint(m_Port==PORT_OUTPUT ? eRender : eCapture, eConsole, &m_Dev);
	}

	EXIT_ON_ERROR(hr);

	// store device name
	if (m_Dev->OpenPropertyStore(STGM_READ, &props) == S_OK)
	{
		PROPVARIANT	varName;
		PropVariantInit(&varName);

		if (props->GetValue(PKEY_Device_FriendlyName, &varName) == S_OK)
		{
			m_DevName = varName.pwszVal ? varName.pwszVal : USTR("");
		}

		PropVariantClear(&varName);
	}

	SAFE_RELEASE(props);

	// get the main audio client
	hr = m_Dev->Activate(IID_IAudioClient, CLSCTX_ALL, NULL, (void**)&m_ClAudio);
	EXIT_ON_ERROR(hr);

	// parse audio format - Note: not all formats are supported.
	hr = m_ClAudio->GetMixFormat(&m_Wfx);
	EXIT_ON_ERROR(hr);

	switch (m_Wfx->wFormatTag)
	{
	case WAVE_FORMAT_PCM:
		if (m_Wfx->wBitsPerSample == 16)
		{
			m_Format = FMT_PCM_S16;
		}
		break;

	case WAVE_FORMAT_IEEE_FLOAT:
		m_Format = FMT_PCM_F32;
		break;

	case WAVE_FORMAT_EXTENSIBLE:
		if (reinterpret_cast<WAVEFORMATEXTENSIBLE*>(m_Wfx)->SubFormat == KSDATAFORMAT_SUBTYPE_IEEE_FLOAT)
		{
			m_Format = FMT_PCM_F32;
		}
		break;
	}

	if (m_Format == FMT_INVALID)
	{
		LogWarningF(this, USTR("Invalid sample format.  Only PCM 16b integer or PCM 32b float are supported."));
	}

	UpdateFilterConstants();

	// setup FFT buffers
	if (m_FFTSize)
	{
		for (int iChan = 0; iChan < m_Wfx->nChannels; ++iChan)
		{
			m_FFTCfg[iChan] = kiss_fftr_alloc(m_FFTSize, 0, NULL, NULL);
			m_FFTIn[iChan] = (float*)calloc(m_FFTSize * sizeof(float), 1);
			m_FFTOut[iChan] = (float*)calloc(m_FFTSize * sizeof(float), 1);
		}

		m_FFTKWdw = (float*)calloc(m_FFTSize * sizeof(float), 1);
		m_FFTTmpIn = (float*)calloc(m_FFTSize * sizeof(float), 1);
		m_FFTTmpOut = (kiss_fft_cpx*)calloc(m_FFTSize * sizeof(kiss_fft_cpx), 1);
		m_FFTBufP = m_FFTSize - m_FFTOverlap;

		// calculate window function coefficients (http://en.wikipedia.org/wiki/Window_function#Hann_.28Hanning.29_window)
		for (int iBin = 0; iBin < m_FFTSize; ++iBin)
		{
			m_FFTKWdw[iBin]	= (float)(0.5 * (1.0 - cos(2.0 * std::numbers::pi * iBin / (m_FFTSize - 1))));
		}
	}

	// calculate band frequencies and allocate band output buffers
	if (m_NBands)
	{
		m_BandFreq = (float*)malloc(m_NBands * sizeof(float));
		const double step = (log(m_FreqMax / m_FreqMin) / m_NBands) / log(2.0);
		m_BandFreq[0] = (float)(m_FreqMin * pow(2.0, step / 2.0));

		for (int iBand = 1; iBand < m_NBands; ++iBand)
		{
			m_BandFreq[iBand] = (float)(m_BandFreq[iBand - 1] * pow(2.0, step));
		}

		for (int iChan = 0; iChan < m_Wfx->nChannels; ++iChan)
		{
			m_BandOut[iChan] = (float*)calloc(m_NBands * sizeof(float), 1);
		}
	}

	// initialize the audio client
	hr = m_ClAudio->Initialize(AUDCLNT_SHAREMODE_SHARED, streamFlags,
		hnsRequestedDuration, 0, m_Wfx, NULL);
	if (hr != S_OK)
	{
		// Compatibility with the Nahimic audio driver
		// https://github.com/rainmeter/rainmeter/commit/0a3dfa35357270512ec4a3c722674b67bff541d6
		// https://social.msdn.microsoft.com/Forums/windowsdesktop/en-US/bd8cd9f2-974f-4a9f-8e9c-e83001819942/iaudioclient-initialize-failure

		// initialization failed, try to use stereo waveformat
		m_Wfx->nChannels = 2;
		m_Wfx->nBlockAlign = (2 * m_Wfx->wBitsPerSample) / 8;
		m_Wfx->nAvgBytesPerSec = m_Wfx->nSamplesPerSec * m_Wfx->nBlockAlign;

		hr = m_ClAudio->Initialize(AUDCLNT_SHAREMODE_SHARED, streamFlags,
			hnsRequestedDuration, 0, m_Wfx, NULL);
	}
	EXIT_ON_ERROR(hr);

	// initialize the audio capture client
	hr = m_ClAudio->GetService(IID_IAudioCaptureClient, (void**)&m_ClCapture);
	EXIT_ON_ERROR(hr);

	if (m_Port == PORT_OUTPUT)
	{
		if (!m_CaptureEvent) m_CaptureEvent = CreateEvent(nullptr, FALSE, FALSE, nullptr);
		if (!m_CaptureEvent)
		{
			hr = E_FAIL;
			goto Exit;
		}

		ResetEvent(m_CaptureEvent);
		hr = m_ClAudio->SetEventHandle(m_CaptureEvent);
		EXIT_ON_ERROR(hr);
	}

	// start the stream
	hr = m_ClAudio->Start();
	EXIT_ON_ERROR(hr);

	// initialize the watchdog timer
	QueryPerformanceCounter(&m_PcFill);

	if (m_Port == PORT_OUTPUT && (!m_OnAudioStartAction.empty() || !m_OnAudioEndAction.empty()))
	{
		LPWSTR deviceId = nullptr;
		if (m_Dev->GetId(&deviceId) == S_OK && deviceId)
		{
			m_SessionMonitor = new AudioLevelSessionMonitor();
			if (!m_SessionMonitor->Start(deviceId, m_Skin, m_OnAudioStartAction, m_OnAudioEndAction))
			{
				m_SessionMonitor->Release();
				m_SessionMonitor = nullptr;
			}
			CoTaskMemFree(deviceId);
		}
	}

	return S_OK;

Exit:
	DeviceRelease();
	return hr;
}


/**
 * Release handles to audio resources.  (except the enumerator)
 */
void MeasureAudioLevel::DeviceRelease()
{
	if (m_SessionMonitor)
	{
		m_SessionMonitor->Stop();
		m_SessionMonitor->Release();
		m_SessionMonitor = nullptr;
	}

	if (m_ClAudio)
	{
		if (!m_Parent) LogDebugF(this, USTR("Releasing audio device."));
		m_ClAudio->Stop();
	}

	SAFE_RELEASE(m_ClCapture);

	if (m_Wfx)
	{
		CoTaskMemFree(m_Wfx);
		m_Wfx = nullptr;
	}

	SAFE_RELEASE(m_ClAudio);
	SAFE_RELEASE(m_Dev);

	for (int iChan = 0; iChan < MeasureAudioLevel::MAX_CHANNELS; ++iChan)
	{
		if (m_FFTCfg[iChan]) kiss_fftr_free(m_FFTCfg[iChan]);
		m_FFTCfg[iChan] = nullptr;

		if (m_FFTIn[iChan]) free(m_FFTIn[iChan]);
		m_FFTIn[iChan] = nullptr;

		if (m_FFTOut[iChan]) free(m_FFTOut[iChan]);
		m_FFTOut[iChan] = nullptr;

		if (m_BandOut[iChan]) free(m_BandOut[iChan]);
		m_BandOut[iChan] = nullptr;

		m_RMS[iChan] = 0.0;
		m_Peak[iChan] = 0.0;
	}

	if (m_BandFreq)
	{
		free(m_BandFreq);
		m_BandFreq = nullptr;
	}

	if (m_FFTTmpOut)
	{
		free(m_FFTTmpOut);
		free(m_FFTTmpIn);
		free(m_FFTKWdw);
		m_FFTTmpOut = nullptr;
		m_FFTTmpIn = nullptr;
		m_FFTKWdw = nullptr;
		kiss_fft_cleanup();
	}

	m_DevName.clear();
	m_Format = FMT_INVALID;
}
