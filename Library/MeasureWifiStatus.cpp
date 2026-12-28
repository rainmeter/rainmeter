// Copyright (c) Rainmeter Team. Source code licensed under GNU GPL v2 (see LICENSE file).

#include "StdAfx.h"
#include "MeasureWifiStatus.h"
#include "Rainmeter.h"
#include "../Common/StringUtil.h"

UINT MeasureWifiStatus::s_Instances = 0;
HANDLE MeasureWifiStatus::s_Client = nullptr;
PWLAN_INTERFACE_INFO MeasureWifiStatus::s_Interface = nullptr;
PWLAN_INTERFACE_INFO_LIST MeasureWifiStatus::s_InterfaceList = nullptr;
PWLAN_CONNECTION_ATTRIBUTES MeasureWifiStatus::s_ConnectionAttributes = nullptr;
bool MeasureWifiStatus::s_NotificationsRegistered = false;

MeasureWifiStatus::MeasureWifiStatus(Skin* skin, const WCHAR* name) : Measure(skin, name),
	m_Type(MeasureType::UNINITIALIZED),
	m_ListStyle(0),
	m_ListMax(5),
	m_StatusString()
{
	++s_Instances;

	if (s_Instances == 1)
	{
		// Temporarily load the "wlanapi.dll" library as a data file to test if it exists.
		// Note: Freeing the temporary library should be okay since delay loading
		// of the library occurs later (when WlanOpenHandle is called).
		HMODULE lib = LoadLibraryEx(USTR("wlanapi.dll"), nullptr,
			LOAD_LIBRARY_AS_DATAFILE | LOAD_LIBRARY_AS_IMAGE_RESOURCE | LOAD_LIBRARY_SEARCH_SYSTEM32);
		if (!lib)
		{
			LogDebugF(this, USTR("WifiStatus: Cannot find wlanapi.dll"));
			return;
		}
		FreeLibrary(lib);

		// Create WINLAN API Handle
		if (!s_Client)
		{
			DWORD dwNegotiatedVersion = 0;
			DWORD dwErr = WlanOpenHandle(WLAN_API_VERSION, nullptr, &dwNegotiatedVersion, &s_Client);
			if (ERROR_SUCCESS != dwErr)
			{
				FinalizeHandle();
				LogDebugF(this,
					USTR("WifiStatus: Unable to open WLAN API Handle. Error code (%u): %s"),
					dwErr, GetErrorString(dwErr));
				return;
			}

			dwErr = WlanRegisterNotification(s_Client, WLAN_NOTIFICATION_SOURCE_ACM, TRUE,
				WlanNotificationCallback, nullptr, nullptr, nullptr);
			if (dwErr != ERROR_SUCCESS)
			{
				LogDebugF(this,
					USTR("WifiStatus: Unable to register WLAN notifications. Error code (%u): %s"),
					dwErr, GetErrorString(dwErr));
			}
			else
			{
				s_NotificationsRegistered = true;
			}
		}

		// Query list of WLAN interfaces
		if (!s_InterfaceList)
		{
			DWORD dwErr = WlanEnumInterfaces(s_Client, nullptr, &s_InterfaceList);
			if (ERROR_SUCCESS != dwErr)
			{
				FinalizeHandle();
				LogDebugF(this,
					USTR("WifiStatus: Unable to find any WLAN interfaces/adapters. Error code %u"), dwErr);
				return;
			}
			else if (s_InterfaceList->dwNumberOfItems == 0)
			{
				FinalizeHandle();
				LogDebugF(this,
					USTR("WifiStatus: No WLAN interfaces/adapters available."));
				return;
			}
		}
	}
}

MeasureWifiStatus::~MeasureWifiStatus()
{
	if (s_Instances > 0)
	{
		--s_Instances;

		if (s_Instances == 0)
		{
			FinalizeHandle();
		}
	}
}

void MeasureWifiStatus::ReadOptions(ConfigParser::OptionReader& reader)
{
	Measure::ReadOptions(reader);

	if (!s_Client) return;

	bool changed = false;

	WLAN_INTERFACE_INFO* newInterface = nullptr;
	int value = reader.ReadInt<"WifiIntfID">(0);
	if (value >= (int)s_InterfaceList->dwNumberOfItems)
	{
		LogErrorF(this, USTR("WifiStatus: WifiIntfID=%i is not valid"), value);
		value = 0;
	}
	else
	{
		newInterface = &s_InterfaceList->InterfaceInfo[value];
	}

	if (newInterface != s_Interface)
	{
		s_Interface = newInterface;
		RefreshConnectionAttributes();
	}

	value = reader.ReadInt<"WifiListStyle">(0);
	if (value < 0 || value > 7)
	{
		LogErrorF(this, USTR("WifiStatus: WifiListStyle=%i is not valid"), value);
		value = 0;
	}
	m_ListStyle = value;

	value = reader.ReadInt<"WifiListLimit">(5);
	if (value <= 0)
	{
		LogErrorF(this, USTR("WifiStatus: WifiListLimit=%i is not valid"), value);
		value = 5;
	}
	m_ListMax = value;

	static constexpr ConfigParser::EnumOption<MeasureType> s_InfoTypes[] =
	{
		{ USTR("SSID"), MeasureType::SSID },
		{ USTR("ENCRYPTION"), MeasureType::ENCRYPTION },
		{ USTR("AUTH"), MeasureType::AUTH },
		{ USTR("LIST"), MeasureType::LIST },
		{ USTR("PHY"), MeasureType::PHY },
		{ USTR("QUALITY"), MeasureType::QUALITY },
		{ USTR("TXRATE"), MeasureType::TXRATE },
		{ USTR("RXRATE"), MeasureType::RXRATE },
	};
	const MeasureType infoType = reader.ReadEnum<"WifiInfoType">(MeasureType::UNKNOWN, s_InfoTypes);

	if (infoType != m_Type)
	{
		changed = true;
	}
	m_Type = infoType;

	if (changed)
	{
		m_StatusString.clear();

		switch (infoType)
		{
		case MeasureType::SSID:
		case MeasureType::ENCRYPTION:
		case MeasureType::AUTH:
			m_MaxValue = 0.0;
			break;
		case MeasureType::QUALITY:
			m_MaxValue = 100.0;
			break;
		}
	}
}

void MeasureWifiStatus::UpdateValue()
{
	if (!s_Interface || m_Type == MeasureType::UNKNOWN)
	{
		m_Value = 0.0;
		return;
	}

	if (m_Type == MeasureType::LIST)
	{
		PWLAN_AVAILABLE_NETWORK_LIST pwnl = nullptr;
		DWORD dwErr =
			WlanGetAvailableNetworkList(s_Client, &s_Interface->InterfaceGuid, 0, nullptr, &pwnl);

		if (ERROR_SUCCESS != dwErr)
		{
			m_StatusString = USTR("Error");
		}
		else
		{
			// Size of network name can be up to 64 chars, set to 80 to add room for delimiters
			m_StatusString.clear();
			m_StatusString.reserve((size_t)m_ListMax * 80);

			UINT printed = 0;  // count of how many networks have been printed already

			// Check all items in WLAN NETWORK LIST
			for (size_t i = 0; i < pwnl->dwNumberOfItems ; ++i)
			{
				if (printed == m_ListMax) break;

				// SSID is in UCHAR, convert to WCHAR
				UString ssid = StringUtil::Widen(
					(LPCSTR)pwnl->Network[i].dot11Ssid.ucSSID, (int)pwnl->Network[i].dot11Ssid.uSSIDLength);

				// Prevent duplicates that result from profiles, check using SSID
				if (!ssid.empty() && ssid[0] && wcsstr(m_StatusString.c_str(), ssid.c_str()) == nullptr)
				{
					++printed;
					m_StatusString += ssid;
					if (m_ListStyle > 0)
					{
						if (m_ListStyle == 1 || m_ListStyle == 3 || m_ListStyle == 5 || m_ListStyle == 7)
						{
							// ADD PHY type
							m_StatusString += USTR(" @");
							m_StatusString += GetPHYString(pwnl->Network[i].dot11PhyTypes[0]);
						}
						if (m_ListStyle == 2 || m_ListStyle == 3 || m_ListStyle == 6 || m_ListStyle == 7)
						{
							// ADD cipher and authentication
							m_StatusString += USTR(" (");
							m_StatusString += GetCipherAlgorithmString(pwnl->Network[i].dot11DefaultCipherAlgorithm);
							m_StatusString += USTR(':');
							m_StatusString += GetAuthAlgorithmString(pwnl->Network[i].dot11DefaultAuthAlgorithm);
							m_StatusString += USTR(')');
						}
						if (m_ListStyle == 4 || m_ListStyle == 5 || m_ListStyle == 6 || m_ListStyle == 7)
						{
							// ADD signal quality
							WCHAR buffer[32] = { 0 };
							_snwprintf_s(buffer, _TRUNCATE, USTR("%lu"), (ULONG)pwnl->Network[i].wlanSignalQuality);

							m_StatusString += USTR(" [");
							m_StatusString += buffer;
							m_StatusString += USTR(']');
						}
					}
					m_StatusString += USTR('\n');
				}
			}

			WlanFreeMemory(pwnl);
		}
	}
	else
	{
		if (m_Type == MeasureType::PHY || m_Type == MeasureType::QUALITY || m_Type == MeasureType::TXRATE || m_Type == MeasureType::RXRATE)
		{
			RefreshConnectionQualityAttributes();
		}

		if (!s_ConnectionAttributes)
		{
			switch (m_Type)
			{
			case MeasureType::SSID:
			case MeasureType::PHY:
			case MeasureType::ENCRYPTION:
			case MeasureType::AUTH:
				m_StatusString = USTR("-1");
				break;

			case MeasureType::QUALITY:
			case MeasureType::TXRATE:
			case MeasureType::RXRATE:
				m_Value = 0.0;
				break;
			}
		}
		else
		{
			switch (m_Type)
			{
			case MeasureType::SSID:
				m_StatusString = StringUtil::Widen(
					(LPCSTR)s_ConnectionAttributes->wlanAssociationAttributes.dot11Ssid.ucSSID,
					(int)s_ConnectionAttributes->wlanAssociationAttributes.dot11Ssid.uSSIDLength);

				// If not connected yet add current status
				m_StatusString += GetInterfaceStateString(s_ConnectionAttributes->isState);
				break;

			case MeasureType::PHY:
				m_StatusString = GetPHYString(s_ConnectionAttributes->wlanAssociationAttributes.dot11PhyType);
				break;

			case MeasureType::ENCRYPTION:
				m_StatusString = GetCipherAlgorithmString(s_ConnectionAttributes->wlanSecurityAttributes.dot11CipherAlgorithm);
				break;

			case MeasureType::AUTH:
				m_StatusString = GetAuthAlgorithmString(s_ConnectionAttributes->wlanSecurityAttributes.dot11AuthAlgorithm);
				break;

			case MeasureType::QUALITY:
				m_Value = s_ConnectionAttributes->wlanAssociationAttributes.wlanSignalQuality;
				break;

			case MeasureType::TXRATE:
				m_Value = s_ConnectionAttributes->wlanAssociationAttributes.ulTxRate * 1000.0;
				break;

			case MeasureType::RXRATE:
				m_Value = s_ConnectionAttributes->wlanAssociationAttributes.ulRxRate * 1000.0;
				break;

			default:  // Invalid type
				m_StatusString.clear();
				break;
			}
		}
	}
}

std::optional<UStringView> MeasureWifiStatus::GetStringValue()
{
	if (!s_Interface) return std::nullopt;

	switch (m_Type)
	{
	case MeasureType::LIST:
	case MeasureType::SSID:
	case MeasureType::PHY:
	case MeasureType::ENCRYPTION:
	case MeasureType::AUTH:
		if (!m_StatusString.empty()) return CheckSubstitute(m_StatusString);
		return std::nullopt;

	default:
		return std::nullopt;
	}
}

void MeasureWifiStatus::FinalizeHandle()
{
	if (s_Client && s_NotificationsRegistered)
	{
		WlanRegisterNotification(s_Client, WLAN_NOTIFICATION_SOURCE_NONE, FALSE,
			nullptr, nullptr, nullptr, nullptr);
		s_NotificationsRegistered = false;
	}

	s_Interface = nullptr;

	FreeConnectionAttributes();

	if (s_InterfaceList)
	{
		WlanFreeMemory(s_InterfaceList);
		s_InterfaceList = nullptr;
	}

	if (s_Client)
	{
		WlanCloseHandle(s_Client, nullptr);
		s_Client = nullptr;
	}
}

void CALLBACK MeasureWifiStatus::WlanNotificationCallback(PWLAN_NOTIFICATION_DATA data, PVOID context)
{
	if (!data || data->NotificationSource != WLAN_NOTIFICATION_SOURCE_ACM) return;

	if (
		data->NotificationCode != wlan_notification_acm_connection_complete &&
		data->NotificationCode != wlan_notification_acm_connection_attempt_fail &&
		data->NotificationCode != wlan_notification_acm_disconnected)
	{
		return;
	}

	if (!s_Interface || !IsEqualGUID(data->InterfaceGuid, s_Interface->InterfaceGuid)) return;

	RefreshConnectionAttributes();
}

void MeasureWifiStatus::RefreshConnectionAttributes()
{
	FreeConnectionAttributes();

	if (!s_Client || !s_Interface) return;

	ULONG outSize = 0;
	DWORD result = WlanQueryInterface(s_Client, &s_Interface->InterfaceGuid, wlan_intf_opcode_current_connection,
		nullptr, &outSize, (void**)&s_ConnectionAttributes, nullptr);
	if (result != ERROR_SUCCESS)
	{
		FreeConnectionAttributes();
	}
}

void MeasureWifiStatus::RefreshConnectionQualityAttributes()
{
	if (!s_Client || !s_Interface) return;

	static ULONGLONG s_LastRefreshTickCount = 0;
	const ULONGLONG tickCount = GetTickCount64();
	const ULONGLONG refreshInterval = 1000; // ms
	if (tickCount < (s_LastRefreshTickCount + refreshInterval)) return;
	s_LastRefreshTickCount = tickCount;

	// On Windows 11 24H2+, using wlan_intf_opcode_current_connection triggers an entry in
	// the CapabilityAccessManager.db-wal database. See:
	// https://learn.microsoft.com/en-au/answers/questions/5856859/why-is-capability-access-manager-growing-1-9gb-day
	//
	// We try to use wlan_intf_opcode_realtime_connection_quality first in order to avoid
	// that issue.
	ULONG outSize = 0;
	WLAN_REALTIME_CONNECTION_QUALITY* connectionQuality = nullptr;
	DWORD result = WlanQueryInterface(s_Client, &s_Interface->InterfaceGuid, wlan_intf_opcode_realtime_connection_quality,
		nullptr, &outSize, (void**)&connectionQuality, nullptr);
	if (result == ERROR_SUCCESS && s_ConnectionAttributes)
	{
		s_ConnectionAttributes->wlanAssociationAttributes.dot11PhyType = connectionQuality->dot11PhyType;
		s_ConnectionAttributes->wlanAssociationAttributes.wlanSignalQuality = connectionQuality->ulLinkQuality;
		s_ConnectionAttributes->wlanAssociationAttributes.ulTxRate = connectionQuality->ulTxRate;
		s_ConnectionAttributes->wlanAssociationAttributes.ulRxRate = connectionQuality->ulRxRate;
		WlanFreeMemory(connectionQuality);
		connectionQuality = nullptr;
	}
	else
	{
		RefreshConnectionAttributes();
	}
}

void MeasureWifiStatus::FreeConnectionAttributes()
{
	if (s_ConnectionAttributes)
	{
		WlanFreeMemory(s_ConnectionAttributes);
		s_ConnectionAttributes = nullptr;
	}
}

const WCHAR* MeasureWifiStatus::GetCipherAlgorithmString(DOT11_CIPHER_ALGORITHM value)
{
	switch (value)
	{
	case DOT11_CIPHER_ALGO_NONE: return USTR("NONE");
	case DOT11_CIPHER_ALGO_WEP40: return USTR("WEP40");
	case DOT11_CIPHER_ALGO_TKIP: return USTR("TKIP");
	case DOT11_CIPHER_ALGO_CCMP: return USTR("AES");
	case DOT11_CIPHER_ALGO_WEP104: return USTR("WEP104");
	case DOT11_CIPHER_ALGO_BIP: return USTR("BIP");
	case DOT11_CIPHER_ALGO_GCMP: return USTR("GCMP");
	case DOT11_CIPHER_ALGO_WPA_USE_GROUP: return USTR("WPA-GROUP");
	case DOT11_CIPHER_ALGO_WEP: return USTR("WEP");
	default: return USTR("???");
	}
}

const WCHAR* MeasureWifiStatus::GetAuthAlgorithmString(DOT11_AUTH_ALGORITHM value)
{
	switch (value)
	{
	case DOT11_AUTH_ALGO_80211_OPEN: return USTR("Open");
	case DOT11_AUTH_ALGO_80211_SHARED_KEY: return USTR("Shared");
	case DOT11_AUTH_ALGO_WPA: return USTR("WPA-Enterprise");
	case DOT11_AUTH_ALGO_WPA_PSK: return USTR("WPA-Personal");
	case DOT11_AUTH_ALGO_WPA_NONE: return USTR("WPA-NONE");
	case DOT11_AUTH_ALGO_RSNA: return USTR("WPA2-Enterprise");
	case DOT11_AUTH_ALGO_RSNA_PSK: return USTR("WPA2-Personal");
	case DOT11_AUTH_ALGO_WPA3: return USTR("WPA3-Enterprise");
	case DOT11_AUTH_ALGO_WPA3_SAE: return USTR("WPA3-Personal");
	default: return USTR("???");
	}
}

const WCHAR* MeasureWifiStatus::GetInterfaceStateString(WLAN_INTERFACE_STATE value)
{
	switch (value)
	{
	case wlan_interface_state_connected: return USTR("");
	case wlan_interface_state_authenticating: return USTR("(authorizing...)");
	default: return USTR("(connecting...)");
	}
}

const WCHAR* MeasureWifiStatus::GetPHYString(DOT11_PHY_TYPE value)
{
	switch (value)
	{
	case dot11_phy_type_fhss: return USTR("FHSS");
	case dot11_phy_type_dsss: return USTR("DSSS");
	case dot11_phy_type_irbaseband: return USTR("IR-Band");
	case dot11_phy_type_ofdm: return USTR("802.11a");
	case dot11_phy_type_hrdsss: return USTR("802.11b");
	case dot11_phy_type_erp: return USTR("802.11g");
	case dot11_phy_type_ht: return USTR("802.11n");
	case dot11_phy_type_vht: return USTR("802.11ac");
	case dot11_phy_type_dmg: return USTR("802.11ad");
	case dot11_phy_type_he: return USTR("802.11ax");
	case dot11_phy_type_eht: return USTR("802.11be");
	default: return USTR("???");
	}
}

const WCHAR* MeasureWifiStatus::GetErrorString(DWORD value)
{
	switch (value)
	{
	case ERROR_INVALID_PARAMETER: return USTR("Invalid parameters");
	case ERROR_NOT_ENOUGH_MEMORY: return USTR("Not enough memory");
	case ERROR_REMOTE_SESSION_LIMIT_EXCEEDED: return USTR("Too many handles already issued");
	case ERROR_SERVICE_NOT_ACTIVE: return USTR("WLAN Auto Config (WLANSVC) service is not active");
	default: return USTR("Unknown error code");
	}
}
