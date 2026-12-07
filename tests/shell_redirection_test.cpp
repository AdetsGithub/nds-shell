#include "Commands.hpp"
#include <cassert>
#include <filesystem>
#include <fstream>
#include <sstream>
#include <unistd.h>

static unsigned calls;
static std::string root;
namespace Commands
{
static void Capture(const Context &ctx)
{
	++calls;
	if (ctx.args.size() == 2 && ctx.args[1] == "input")
		ctx.out << ctx.in.rdbuf();
	else
		ctx.out << "output\n";
	ctx.err << "error\n";
}
const Map MAP{{"capture", Capture}};
} // namespace Commands
bool Shell::fsInitialized()
{
	return true;
}
const char *FilesystemRoot()
{
	return root.c_str();
}
void CliPrompt::prepareForNextLine()
{
}
void CliPrompt::setLineHistoryFromFile(const std::string &)
{
}
static std::string Read(const std::string &path)
{
	std::ifstream input(path);
	return {std::istreambuf_iterator<char>(input), {}};
}
int main()
{
	namespace fs = std::filesystem;
	char pattern[] = "/tmp/ndsh-shell-io-XXXXXX";
	const auto temporary = mkdtemp(pattern);
	assert(temporary);
	root = std::string(temporary) + '/';
	const auto original = fs::current_path();
	fs::current_path(root);
	std::ofstream("input.txt") << "input fixture\n";
	std::ostringstream console, errors;
	auto *old_out = std::cout.rdbuf(console.rdbuf());
	auto *old_err = std::cerr.rdbuf(errors.rdbuf());
	{
		Shell shell(0);
		shell.SetEnv("DONT_SAVE_HISTORY", "1");
		shell.ProcessLine("capture > output.txt");
		assert(Read("output.txt") == "output\n");
		shell.ProcessLine("capture 2> errors.txt");
		assert(Read("errors.txt") == "error\n");
		shell.ProcessLine("capture input < input.txt > copied.txt");
		assert(Read("copied.txt") == "input fixture\n");
		shell.ProcessLine("unknown-command 2> unknown-errors.txt");
		assert(Read("unknown-errors.txt").find("unknown command") != std::string::npos);
		const auto before = calls;
		shell.ProcessLine("capture 2> redirect-errors.txt > missing/file.txt");
		assert(Read("redirect-errors.txt").find("cannot open file for writing") != std::string::npos);
		assert(calls == before); // Failed redirection must not run the command.
		shell.ProcessLine("capture input < missing.txt");
		assert(calls == before);
		std::ofstream("untouched.txt") << "keep me\n";
		for (const char *line :
			 {"capture 9> untouched.txt", "capture 1< input.txt", "capture > untouched.txt ; capture"})
		{
			shell.ProcessLine(line);
			assert(calls == before);
			assert(Read("untouched.txt") == "keep me\n");
		}
		shell.ProcessLine("> created-only.txt");
		assert(fs::exists("created-only.txt") && fs::file_size("created-only.txt") == 0);
		std::ofstream(".ndsh") << "capture\n";
		const auto before_empty = calls;
		shell.ProcessLine("\"\"");
		assert(calls == before_empty);
		std::ofstream("batch.ndsh") << "capture\ncapture\n";
		shell.ProcessLine("batch > batch-output.txt 2> batch-errors.txt");
		assert(Read("batch-output.txt") == "output\noutput\n");
		assert(Read("batch-errors.txt") == "error\nerror\n");
		const auto previous = console.str();
		shell.ProcessLine("capture");
		assert(console.str() == previous + "output\nerror\n");
	}
	std::cout.rdbuf(old_out);
	std::cerr.rdbuf(old_err);
	fs::current_path(original);
	fs::remove_all(root);
}
