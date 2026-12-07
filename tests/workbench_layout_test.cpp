#include "WorkbenchLayout.hpp"
#include <cassert>
#include <filesystem>
#include <fstream>
#include <unistd.h>
int main()
{
	namespace fs = std::filesystem;
	char pattern[] = "/tmp/ndsh-layout-XXXXXX";
	const char *temporary = mkdtemp(pattern);
	assert(temporary);
	const fs::path root(temporary);
	auto move = [&]()
	{
		return MoveWithReceipt(root.string(), "a.nds", "apps/a.nds", "journal/a.txt");
	};
	std::ofstream(root / "a.nds") << "homebrew";
	assert(move() == 0);
	assert(!fs::exists(root / "a.nds"));
	assert(fs::exists(root / "apps/a.nds"));
	assert(move() == 0); // Power loss after rename can be resumed safely.
	std::ofstream(root / "apps/a.nds", std::ios::trunc) << "tampered";
	assert(move() != 0);
	std::ofstream(root / "a.nds") << "homebrew";
	assert(move() != 0); // Never overwrite a collision.
	fs::remove(root / "apps/a.nds");
	assert(move() == 0); // Prepared receipt can resume before rename too.
	fs::remove(root / "journal/a.txt");
	assert(move() != 0); // An unrelated destination isn't ours to adopt.
	assert(MoveWithReceipt(root.string(), "../a", "b", "journal/b") != 0);
	assert(MoveWithReceipt(root.string(), "/a", "b", "journal/b") != 0);
	fs::remove_all(root);
}
