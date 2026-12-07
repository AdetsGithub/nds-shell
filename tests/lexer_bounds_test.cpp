#include "Lexer.hpp"
#include <cassert>
#include <iostream>
#include <sstream>
#include <string_view>

static bool LexBounded(std::string_view text, std::vector<Token> &tokens)
{
	// Exact-size allocation: no trailing NUL may be read as part of the view.
	const std::vector<char> bytes(text.begin(), text.end());
	return LexLine(tokens, std::string_view(bytes.empty() ? "" : bytes.data(), bytes.size()), {{"NAME", "value"}});
}
int main()
{
	std::ostringstream errors;
	auto *previous = std::cerr.rdbuf(errors.rdbuf());
	std::vector<Token> tokens;
	for (const char *line :
		 {"",
		  "  ",
		  "\t",
		  "$",
		  "echo $NAME",
		  "\"$NAME\"",
		  "'abc'",
		  "\"abc\"",
		  "|",
		  "||",
		  "&",
		  "&&",
		  ";",
		  "<",
		  ">",
		  "@4"})
		assert(LexBounded(line, tokens));
	for (const char *line :
		 {"\\", "'", "\"", "$'", "$\"", "echo \\", "echo \"\\", "echo $'\\", "echo 'abc", "echo \"abc"})
		assert(!LexBounded(line, tokens));
	assert(LexBounded("$NAME", tokens));
	assert(tokens.size() == 1 && tokens[0].value == "value");
	assert(LexBounded("$", tokens));
	assert(tokens.size() == 1 && tokens[0].value == "$");
	assert(LexBounded("$?", tokens));
	assert(tokens.size() == 1 && tokens[0].value == "$?");
	const std::string alphabet = "a '\"$\\|&=\n\x80";
	for (char a : alphabet)
		for (char b : alphabet)
			for (char c : alphabet)
			{
				const char data[] = {a, b, c};
				for (size_t length = 0; length <= sizeof data; ++length)
					(void)LexBounded(std::string_view(data, length), tokens);
			}
	std::cerr.rdbuf(previous);
}
