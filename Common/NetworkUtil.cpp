// Copyright (c) Rainmeter Team. Source code licensed under GNU GPL v2 (see LICENSE file).

#include "StdAfx.h"
#include "NetworkUtil.h"

ULONG NetworkUtil::s_InterfaceCount = 0;
MIB_IF_TABLE2* NetworkUtil::s_InterfaceTable = nullptr;

void NetworkUtil::Initialize()
{
}

void NetworkUtil::Finalize()
{
	DisposeInterfaceTable();
}

bool NetworkUtil::UpdateInterfaceTable()
{
	static ULONGLONG s_LastUpdateTickCount = 0;
	const ULONGLONG updateInterval = 250; // ms

	ULONGLONG tickCount = GetTickCount64();
	if (tickCount >= (s_LastUpdateTickCount + updateInterval))
	{
		s_LastUpdateTickCount = tickCount;

		DisposeInterfaceTable();
		if (GetIfTable2(&s_InterfaceTable) == NO_ERROR)
		{
			s_InterfaceCount = s_InterfaceTable->NumEntries;
			return true;
		}
	}
	return false;
}

ULONG NetworkUtil::FindBestInterface(LPCWSTR interfaceName)
{
	if (s_InterfaceTable)
	{
		if (_wcsicmp(interfaceName, USTR("BEST")) == 0)
		{
			DWORD dwBestIndex = 0;
			if (NO_ERROR == GetBestInterface(INADDR_ANY, &dwBestIndex))
			{
				return dwBestIndex;
			}
		}
		else
		{
			auto findIndex = [&](bool useAlias) -> ULONG
			{
				ULONG firstMatch = ULONG_MAX;
				ULONG bestStatus = ULONG_MAX;
				ULONG bestConnected = ULONG_MAX;
				ULONG bestDisconnected = ULONG_MAX;
				MIB_IF_ROW2* table = s_InterfaceTable->Table;

				for (ULONG i = 0; i < s_InterfaceCount; ++i)
				{
					bool found = useAlias ?
						(_wcsicmp(interfaceName, table[i].Alias) == 0) :
						(_wcsicmp(interfaceName, table[i].Description) == 0);
					if (found)
					{
						if (firstMatch == ULONG_MAX)
						{
							firstMatch = table[i].InterfaceIndex;
						}

						bool isPresent = table[i].OperStatus != IfOperStatusNotPresent;
						bool isConnected = table[i].MediaConnectState == MediaConnectStateConnected;
						bool isDisconnected = table[i].MediaConnectState == MediaConnectStateDisconnected;

						if (isPresent && isConnected)
						{
							return table[i].InterfaceIndex;
						}

						if (isPresent) bestStatus = table[i].InterfaceIndex;
						if (isConnected) bestConnected = table[i].InterfaceIndex;
						if (isDisconnected) bestDisconnected = table[i].InterfaceIndex;
					}
				}

				if (bestConnected != ULONG_MAX)         return bestConnected;
				else if (bestStatus != ULONG_MAX)       return bestStatus;
				else if (bestDisconnected != ULONG_MAX) return bestDisconnected;
				else if (firstMatch != ULONG_MAX)       return firstMatch;

				return ULONG_MAX;
			};

			ULONG index = findIndex(false);			// Search for "Description" first
			if (index == ULONG_MAX)
			{
				index = findIndex(true);			// If no "Description" is matched, search for "Alias"
			}
			if (index != ULONG_MAX) return index;
		}
	}
	return 0;
}

ULONG NetworkUtil::GetIndexFromIfIndex(const ULONG ifIndex)
{
	if (s_InterfaceTable)
	{
		MIB_IF_ROW2* table = s_InterfaceTable->Table;
		for (ULONG i = 0; i < s_InterfaceCount; ++i)
		{
			if (ifIndex == table[i].InterfaceIndex)
			{
				return i;
			}
		}
	}
	return 0;
}

LPCWSTR NetworkUtil::GetInterfaceTypeString(const ULONG ifIndex)
{
	switch (ifIndex)
	{
	case IF_TYPE_ETHERNET_CSMACD:   return USTR("Ethernet");
	case IF_TYPE_FDDI:              return USTR("Fiber");
	case IF_TYPE_PPP:               return USTR("PPP");
	case IF_TYPE_SOFTWARE_LOOPBACK: return USTR("Loopback");
	case IF_TYPE_IEEE80211:         return USTR("Wireless");
	case IF_TYPE_TUNNEL:            return USTR("Tunnel");
	case IF_TYPE_IEEE1394:          return USTR("Firewire");
	case IF_TYPE_IEEE80216_WMAN:    return USTR("Mobile WiMax");
	case IF_TYPE_WWANPP:            return USTR("Mobile GSM");
	case IF_TYPE_WWANPP2:           return USTR("Mobile CDMA");
	}
	return USTR("Other");
}

LPCWSTR NetworkUtil::GetInterfaceMediaConnectionString(const NET_IF_MEDIA_CONNECT_STATE state)
{
	switch (state)
	{
	case MediaConnectStateConnected:    return USTR("Connected");
	case MediaConnectStateDisconnected: return USTR("Disconnected");
	}
	return USTR("Unknown");
}

LPCWSTR NetworkUtil::GetInterfaceOperStatusString(const IF_OPER_STATUS status)
{
	switch (status)
	{
	case IfOperStatusUp:             return USTR("Up");
	case IfOperStatusDown:           return USTR("Down");
	case IfOperStatusTesting:        return USTR("Testing");
	case IfOperStatusDormant:        return USTR("Dormant");
	case IfOperStatusNotPresent:     return USTR("Not Present");
	case IfOperStatusLowerLayerDown: return USTR("Lower Layer Down");
	}
	return USTR("Unknown");
}

void NetworkUtil::DisposeInterfaceTable()
{
	if (s_InterfaceTable)
	{
		FreeMibTable(s_InterfaceTable);
		s_InterfaceTable = nullptr;
	}
	s_InterfaceCount = 0;
}
