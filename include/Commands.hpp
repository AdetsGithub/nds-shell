#pragma once

#include "Shell.hpp"

#include <string>
#include <unordered_map>
#include <vector>

using Env = std::unordered_map<std::string, std::string>;

namespace Commands
{

struct Context
{
	std::ostream &out, &err;
	std::istream &in;
	const std::vector<std::string> &args;
	const Env &env;
	Shell &shell;

	std::string GetEnv(const std::string &key, const std::string &_default = "") const;
};

// these are defined in commands/*.cpp
void wifi(const Context &);
void find(const Context &);
void grep(const Context &);
void cmp(const Context &);
void netcheck(const Context &);
void sha256sum(const Context &);
void fingerprint(const Context &);
void hexdump(const Context &);
void strings(const Context &);
void wc(const Context &);
#ifdef NDSH_DEV_AGENT
void run(const Context &);
void play(const Context &);
void games(const Context &);
void gba(const Context &);
void rominfo(const Context &);
#endif
#ifdef NDSH_CURL
void curl(const Context &);
#endif
void tcp(const Context &);
void lua(const Context &);
void ssh(const Context &);
void telnet(const Context &);
void ws(const Context &ctx);

// the smaller commands are defined in Commands.cpp
using Fn = void (*)(const Context &);
using Map = std::unordered_map<std::string, Fn>;
extern const Map MAP;

} // namespace Commands
