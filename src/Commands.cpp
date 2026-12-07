#include "Commands.hpp"
#include "FilesystemCommands.hpp"
#include "NetUtils.hpp"
#include "Shell.hpp"
#include "Storage.hpp"

#include <dswifi9.h>
#include <nds.h>
#ifndef __BLOCKSDS__
	#include <wfc.h>
#endif

#include <fcntl.h>
#include <netdb.h>
#include <netinet/in.h>
#include <sys/select.h>
#include <sys/socket.h>

#include <cstring>
#include <filesystem>
#include <fstream>

namespace fs = std::filesystem;

#ifndef __BLOCKSDS__
	#include <sys/iosupport.h>

// from newlib:libgloss/libsysbase/iosupport.c
extern const devoptab_t dotab_stdnull;
#endif

namespace Commands
{

std::string Context::GetEnv(const std::string &key, const std::string &_default) const
{
	if (const auto itr = env.find(key); itr != env.cend())
		return itr->second;
	return _default;
}

void echo(const Context &ctx)
{
	// TODO: add -e flag
	for (auto itr = ctx.args.cbegin() + 1; itr < ctx.args.cend(); ++itr)
		ctx.out << *itr << ' ';
	ctx.out << '\n';
}

void dns(const Context &ctx)
{
	if (ctx.args.size() == 1)
	{
		ctx.err << "args: <hostname>\n";
		return;
	}

	const auto host = gethostbyname(ctx.args[1].c_str());
	if (!host)
	{
		ctx.err << "\e[91mdns: gethostbyname: " << strerror(errno) << "\e[39m";
		return;
	}

	ctx.out << *(in_addr *)host->h_addr_list[0] << '\n';
}

void ip(const Context &ctx)
{
	ctx.out << (in_addr)Wifi_GetIP() << '\n';
}

void ipinfo(const Context &ctx)
{
	in_addr gateway, subnetMask, dns1, dns2;
	Wifi_GetIPInfo(&gateway, &subnetMask, &dns1, &dns2);

	ctx.out << "IP:          " << (in_addr)Wifi_GetIP() << '\n'
			<< "Gateway:     " << gateway << '\n'
			<< "Subnet Mask: " << subnetMask << '\n'
			<< "DNS 1:       " << dns1 << '\n'
			<< "DNS 2:       " << dns2 << '\n';
}

void source(const Context &ctx)
{
	if (!Shell::fsInitialized())
	{
		ctx.err << "\e[91mshell: fs not initialized\e[39m\n";
		return;
	}

	if (ctx.args.size() < 2)
	{
		ctx.err << "args: <filepath>\n";
		return;
	}

	ctx.shell.SourceFile(ctx.args[1]);
}

void env(const Context &ctx)
{
	for (const auto &[k, v] : ctx.env)
		ctx.out << k << '=' << v << '\n';
}

void unset(const Context &ctx)
{
	if (ctx.args.size() < 2)
	{
		ctx.err << "args: <envkey>\n";
		return;
	}

	ctx.shell.UnsetEnv(ctx.args[1]);
}

void history(const Context &ctx)
{
	if (ctx.args.size() == 2 && ctx.args[1] == "-c")
	{
		ctx.shell.ClearLineHistory();
		if (Shell::fsInitialized())
		{
			std::error_code ec;
			if (!fs::remove(std::string{FilesystemRoot()} + ".ndsh_history", ec))
				ctx.err << "\e[91mhistory: failed to remove '.ndsh_history': " << ec.message() << "\e[39m\n";
		}
		return;
	}

	for (const auto &line : ctx.shell.GetLineHistory())
		ctx.out << line << '\n';
}

#ifndef __BLOCKSDS__
void devices(const Context &ctx)
{
	for (int i = 0; i < STD_MAX; ++i)
	{
		const auto dev = devoptab_list[i];
		if (!dev || dev == &dotab_stdnull)
			continue;
		ctx.out << i << ':' << dev->name << ' ';
	}
	ctx.out << '\n';
}
#endif

void exit(const Context &ctx)
{
	ctx.shell.SetShouldExit();
}

void poweroff(const Context &ctx)
{
#ifdef __BLOCKSDS__
	systemShutDown();
#else
	pmPrepareToReset();
#endif
}

void isdsimode(const Context &ctx)
{
	ctx.out << (isDSiMode() ? "yes" : "no") << '\n';
}

void help(const Context &);

const Map MAP{
	{"help", help},
	{"sha256sum", sha256sum},
	{"fingerprint", fingerprint},
	{"hexdump", hexdump},
	{"strings", strings},
	{"wc", wc},
#ifdef NDSH_DEV_AGENT
	{"run", run},
	{"play", play},
	{"games", games},
	{"gba", gba},
	{"rominfo", rominfo},
#endif
	{"echo", echo},
	{"cd", cd},
	{"ls", ls},
	{"find", find},
	{"grep", grep},
	{"cmp", cmp},
	{"cat", cat},
	{"rm", rm},
	{"dns", dns},
	{"wifi", wifi},
	{"ip", ip},
	{"ipinfo", ipinfo},
	{"tcp", tcp},
	{"netcheck", netcheck},
#ifdef NDSH_CURL
	{"curl", curl},
#endif
	{"pwd", pwd},
	{"env", env},
	{"rename", rename},
	{"mv", rename},
	{"mkdir", mkdir},
	{"cp", cp},
	{"clear",
	 [](auto &ctx)
	 {
		 ctx.out << "\e[2J";
	 }},
	{"unset", unset},
	{"history", history},
#ifndef __BLOCKSDS__
	{"devices", devices},
#endif
	{"exit", exit},
#ifdef NDSH_SOL2
	{"lua", lua},
#endif
	{"source", source},
	{"poweroff", poweroff},
#ifdef NDSH_LIBSSH2
	{"ssh", ssh},
#endif
#ifdef NDSH_LIBTELNET
	{"telnet", telnet},
#endif
	{"isdsimode", isdsimode},
#ifdef NDSH_CURL
	{"ws", ws}
#endif
};

void help(const Context &ctx)
{
	auto num_commands = MAP.size();
	ctx.out << num_commands << " commands available:\n";
	auto itr = MAP.cbegin();
	for (; num_commands > 1; --num_commands)
		ctx.out << (itr++)->first << ' ';
	ctx.out << itr->first << '\n';
}

} // namespace Commands
