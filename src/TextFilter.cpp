// SPDX-License-Identifier: MIT
#include "TextFilter.hpp"
#include <cerrno>
#include <vector>

int GrepFixed(
	std::istream &input,
	std::ostream &output,
	std::string_view pattern,
	const GrepOptions &options,
	FilterStats &stats,
	void (*tick)())
{
	stats = {};
	if (pattern.find('\n') != std::string_view::npos || pattern.find('\0') != std::string_view::npos)
		return EINVAL;
	if (!output)
		return EIO;
	if (pattern.size() > options.pattern_limit)
		return E2BIG;
	// A prefix table bounds search work linearly even for repeated-prefix input.
	std::vector<size_t> prefix(pattern.size());
	for (size_t i = 1, j = 0; i < pattern.size(); ++i)
	{
		while (j && pattern[i] != pattern[j])
			j = prefix[j - 1];
		if (pattern[i] == pattern[j])
			++j;
		prefix[i] = j;
	}
	auto matches = [&](const std::string &line)
	{
		if (pattern.empty())
			return true;
		size_t j = 0;
		for (char c : line)
		{
			while (j && c != pattern[j])
				j = prefix[j - 1];
			if (c == pattern[j])
				++j;
			if (j == pattern.size())
				return true;
		}
		return false;
	};
	std::string line;
	auto emit = [&]()
	{
		++stats.lines;
		if (matches(line))
		{
			++stats.matches;
			if (!options.label.empty())
				output << options.label << ':';
			if (options.numbers)
				output << stats.lines << ':';
			output << line << '\n';
		}
		line.clear();
		return output ? 0 : EIO;
	};
	uint64_t bytes = 0;
	char c;
	while (input.get(c))
	{
		if (!c)
			return EILSEQ;
		if (c == '\n')
		{
			const int error = emit();
			if (error)
				return error;
		}
		else
		{
			if (line.size() == options.line_limit)
				return E2BIG;
			line += c;
		}
		if (++bytes % 4096 == 0 && tick)
			tick();
	}
	if (input.bad() || (input.fail() && !input.eof()))
		return EIO;
	return line.empty() ? 0 : emit();
}
