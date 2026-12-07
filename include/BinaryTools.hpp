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
int Hexdump(std::istream &input, std::ostream &output, uint64_t limit, void (*tick)() = nullptr);
int Strings(std::istream &input, std::ostream &output, size_t minimum, void (*tick)() = nullptr);
int Count(std::istream &input, Counts &counts, void (*tick)() = nullptr);
} // namespace BinaryTools
