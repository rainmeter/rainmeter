# Rainmeter update feeds

Rainmeter 4.5.27 introduced a separate update feed for installations that can upgrade to Rainmeter 5.0. The installed Rainmeter executable must be **64-bit** and Windows must report version **10.0.18362** (Windows 10 version 1903) or later. A 32-bit copy of Rainmeter on 64-bit Windows uses the fallback feed, as does a client that cannot determine the Windows version.

| Installed Rainmeter | Eligible for 5.0 | Fallback |
| --- | --- | --- |
| 4.5.27 | `status-v5-capable.json` | `status.json` |
| 4.5.28 | `status-v5-capable.json` | `status-v4.json` |

Earlier JSON-based clients use `status.json`. Very old clients use `v4` or `release`. Rainmeter 5.0 uses `v5.ini`.

Keep `status.json`, `status-v4.json`, `v4` and `release` on the last compatible 4.5 release. These feeds reach installations that cannot run Rainmeter 5.0.
