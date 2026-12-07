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
void Commands::netcheck(const Context &)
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

	out.str("");
	err.str("");
	args = {"find", "tools", "-type", "d"};
	Commands::find(ctx);
	assert(err.str().empty());
	assert(out.str().find("tools/reports\n") != std::string::npos);
	out.str("");
	args = {"find", "missing"};
	Commands::find(ctx);
	assert(!err.str().empty());
	err.str("");
	std::ofstream("ports.tsv") << "port state\n22 open\n23 reset\n";
	out.str("");
	err.str("");
	args = {"grep", "-F", "-n", "open", "ports.tsv"};
	Commands::grep(ctx);
	assert(err.str().empty() && out.str() == "2:22 open\n");
	out.str("");
	in.clear();
	in.str("from input\nother\n");
	args = {"grep", "-F", "input"};
	Commands::grep(ctx);
	assert(err.str().empty() && out.str() == "from input\n");
	out.str("");
	args = {"grep", "-F", "", "ports.tsv"};
	Commands::grep(ctx);
	assert(out.str() == "port state\n22 open\n23 reset\n");
	out.str("");
	args = {"grep", "open", "ports.tsv"};
	Commands::grep(ctx);
	assert(!err.str().empty() && out.str().empty());
	err.str("");
	// Exercise the actual CLI wrappers, including options and binary input.
	std::ofstream binary("triage.bin", std::ios::binary);
	binary.write("abc\0defg\n", 9);
	binary.close();
	out.str("");
	err.str("");
	args = {"strings", "-n", "4", "triage.bin"};
	Commands::strings(ctx);
	assert(err.str().empty() && out.str() == "defg\n");
	out.str("");
	args = {"hexdump", "-n", "4", "triage.bin"};
	Commands::hexdump(ctx);
	assert(err.str().empty());
	assert(out.str().find("00000000  61 62 63 00") == 0);
	out.str("");
	args = {"hexdump", "-n", "-1", "triage.bin"};
	Commands::hexdump(ctx);
	assert(!err.str().empty() && out.str().empty());
	err.str("");
	args = {"wc", "triage.bin"};
	Commands::wc(ctx);
	assert(out.str() == "1 1 9 triage.bin\n");
	out.str("");
	args = {"sha256sum", "triage.bin"};
	Commands::sha256sum(ctx);
	assert(out.str() == "f2bde502bbf34ce8636f994f2cf023bef1fe3c13a0e2d581c9669918f0c14d18  triage.bin\n");
	out.str("");
	args = {"fingerprint", "triage.bin"};
	Commands::fingerprint(ctx);
	assert(out.str().find("f2bde502bbf34ce8636f994f2cf023bef1fe3c13a0e2d581c9669918f0c14d18") != std::string::npos);
	assert(out.str().find("+-----------------+") != std::string::npos);
	assert(err.str().empty());
	out.str("");
	args = {"cmp", "triage.bin", "triage.bin"};
	Commands::cmp(ctx);
	assert(out.str() == "identical (9 bytes)\n" && err.str().empty());
	std::ofstream("comparison.bin", std::ios::binary) << "abX";
	out.str("");
	args = {"cmp", "triage.bin", "comparison.bin"};
	Commands::cmp(ctx);
	assert(out.str() == "different at byte 3 (1-based)\n" && err.str().empty());
	out.str("");
	args = {"cmp", "triage.bin", "does-not-exist"};
	Commands::cmp(ctx);
	assert(out.str().empty() && !err.str().empty());
	err.str("");
	out.str("");
	std::ofstream("checksums.txt") << "f2bde502bbf34ce8636f994f2cf023bef1fe3c13a0e2d581c9669918f0c14d18  triage.bin\n"
								   << std::string(64, '0') << "  comparison.bin\n"
								   << std::string(64, '0') << "  absent.bin\n";
	args = {"sha256sum", "-c", "checksums.txt"};
	Commands::sha256sum(ctx);
	assert(err.str().empty());
	assert(out.str().find("triage.bin: OK\ncomparison.bin: FAILED\nabsent.bin: FAILED (") == 0);
	assert(out.str().ends_with("1 verified, 1 mismatched, 1 unreadable\n"));
	out.str("");
	std::ofstream("checksums.txt") << "malformed\n";
	Commands::sha256sum(ctx);
	assert(out.str().empty() && err.str().find("verification incomplete") != std::string::npos);
	fs::current_path(original);
	fs::remove_all(root);
}

extern "C" bool fatInitDefault()
{
	return false;
}
