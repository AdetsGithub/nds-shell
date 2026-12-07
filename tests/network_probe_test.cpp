#include "NetworkProbe.hpp"
#include <cassert>
#include <cerrno>
#include <chrono>
#include <netinet/in.h>
#include <sys/select.h>
#include <sys/socket.h>
#include <unistd.h>

static bool simulate = false, cancel = false;
static uint32_t fake_time = 0;
static int simulated_error = EINPROGRESS;
static uint32_t Now()
{
	if (simulate)
		return fake_time;
	return std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now().time_since_epoch())
		.count();
}
static bool Idle()
{
	if (simulate)
		fake_time += 10;
	else
		usleep(1000);
	return !cancel;
}
extern "C" int __real_connect(int, const sockaddr *, socklen_t);
extern "C" int __wrap_connect(int fd, const sockaddr *address, socklen_t length)
{
	if (simulate)
	{
		errno = simulated_error;
		return -1;
	}
	return __real_connect(fd, address, length);
}
extern "C" int __real_select(int, fd_set *, fd_set *, fd_set *, timeval *);
extern "C" int __wrap_select(int n, fd_set *readable, fd_set *writable, fd_set *errors, timeval *timeout)
{
	if (simulate)
		return 0;
	return __real_select(n, readable, writable, errors, timeout);
}
int main()
{
	using namespace NetworkProbe;
	uint32_t address;
	assert(ParseIpv4("127.0.0.1", address) == 0 && address == htonl(0x7f000001));
	assert(ParseIpv4("010.042.000.001", address) == 0 && address == htonl(0x0a2a0001));
	for (const char *invalid :
		 {"1.2.3", "1.2.3.4.5", "256.0.0.1", "127..0.1", "localhost", " 1.2.3.4", "1.2.3.4 ", "-1.2.3.4", "1.2.3.4:80"})
		assert(ParseIpv4(invalid, address) != 0);
	Request request;
	assert(ParseArguments({"netcheck", "-t", "250", "127.0.0.1", "22", "8001"}, request) == 0);
	assert(request.timeout_ms == 250 && request.ports.size() == 2 && request.ports[1] == 8001);
	assert(ParseArguments({"netcheck", "localhost", "22"}, request) != 0);
	assert(ParseArguments({"netcheck", "127.0.0.1", "0"}, request) != 0);
	assert(ParseArguments({"netcheck", "-t", "5001", "127.0.0.1", "80"}, request) != 0);
	assert(ParseArguments({"netcheck", "127.0.0.1", "65536"}, request) != 0);
	assert(ParseArguments({"netcheck", "127.0.0.1", "22-80"}, request) != 0);
	int fd = socket(AF_INET, SOCK_STREAM, 0);
	assert(fd >= 0);
	sockaddr_in local{};
	local.sin_family = AF_INET;
	local.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
	assert(bind(fd, reinterpret_cast<sockaddr *>(&local), sizeof local) == 0);
	socklen_t size = sizeof local;
	assert(getsockname(fd, reinterpret_cast<sockaddr *>(&local), &size) == 0);
	const unsigned port = ntohs(local.sin_port);
	Hooks hooks{Now, Idle};
	auto refused = Tcp("127.0.0.1", port, 500, hooks);
	assert(refused.state == State::Refused && refused.error == ECONNREFUSED);
	assert(listen(fd, 1) == 0);
	auto open = Tcp("127.0.0.1", port, 500, hooks);
	assert(open.state == State::Open && open.error == 0);
	const int client = accept(fd, nullptr, nullptr);
	assert(client >= 0);
	char byte;
	assert(recv(client, &byte, 1, 0) == 0); // Handshake only; no application bytes sent.
	close(client);
	close(fd);
	simulate = true;
	fake_time = 0xfffffff0; // Deadline arithmetic must tolerate counter wrap.
	auto timeout = Tcp("127.0.0.1", port, 50, hooks);
	assert(timeout.state == State::Timeout && timeout.elapsed_ms == 50);
	cancel = true;
	auto cancelled = Tcp("127.0.0.1", port, 50, hooks);
	assert(cancelled.state == State::Cancelled);
	assert(Tcp("127.0.0.1", 0, 50, hooks).error == EINVAL);
	simulated_error = ECONNRESET;
	const auto reset = Tcp("127.0.0.1", port, 50, hooks);
	assert(reset.state == State::Reset && reset.error == ECONNRESET);
	assert(std::string(StateName(reset.state)) == "reset");
}
