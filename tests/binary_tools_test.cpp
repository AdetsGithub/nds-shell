#include "BinaryTools.hpp"
#include <algorithm>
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
	// Compare binary inputs across block boundaries, including prefix/EOF cases.
	const std::string original(8193, '\0');
	auto compare = [](const std::string &a, const std::string &b)
	{
		std::istringstream left(a), right(b);
		BinaryTools::Comparison result;
		assert(BinaryTools::Compare(left, right, result) == 0);
		const auto mismatch = std::mismatch(a.begin(), a.end(), b.begin(), b.end());
		assert(result.equal == (a == b));
		assert(result.offset == static_cast<uint64_t>(mismatch.first - a.begin()));
	};
	compare("", "");
	compare("", original);
	compare(original, "");
	compare(original, original);
	for (size_t at : {0u, 4095u, 4096u, 8192u})
	{
		auto changed = original;
		changed[at] = '\xff';
		compare(original, changed);
		compare(changed, original);
		compare(original, original.substr(0, at));
		compare(original.substr(0, at), original);
	}
	input.clear();
	input.str("unreadable");
	input.setstate(std::ios::badbit);
	std::istringstream readable("unreadable");
	BinaryTools::Comparison result;
	assert(BinaryTools::Compare(input, readable, result) != 0 && !result.equal);
}
