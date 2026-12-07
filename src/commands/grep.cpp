// SPDX-License-Identifier: MIT
#include "Commands.hpp"
#include "Development.hpp"
#include "TextFilter.hpp"
#include <cstring>
#include <fstream>
namespace Commands
{
void grep(const Context &ctx)
{
	bool fixed = false, numbers = false;
	size_t index = 1;
	for (; index < ctx.args.size(); ++index)
	{
		const auto &arg = ctx.args[index];
		if (arg == "--")
		{
			++index;
			break;
		}
		if (arg == "-F")
			fixed = true;
		else if (arg == "-n")
			numbers = true;
		else if (arg.starts_with('-'))
		{
			ctx.err << "usage: grep -F [-n] [--] <literal> [files...]\n";
			return;
		}
		else
			break;
	}
	if (!fixed || index == ctx.args.size())
	{
		ctx.err << "usage: grep -F [-n] [--] <literal> [files...]\n";
		return;
	}
	const auto &pattern = ctx.args[index++];
	const size_t files = ctx.args.size() - index;
	auto filter = [&](std::istream &input, const std::string &label)
	{
		GrepOptions options;
		options.numbers = numbers;
		if (files > 1)
			options.label = label;
		FilterStats stats;
		const int error = GrepFixed(input, ctx.out, pattern, options, stats, DevelopmentTick);
		if (error)
			ctx.err << "grep: " << label << ": " << std::strerror(error) << " (filter incomplete)\n";
	};
	if (!files)
	{
		if (&ctx.in == &std::cin)
		{
			ctx.err << "grep: provide a file or input redirection\n";
			return;
		}
		filter(ctx.in, "(standard input)");
		return;
	}
	for (; index < ctx.args.size(); ++index)
	{
		if (ctx.args[index] == "-")
		{
			if (&ctx.in == &std::cin)
				ctx.err << "grep: input redirection required for '-'\n";
			else
				filter(ctx.in, "(standard input)");
			continue;
		}
		if (!Shell::fsInitialized())
		{
			ctx.err << "grep: fs not initialized\n";
			return;
		}
		std::ifstream input(ctx.args[index], std::ios::binary);
		if (!input)
		{
			ctx.err << "grep: cannot open " << ctx.args[index] << '\n';
			continue;
		}
		filter(input, ctx.args[index]);
	}
}
} // namespace Commands
