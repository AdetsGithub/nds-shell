#pragma once
#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

namespace NetworkProbe
{
enum class State
{
	Open,
	Refused,
	Reset,
	Timeout,
	Cancelled,
	Error
};
struct Result
{
	State state = State::Error;
	int error = 0;
	uint32_t elapsed_ms = 0;
};
struct Hooks
{
	uint32_t (*milliseconds)();
	bool (*idle)();
};
struct Request
{
	std::string address;
	std::vector<uint16_t> ports;
	unsigned timeout_ms = 1500;
};
// Strict decimal dotted IPv4, with no DNS or service-name lookups.
int ParseIpv4(std::string_view text, uint32_t &network_address);
int ParseArguments(const std::vector<std::string> &arguments, Request &request);
// One TCP handshake only: no application payload, banner read, or retries.
Result Tcp(const std::string &address, unsigned port, unsigned timeout_ms, const Hooks &hooks);
const char *StateName(State state);
} // namespace NetworkProbe
