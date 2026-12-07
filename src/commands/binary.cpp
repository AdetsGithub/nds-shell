// SPDX-License-Identifier: MIT
#include "BinaryTools.hpp"
#include "Commands.hpp"
#include "Development.hpp"
#include <charconv>
#include <cstring>
#include <fstream>

namespace Commands
{
static bool Number(const std::string &text, uint64_t &value)
{
	const auto result = std::from_chars(text.data(), text.data() + text.size(), value);
	return result.ec == std::errc{} && result.ptr == text.data() + text.size();
}
static void Inspect(const Context &ctx, bool strings_mode)
{
	if (!Shell::fsInitialized())
	{
		ctx.err << "fs not initialized\n";
		return;
	}
	uint64_t limit = strings_mode ? 4 : 256;
	size_t path = 1;
	if (ctx.args.size() > 1 && ctx.args[1] == "-n")
	{
		if (ctx.args.size() < 4 || !Number(ctx.args[2], limit))
		{
			ctx.err << "invalid -n count\n";
			return;
		}
		path = 3;
	}
	if (ctx.args.size() != path + 1 || (strings_mode && (!limit || limit > 256)))
	{
		ctx.err << "usage: " << ctx.args[0] << " [-n count] <file>\n";
		return;
	}
	std::ifstream input(ctx.args[path], std::ios::binary);
	if (!input)
	{
		ctx.err << ctx.args[0] << ": cannot open file\n";
		return;
	}
	const int error = strings_mode ? BinaryTools::Strings(input, ctx.out, limit, DevelopmentTick)
								   : BinaryTools::Hexdump(input, ctx.out, limit, DevelopmentTick);
	if (error)
		ctx.err << ctx.args[0] << ": " << std::strerror(error) << '\n';
}
void hexdump(const Context &ctx)
{
	Inspect(ctx, false);
}
void strings(const Context &ctx)
{
	Inspect(ctx, true);
}
void wc(const Context &ctx)
{
	if (!Shell::fsInitialized())
	{
		ctx.err << "wc: fs not initialized\n";
		return;
	}
	if (ctx.args.size() < 2)
	{
		ctx.err << "usage: wc <files...>\n";
		return;
	}
	for (size_t i = 1; i < ctx.args.size(); ++i)
	{
		std::ifstream input(ctx.args[i], std::ios::binary);
		if (!input)
		{
			ctx.err << "wc: cannot open " << ctx.args[i] << '\n';
			continue;
		}
		BinaryTools::Counts counts;
		const int error = BinaryTools::Count(input, counts, DevelopmentTick);
		if (error)
			ctx.err << "wc: " << std::strerror(error) << '\n';
		else
			ctx.out << counts.lines << ' ' << counts.words << ' ' << counts.bytes << ' ' << ctx.args[i] << '\n';
	}
}
} // namespace Commands
