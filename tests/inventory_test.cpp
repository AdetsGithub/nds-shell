#include "Inventory.hpp"
#include <cassert>
#include <cerrno>
#include <filesystem>
#include <fstream>
#include <sstream>
#include <unistd.h>

int main()
{
	namespace fs = std::filesystem;
	char pattern[] = "/tmp/ndsh-inventory-XXXXXX";
	auto temporary = mkdtemp(pattern);
	assert(temporary);
	const fs::path root(temporary);
	fs::create_directory(root / "games");
	std::ofstream(root / "games/test.nds") << "ROM";
	std::ofstream(root / "quote\"\n") << "private content must never appear";
	fs::create_directory_symlink(root, root / "cycle");
	std::ostringstream out;
	assert(WriteInventory(root.string(), out) == 0);
	const auto report = out.str();
	assert(report.find("\\\"\\u000a") != std::string::npos);
	assert(report.find("\"size\":3") != std::string::npos);
	assert(report.find("private content") == std::string::npos);
	assert(report.find("\"type\":\"other\"") != std::string::npos);
	out.str("");
	assert(WriteInventory(root.string(), out, 1) == E2BIG);
	fs::remove_all(root);
	assert(WriteInventory(root.string(), out) != 0);
}
