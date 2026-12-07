#include "BinaryTools.hpp"
#include <cassert>
#include <sstream>
int main()
{
	const std::string data("\0AB\xffhello\nworld!\0xyz", 21);
	std::istringstream input(data);
	std::ostringstream output;
	assert(BinaryTools::Strings(input, output, 4) == 0);
	assert(output.str() == "hello\nworld!\n");
	input.clear();
	input.seekg(0);
	output.str("");
	assert(BinaryTools::Hexdump(input, output, 4) == 0);
	assert(output.str().find("00000000  00 41 42 ff") == 0);
	assert(output.str().find("|.AB.|") != std::string::npos);
	output << 16;
	assert(output.str().ends_with("16")); // Formatting state restored.
	input.clear();
	input.str("one two\nthree\t\n");
	BinaryTools::Counts counts;
	assert(BinaryTools::Count(input, counts) == 0);
	assert(counts.lines == 2 && counts.words == 3 && counts.bytes == 15);
	input.clear();
	input.str("");
	output.str("");
	assert(BinaryTools::Strings(input, output, 0) != 0);
	assert(BinaryTools::Strings(input, output, 257) != 0);
	assert(BinaryTools::Strings(input, output, 4) == 0);
	assert(output.str().empty());
	input.clear();
	input.str(std::string(200000, 'A'));
	output.str("");
	assert(BinaryTools::Strings(input, output, 4) == 0);
	assert(output.str().size() == 200001);
}
