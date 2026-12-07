#include "Parser.hpp"

#include <cassert>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <sstream>
#include <unistd.h>

struct Parsed
{
	std::vector<Token> tokens;
	std::vector<IoRedirect> redirects;
	std::vector<EnvAssign> env;
	std::vector<std::string> args;
	bool parse(std::string_view line)
	{
		tokens.clear();
		redirects.clear();
		env.clear();
		args.clear();
		return LexLine(tokens, line, {}) && ParseTokens(tokens, redirects, env, args);
	}
};

int main()
{
	Parsed parsed;
	const std::vector<std::string> curl_args{"curl", "http://10.42.0.1:8000/probe.txt"};
	for (const auto *line :
		 {"curl http://10.42.0.1:8000/probe.txt > sd:/ndsh-probe.txt",
		  "curl http://10.42.0.1:8000/probe.txt >sd:/ndsh-probe.txt",
		  "curl http://10.42.0.1:8000/probe.txt>sd:/ndsh-probe.txt",
		  "> sd:/ndsh-probe.txt curl http://10.42.0.1:8000/probe.txt"})
	{
		assert(parsed.parse(line));
		assert(parsed.args == curl_args);
		assert(parsed.redirects.size() == 1);
		assert(parsed.redirects[0].fd == 1);
		assert(parsed.redirects[0].direction == IoRedirect::Direction::OUT);
		assert(parsed.redirects[0].filename == "sd:/ndsh-probe.txt");
	}
	assert(parsed.parse("echo test 2> sd:/errors.txt > sd:/output.txt"));
	assert((parsed.args == std::vector<std::string>{"echo", "test"}));
	assert(parsed.redirects.size() == 2);
	assert(parsed.redirects[0].fd == 2 && parsed.redirects[1].fd == 1);
	assert(parsed.parse("echo 2 > sd:/output.txt"));
	assert((parsed.args == std::vector<std::string>{"echo", "2"}));

	char pattern[] = "/tmp/ndsh-parser-XXXXXX";
	const auto temporary = mkdtemp(pattern);
	assert(temporary);
	const auto file = std::filesystem::path{temporary} / "input file.txt";
	std::ofstream(file) << "input fixture\n";
	for (const auto &line : {"cat < \"" + file.string() + "\"", "<\"" + file.string() + "\" cat"})
	{
		assert(parsed.parse(line));
		assert((parsed.args == std::vector<std::string>{"cat"}));
		assert(parsed.redirects.size() == 1 && parsed.redirects[0].fd == 0);
		assert(parsed.redirects[0].direction == IoRedirect::Direction::IN);
		assert(parsed.redirects[0].filename == file.string());
	}
	std::filesystem::remove_all(temporary);

	std::ostringstream errors;
	auto *old = std::cerr.rdbuf(errors.rdbuf());
	for (const auto *line :
		 {"echo >", "echo >   ", "echo > >file", "cat <", "cat < <file", "echo 999999999999999999999>file"})
		assert(!parsed.parse(line));
	std::cerr.rdbuf(old);
}
