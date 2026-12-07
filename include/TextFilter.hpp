#pragma once
#include <cstddef>
#include <cstdint>
#include <istream>
#include <ostream>
#include <string>
#include <string_view>

struct GrepOptions
{
	bool numbers = false;
	std::string label;
	size_t line_limit = 16384, pattern_limit = 4096;
};
struct FilterStats
{
	uint64_t lines = 0, matches = 0;
};
// Literal byte matching on bounded text lines. NUL/binary input is rejected.
// Unterminated matching lines receive a newline, like grep. Returns positive errno.
int GrepFixed(
	std::istream &input,
	std::ostream &output,
	std::string_view pattern,
	const GrepOptions &options,
	FilterStats &stats,
	void (*tick)() = nullptr);
