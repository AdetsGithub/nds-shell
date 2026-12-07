#include "HashArt.hpp"
#include <algorithm>
#include <cassert>
#include <sstream>
int main()
{
	std::ostringstream output;
	assert(!DrawHashArt("invalid", output));
	assert(output.str().empty());
	assert(!DrawHashArt(std::string(64, 'z'), output));
	assert(output.str().empty());
	assert(DrawHashArt(std::string(64, '0'), output));
	const auto zero = output.str();
	assert(zero.starts_with("+-----------------+\n|E....            |\n"));
	assert(std::count(zero.begin(), zero.end(), '\n') == 11);
	assert(std::count(zero.begin(), zero.end(), 'S') == 1);
	assert(std::count(zero.begin(), zero.end(), 'E') == 1);
	output.str("");
	assert(DrawHashArt(std::string(64, 'f'), output));
	assert(output.str() != zero);
	const auto lower = output.str();
	output.str("");
	assert(DrawHashArt(std::string(64, 'F'), output));
	assert(output.str() == lower);
}
