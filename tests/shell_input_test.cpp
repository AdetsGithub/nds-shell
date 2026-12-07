#include "Commands.hpp"
#include <cassert>
#include <sstream>

static std::vector<std::string> captured;
namespace Commands
{
static void Capture(const Context &ctx)
{
	captured = ctx.args;
}
const Map MAP{{"capture", Capture}};
} // namespace Commands
bool Shell::fsInitialized()
{
	return false;
}
const char *FilesystemRoot()
{
	return "/";
}
void CliPrompt::prepareForNextLine()
{
}
void CliPrompt::setLineHistoryFromFile(const std::string &)
{
}

int main()
{
	std::ostringstream output, errors;
	auto *old_out = std::cout.rdbuf(output.rdbuf());
	auto *old_err = std::cerr.rdbuf(errors.rdbuf());
	{
		Shell shell(0);
		shell.SetEnv("DEBUG", "1");
		shell.ProcessLine("");
		shell.ProcessLine(" \t\r\n ");
		shell.ProcessLine("$UNDEFINED");
		assert(captured.empty());
		shell.ProcessLine("capture \"unfinished");
		assert(captured.empty());
		shell.ProcessLine("capture $");
		assert((captured == std::vector<std::string>{"capture", "$"}));
		shell.ProcessLine(" capture @4 ");
		assert((captured == std::vector<std::string>{"capture", "@4"}));
	}
	std::cout.rdbuf(old_out);
	std::cerr.rdbuf(old_err);
}
