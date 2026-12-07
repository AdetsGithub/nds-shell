// SPDX-License-Identifier: MIT
#include "BinaryTools.hpp"
#include <algorithm>
#include <cerrno>
#include <iomanip>
#include <string>

namespace BinaryTools
{
int Compare(std::istream &left, std::istream &right, Comparison &result, void (*tick)())
{
	result = {};
	char a[4096], b[4096];
	for (;;)
	{
		left.read(a, sizeof a);
		right.read(b, sizeof b);
		if (left.bad() || right.bad() || (left.fail() && !left.eof()) || (right.fail() && !right.eof()))
			return EIO;
		const auto count = std::min(left.gcount(), right.gcount());
		if (tick)
			tick();
		for (std::streamsize i = 0; i < count; ++i)
		{
			if (a[i] != b[i])
				return 0;
			++result.offset;
		}
		if (left.gcount() != right.gcount())
			return 0;
		if (left.eof() && right.eof())
		{
			result.equal = true;
			return 0;
		}
	}
}
int Hexdump(std::istream &input, std::ostream &output, uint64_t limit, void (*tick)())
{
	const auto flags = output.flags();
	const auto fill = output.fill();
	uint64_t offset = 0;
	unsigned char bytes[16];
	while (offset < limit)
	{
		const size_t wanted = limit - offset < 16 ? limit - offset : 16;
		input.read(reinterpret_cast<char *>(bytes), wanted);
		const size_t n = input.gcount();
		if (!n)
			break;
		output << std::hex << std::setfill('0') << std::setw(8) << offset << "  ";
		for (size_t i = 0; i < 16; ++i)
		{
			if (i < n)
				output << std::setw(2) << unsigned(bytes[i]) << ' ';
			else
				output << "   ";
			if (i == 7)
				output << ' ';
		}
		output << " |";
		for (size_t i = 0; i < n; ++i)
			output << (bytes[i] >= 32 && bytes[i] <= 126 ? char(bytes[i]) : '.');
		output << "|\n";
		offset += n;
		if (tick)
			tick();
		if (!output)
			break;
	}
	output.flags(flags);
	output.fill(fill);
	return (input.bad() || (!input.eof() && input.fail()) || !output) ? EIO : 0;
}
int Strings(std::istream &input, std::ostream &output, size_t minimum, void (*tick)())
{
	if (!minimum || minimum > 256)
		return EINVAL;
	std::string prefix;
	bool emitting = false;
	uint64_t bytes = 0;
	char ch;
	while (input.get(ch))
	{
		const unsigned char c = ch;
		if (c >= 32 && c <= 126)
		{
			if (emitting)
				output.put(ch);
			else
			{
				prefix += ch;
				if (prefix.size() == minimum)
				{
					output << prefix;
					prefix.clear();
					emitting = true;
				}
			}
		}
		else
		{
			if (emitting)
				output.put('\n');
			prefix.clear();
			emitting = false;
		}
		if (++bytes % 4096 == 0 && tick)
			tick();
		if (!output)
			return EIO;
	}
	if (emitting)
		output.put('\n');
	return input.bad() || !output ? EIO : 0;
}
int Count(std::istream &input, Counts &counts, void (*tick)())
{
	counts = {};
	bool in_word = false;
	char ch;
	while (input.get(ch))
	{
		++counts.bytes;
		counts.lines += ch == '\n';
		const bool space = ch == ' ' || ch == '\t' || ch == '\r' || ch == '\n' || ch == '\v' || ch == '\f';
		if (!space && !in_word)
			++counts.words;
		in_word = !space;
		if (counts.bytes % 4096 == 0 && tick)
			tick();
	}
	return input.bad() ? EIO : 0;
}
} // namespace BinaryTools
