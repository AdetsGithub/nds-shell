#pragma once
#include <cstddef>
#include <nds.h>
enum
{
	ASSOCSTATUS_DISCONNECTED,
	ASSOCSTATUS_SEARCHING,
	ASSOCSTATUS_AUTHENTICATING,
	ASSOCSTATUS_ASSOCIATING,
	ASSOCSTATUS_ACQUIRINGDHCP,
	ASSOCSTATUS_ASSOCIATED,
	ASSOCSTATUS_CANNOTCONNECT
};
enum
{
	AP_SECURITY_OPEN,
	AP_SECURITY_WEP,
	AP_SECURITY_WPA2
};
constexpr int WSCAN_LIST_AP_ALL = 3;
constexpr int WIFI_RETURN_OK = 0;
constexpr unsigned WFLAG_APDATA_ACTIVE = 0x8000;
struct Wifi_AccessPoint
{
	char ssid[33]{};
	u8 ssid_len{};
	s16 rssi{};
	unsigned flags{};
	int security_type{};
};
int Wifi_DisconnectAP();
void Wifi_ScanModeFilter(int);
int Wifi_GetNumAP();
int Wifi_GetAPData(int, Wifi_AccessPoint *);
const char *Wifi_ApSecurityTypeString(int);
int Wifi_ConnectOpenAP(Wifi_AccessPoint *);
int Wifi_ConnectSecureAP(Wifi_AccessPoint *, const void *, std::size_t);
int Wifi_AssocStatus();
void Wifi_AutoConnect();
unsigned Wifi_GetIP();
