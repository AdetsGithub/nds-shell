// SPDX-License-Identifier: MIT
#include "NetworkProbe.hpp"
#include <cerrno>
#include <charconv>
#include <fcntl.h>
#include <netinet/in.h>
#include <sys/select.h>
#include <sys/socket.h>
#include <unistd.h>

namespace NetworkProbe
{
static bool Number(std::string_view text, unsigned &value)
{
	const auto parsed = std::from_chars(text.data(), text.data() + text.size(), value);
	return parsed.ec == std::errc{} && parsed.ptr == text.data() + text.size();
}
int ParseIpv4(std::string_view text, uint32_t &network_address)
{
	network_address = 0;
	uint32_t host = 0;
	for (unsigned part = 0; part < 4; ++part)
	{
		const auto dot = text.find('.');
		if ((part < 3 && dot == std::string_view::npos) || (part == 3 && dot != std::string_view::npos))
			return EINVAL;
		unsigned octet = 0;
		if (!Number(text.substr(0, dot), octet) || octet > 255)
			return EINVAL;
		host = (host << 8) | octet;
		if (part < 3)
			text.remove_prefix(dot + 1);
	}
	network_address = htonl(host);
	return 0;
}
int ParseArguments(const std::vector<std::string> &arguments, Request &request)
{
	request = {};
	size_t index = 1;
	if (arguments.size() > 1 && arguments[1] == "-t")
	{
		if (arguments.size() < 3 || !Number(arguments[2], request.timeout_ms))
			return EINVAL;
		index = 3;
	}
	if (!request.timeout_ms || request.timeout_ms > 5000 || arguments.size() < index + 2 ||
		arguments.size() > index + 17)
		return EINVAL;
	request.address = arguments[index++];
	uint32_t address;
	if (ParseIpv4(request.address, address))
		return EINVAL;
	for (; index < arguments.size(); ++index)
	{
		unsigned port;
		if (!Number(arguments[index], port) || !port || port > 65535)
			return EINVAL;
		request.ports.push_back(port);
	}
	return 0;
}
static State ErrorState(int error)
{
	if (error == ECONNREFUSED)
		return State::Refused;
	if (error == ECONNRESET)
		return State::Reset;
	if (error == ETIMEDOUT)
		return State::Timeout;
	return State::Error;
}
struct Socket
{
	int fd;
	~Socket()
	{
		if (fd < 0)
			return;
#if defined(__BLOCKSDS__) || defined(__NDS__) || defined(ARM9)
		closesocket(fd);
#else
		close(fd);
#endif
	}
};
Result Tcp(const std::string &address, unsigned port, unsigned timeout_ms, const Hooks &hooks)
{
	sockaddr_in target{};
	target.sin_family = AF_INET;
	uint32_t network_address = 0;
	if (ParseIpv4(address, network_address) || !port || port > 65535 || !timeout_ms || timeout_ms > 5000 ||
		!hooks.milliseconds || !hooks.idle)
		return {State::Error, EINVAL, 0};
	target.sin_addr.s_addr = network_address;
	target.sin_port = htons(port);
	const uint32_t start = hooks.milliseconds();
	auto result = [&](State state, int error = 0)
	{
		return Result{state, error, hooks.milliseconds() - start};
	};
	Socket socket{::socket(AF_INET, SOCK_STREAM, 0)};
	if (socket.fd < 0)
		return result(State::Error, errno);
	// FD_SET is only defined for descriptors within this range.
	if (socket.fd >= FD_SETSIZE)
		return result(State::Error, EMFILE);
	const int flags = fcntl(socket.fd, F_GETFL, 0);
	if (flags < 0 || fcntl(socket.fd, F_SETFL, flags | O_NONBLOCK) < 0)
		return result(State::Error, errno);
	if (!connect(socket.fd, reinterpret_cast<sockaddr *>(&target), sizeof target))
		return result(State::Open);
	if (errno != EINPROGRESS && errno != EWOULDBLOCK && errno != EALREADY)
	{
		const int error = errno;
		return result(ErrorState(error), error);
	}
	for (;;)
	{
		if (hooks.milliseconds() - start >= timeout_ms)
			return result(State::Timeout, ETIMEDOUT);
		fd_set writable, exceptional;
		FD_ZERO(&writable);
		FD_ZERO(&exceptional);
		FD_SET(socket.fd, &writable);
		FD_SET(socket.fd, &exceptional);
		timeval timeout{};
		const int ready = select(socket.fd + 1, nullptr, &writable, &exceptional, &timeout);
		if (ready < 0 && errno != EINTR)
			return result(State::Error, errno);
		if (ready > 0)
		{
			int error = 0;
			socklen_t size = sizeof error;
			if (getsockopt(socket.fd, SOL_SOCKET, SO_ERROR, &error, &size))
				return result(State::Error, errno);
			return result(error ? ErrorState(error) : State::Open, error);
		}
		if (!hooks.idle())
			return result(State::Cancelled, ECANCELED);
	}
}
const char *StateName(State state)
{
	switch (state)
	{
	case State::Open:
		return "open";
	case State::Refused:
		return "refused";
	case State::Reset:
		return "reset";
	case State::Timeout:
		return "timeout";
	case State::Cancelled:
		return "cancelled";
	default:
		return "error";
	}
}
} // namespace NetworkProbe
