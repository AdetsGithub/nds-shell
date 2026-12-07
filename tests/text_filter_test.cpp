#include "TextFilter.hpp"
#include <cassert>
#include <cerrno>
#include <random>
#include <sstream>

int main()
{
	std::istringstream input("heading\nstate=open\nstate=reset\nopen again");
	std::ostringstream output;
	FilterStats stats;
	GrepOptions options;
	options.numbers = true;
	assert(GrepFixed(input, output, "open", options, stats) == 0);
	assert(output.str() == "2:state=open\n4:open again\n" && stats.lines == 4 && stats.matches == 2);
	input.clear();
	input.str("\nlast");
	output.str("");
	options.label = "report";
	assert(GrepFixed(input, output, "", options, stats) == 0);
	assert(output.str() == "report:1:\nreport:2:last\n");
	input.clear();
	input.str(std::string("bad\0data\n", 9));
	output.str("");
	assert(GrepFixed(input, output, "data", options, stats) == EILSEQ);
	input.clear();
	input.str(std::string(16385, 'a'));
	output.str("");
	assert(GrepFixed(input, output, "z", options, stats) == E2BIG);
	assert(GrepFixed(input, output, std::string(4097, 'a'), options, stats) == E2BIG);
	assert(GrepFixed(input, output, "a\nb", options, stats) == EINVAL);
	options = {};
	std::mt19937 random(42);
	for (unsigned trial = 0; trial < 1000; ++trial)
	{
		std::string text(128, 'a'), pattern(8, 'a');
		for (char &c : text)
			c += random() % 3;
		for (char &c : pattern)
			c += random() % 3;
		input.clear();
		input.str(text);
		output.str("");
		assert(GrepFixed(input, output, pattern, options, stats) == 0);
		assert(stats.matches == (text.find(pattern) != std::string::npos));
	}
	input.clear();
	input.str("");
	output.str("");
	assert(GrepFixed(input, output, "", options, stats) == 0 && stats.lines == 0 && output.str().empty());
}
