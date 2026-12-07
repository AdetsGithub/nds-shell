// Compile the real BlocksDS Wi-Fi command against a simulated asynchronous
// radio. The target AP appears late in the sweep, after a stable count plateau.
#include "Commands.hpp"
#include <cassert>
#include <cstring>
#include <dswifi9.h>
#include <sstream>

static int frames, disconnects, association = ASSOCSTATUS_ASSOCIATED;
static unsigned ip;
static bool connected;

void cothread_yield_irq(int)
{
	++frames;
}
void scanKeys()
{
}
unsigned keysDown()
{
	return 0;
}
int Wifi_DisconnectAP()
{
	++disconnects;
	association = ASSOCSTATUS_DISCONNECTED;
	ip = 0;
	return 0;
}
void Wifi_ScanModeFilter(int)
{
	assert(association == ASSOCSTATUS_DISCONNECTED);
	frames = 0;
}
int Wifi_GetNumAP()
{
	return frames < 180 ? 1 : 2;
}
int Wifi_GetAPData(int index, Wifi_AccessPoint *ap)
{
	const char *ssid = index == 0 ? "UnrelatedAP" : "DSi-Link";
	std::strcpy(ap->ssid, ssid);
	ap->ssid_len = std::strlen(ssid);
	ap->flags = WFLAG_APDATA_ACTIVE;
	ap->security_type = AP_SECURITY_WPA2;
	ap->rssi = -50;
	return WIFI_RETURN_OK;
}
const char *Wifi_ApSecurityTypeString(int)
{
	return "WPA2";
}
int Wifi_ConnectOpenAP(Wifi_AccessPoint *)
{
	assert(false);
	return -1;
}
int Wifi_ConnectSecureAP(Wifi_AccessPoint *ap, const void *, std::size_t)
{
	assert(std::string_view(ap->ssid, ap->ssid_len) == "DSi-Link");
	connected = true;
	association = ASSOCSTATUS_ASSOCIATED;
	ip = 1;
	return 0;
}
int Wifi_AssocStatus()
{
	return association;
}
void Wifi_AutoConnect()
{
	association = ASSOCSTATUS_ASSOCIATED;
	ip = 1;
}
unsigned Wifi_GetIP()
{
	return ip;
}

Shell::Shell(int index)
	: ostr{std::cout},
	  console{index}
{
}
Shell::~Shell() = default;
void CliPrompt::prepareForNextLine()
{
}
void CliPrompt::printFullPrompt(bool)
{
}
void CliPrompt::update()
{
	input = "test-only-key";
	_enterPressed = true;
}

int main()
{
	Shell shell{0};
	std::ostringstream out, err;
	std::istringstream in;
	const Env env;
	std::vector<std::string> args;
	Commands::Context ctx{out, err, in, args, env, shell};

	// A scan cache entry must never be presented as the connected SSID.
	args = {"wifi", "status"};
	Commands::wifi(ctx);
	assert(out.str().find("no IPv4") != std::string::npos);
	assert(out.str().find("UnrelatedAP") == std::string::npos);
	out.str("");
	ip = 1;
	Commands::wifi(ctx);
	assert(out.str().find("Connected!") != std::string::npos);
	assert(out.str().find("UnrelatedAP") == std::string::npos);

	out.str("");
	args = {"wifi", "scan"};
	Commands::wifi(ctx);
	assert(frames == 360 && disconnects == 1);
	assert(out.str().find("DSi-Link") != std::string::npos);

	// The connect command must also wait through that stable-count plateau.
	out.str("");
	args = {"wifi", "connect", "DSi-Link"};
	Commands::wifi(ctx);
	assert(frames == 361 && disconnects == 2 && connected);
	assert(err.str().empty());
	assert(out.str().find("connection successful") != std::string::npos);
}
