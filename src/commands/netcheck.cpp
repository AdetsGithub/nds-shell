// SPDX-License-Identifier: MIT
#include "Commands.hpp"
#include "Development.hpp"
#include "Monotonic.hpp"
#include "NetworkProbe.hpp"
#include <nds.h>

namespace Commands
{
static bool ProbeIdle()
{
	DevelopmentTick();
	scanKeys();
	if (keysDown() & KEY_B)
		return false;
	swiWaitForVBlank();
	return pmMainLoop();
}
void netcheck(const Context &ctx)
{
	NetworkProbe::Request request;
	if (NetworkProbe::ParseArguments(ctx.args, request))
	{
		ctx.err << "usage: netcheck [-t 1..5000ms] <IPv4> <port...> (1-16 ports)\n";
		return;
	}
	const NetworkProbe::Hooks hooks{MonotonicMilliseconds, ProbeIdle};
	ctx.out << "address\tport\tstate\tms\terrno\n";
	for (auto port : request.ports)
	{
		const auto result = NetworkProbe::Tcp(request.address, port, request.timeout_ms, hooks);
		ctx.out << request.address << '\t' << port << '\t' << NetworkProbe::StateName(result.state) << '\t'
				<< result.elapsed_ms << '\t' << result.error << '\n';
		if (result.state == NetworkProbe::State::Cancelled)
			break;
	}
}
} // namespace Commands
