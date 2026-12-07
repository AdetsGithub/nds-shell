#include "FileHash.hpp"
#include "WorkbenchRelease.hpp"
#include <cassert>
#include <cerrno>
#include <filesystem>
#include <fstream>
#include <unistd.h>
#include <vector>
namespace fs = std::filesystem;
static void Image(const fs::path &path, char marker)
{
	std::vector<char> bytes(544);
	bytes[100] = marker;
	bytes[0x21] = 2;
	bytes[0x2c] = 16;
	bytes[0x30] = 16;
	bytes[0x31] = 2;
	bytes[0x3c] = 16;
	std::ofstream output(path, std::ios::binary);
	output.write(bytes.data(), bytes.size());
}
static std::string Read(const fs::path &path)
{
	std::ifstream input(path, std::ios::binary);
	return {std::istreambuf_iterator<char>(input), {}};
}
int main()
{
	char pattern[] = "/tmp/ndsh-release-XXXXXX";
	const auto temporary = mkdtemp(pattern);
	assert(temporary);
	const fs::path root(temporary), source = root / "source.nds";
	const auto target = root / "apps/Workbench/Workbench.nds";
	Image(source, 'a');
	assert(PublishWorkbench(root.string(), source.string()) == 0);
	assert(Read(source) == Read(target));
	assert(PublishWorkbench(root.string(), source.string()) == 0);
	const auto first = Read(target);
	std::string digest;
	assert(HashFile(target.string(), digest) == 0);
	Image(source, 'b');
	assert(PublishWorkbench(root.string(), source.string()) == 0);
	assert(Read(source) == Read(target));
	assert(Read(root / "archive/Workbench" / (digest + ".nds")) == first);
	assert(PublishWorkbench(root.string(), source.string()) == 0);
	// Refuse a corrupted archive rather than replace the current stable entry.
	assert(HashFile(target.string(), digest) == 0);
	std::ofstream(root / "archive/Workbench" / (digest + ".nds")) << "corrupt";
	const auto second = Read(target);
	Image(source, 'c');
	assert(PublishWorkbench(root.string(), source.string()) == EIO);
	assert(Read(target) == second);
	// Recover an interrupted activation before deciding the entry is current.
	Image(source, 'b');
	fs::rename(target, target.string() + ".old.ddev");
	assert(PublishWorkbench(root.string(), source.string()) == 0);
	assert(Read(target) == second);
	std::ofstream(source) << "not a ROM";
	assert(PublishWorkbench(root.string(), source.string()) != 0);
	assert(Read(target) == second);
	assert(PublishWorkbench(std::string("bad\0root", 8), source.string()) == EINVAL);
	fs::remove_all(root);
}
