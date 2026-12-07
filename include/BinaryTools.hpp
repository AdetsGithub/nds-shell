#pragma once
#include <cstddef>
#include <cstdint>
#include <istream>
#include <ostream>

namespace BinaryTools
{
struct Counts
{
	uint64_t lines = 0, words = 0, bytes = 0;
};
struct Comparison
{
	bool equal = false;
	// Zero-based first difference (including EOF), or total bytes when equal.
	uint64_t offset = 0;
};
int Compare(std::istream &left, std::istream &right, Comparison &result, void (*tick)() = nullptr);
int Hexdump(std::istream &input, std::ostream &output, uint64_t limit, void (*tick)() = nullptr);
int Strings(std::istream &input, std::ostream &output, size_t minimum, void (*tick)() = nullptr);
int Count(std::istream &input, Counts &counts, void (*tick)() = nullptr);
} // namespace BinaryTools
