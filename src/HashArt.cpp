// SPDX-License-Identifier: MIT
#include "HashArt.hpp"
#include <algorithm>
#include <array>

static int Nibble(char c)
{
	if (c >= '0' && c <= '9')
		return c - '0';
	if (c >= 'a' && c <= 'f')
		return c - 'a' + 10;
	if (c >= 'A' && c <= 'F')
		return c - 'A' + 10;
	return -1;
}
bool DrawHashArt(std::string_view sha256, std::ostream &output)
{
	if (sha256.size() != 64)
		return false;
	std::array<unsigned char, 32> digest{};
	for (size_t i = 0; i < digest.size(); ++i)
	{
		const int high = Nibble(sha256[i * 2]), low = Nibble(sha256[i * 2 + 1]);
		if (high < 0 || low < 0)
			return false;
		digest[i] = (high << 4) | low;
	}
	unsigned short cells[9][17]{};
	int x = 8, y = 4;
	for (auto byte : digest)
		for (unsigned i = 0; i < 4; ++i, byte >>= 2)
		{
			x = std::clamp(x + ((byte & 1) ? 1 : -1), 0, 16);
			y = std::clamp(y + ((byte & 2) ? 1 : -1), 0, 8);
			++cells[y][x];
		}
	constexpr char symbols[] = " .o+=*BOX@%&#/^";
	output << "+-----------------+\n";
	for (int row = 0; row < 9; ++row)
	{
		output << '|';
		for (int col = 0; col < 17; ++col)
			if (col == x && row == y)
				output << 'E';
			else if (col == 8 && row == 4)
				output << 'S';
			else
				output << symbols[std::min<unsigned>(cells[row][col], 14)];
		output << "|\n";
	}
	output << "+-----------------+\n";
	return bool(output);
}
