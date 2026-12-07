// Exercise the real command implementations on a host filesystem. Only the
// console, radio and shell lifetime are stubbed; file operations are real.
#include "Commands.hpp"
#include "FilesystemCommands.hpp"
#include "NetUtils.hpp"

#include <cassert>
#include <filesystem>
#include <fstream>
#include <sstream>
#include <unistd.h>

namespace fs = std::filesystem;

bool Shell::fsInitialized()
{
	return true;
}
Shell::Shell(int index)
	: ostr{std::cout},
	  console{index}
{
}
Shell::~Shell() = default;
void Shell::SourceFile(const std::string &)
{
}
void CliPrompt::prepareForNextLine()
{
}
void Commands::wifi(const Context &)
{
}
void Commands::tcp(const Context &)
{
}
std::ostream &operator<<(std::ostream &out, const in_addr &)
{
	return out;
}

namespace Commands
{
void cd(const Context &);
void cat(const Context &);
} // namespace Commands

int main()
{
	const auto original = fs::current_path();
	char pattern[] = "/tmp/ndsh-filesystem-XXXXXX";
	const auto temporary = mkdtemp(pattern);
	assert(temporary);
	const fs::path root{temporary};
	fs::create_directory(root / "nested");
	std::ofstream(root / "nested/probe.txt") << "native SD probe\n";
	fs::current_path(root);

	Shell shell{0};
	std::ostringstream out, err;
	std::istringstream in;
	Env env{{"PWD", "/deliberately-stale"}};
	std::vector<std::string> args;
	Commands::Context ctx{out, err, in, args, env, shell};

	// cd must affect the directory used by the actual file API.
	args = {"cd", "nested"};
	Commands::cd(ctx);
	assert(err.str().empty());
	assert(fs::current_path() == root / "nested");

	// cat must open the same relative path that it checks, regardless of PWD.
	args = {"cat", "probe.txt"};
	Commands::cat(ctx);
	assert(out.str() == "native SD probe\n");
	assert(err.str().empty());

	out.str("");
	args = {"cat", (root / "nested/probe.txt").string()};
	Commands::cat(ctx);
	assert(out.str() == "native SD probe\n");
	assert(err.str().empty());

	// Invalid and non-directory targets leave the real working directory alone.
	args = {"cd", "missing"};
	Commands::cd(ctx);
	assert(!err.str().empty());
	assert(fs::current_path() == root / "nested");
	err.str("");
	args = {"cd", "probe.txt"};
	Commands::cd(ctx);
	assert(!err.str().empty());
	assert(fs::current_path() == root / "nested");

	err.str("");
	args = {"mkdir", "-p", "tools/reports"};
	Commands::mkdir(ctx);
	assert(err.str().empty());
	assert(fs::is_directory("tools/reports"));
	args = {"cp", "probe.txt", "tools/copy.txt"};
	Commands::cp(ctx);
	assert(err.str().empty());
	std::ifstream copied("tools/copy.txt");
	std::string line;
	std::getline(copied, line);
	assert(line == "native SD probe");
	copied.close();
	// Existing destinations must survive accidental duplicate copies.
	args = {"cp", "probe.txt", "tools/copy.txt"};
	Commands::cp(ctx);
	assert(!err.str().empty());
	err.str("");
	args = {"rename", "probe.txt", "tools/copy.txt"};
	Commands::rename(ctx);
	assert(!err.str().empty());
	assert(fs::exists("probe.txt"));
	err.str("");
	args = {"rename", "tools/copy.txt", "tools/moved.txt"};
	Commands::rename(ctx);
	assert(err.str().empty());
	assert(!fs::exists("tools/copy.txt"));
	args = {"rm", "tools/moved.txt", "probe.txt"};
	Commands::rm(ctx);
	assert(err.str().empty());
	assert(!fs::exists("tools/moved.txt"));
	assert(!fs::exists("probe.txt"));
	out.str("");
	args = {"ls", "missing"};
	Commands::ls(ctx);
	assert(!err.str().empty());
	err.str("");
	args = {"pwd"};
	Commands::pwd(ctx);
	assert(out.str() == fs::current_path().string() + "\n");
	fs::current_path(original);
	fs::remove_all(root);
}

extern "C" bool fatInitDefault()
{
	return false;
}
