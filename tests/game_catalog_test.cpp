#include "GameCatalog.hpp"
#include <cassert>
#include <filesystem>
#include <fstream>
#include <unistd.h>
#include <vector>

static void Image(const std::filesystem::path &path, const char *code = "ABCE", unsigned unit = 0)
{
	std::vector<unsigned char> bytes(544);
	bytes[0] = 'T';
	bytes[1] = 'E';
	bytes[2] = 'S';
	bytes[3] = 'T';
	for (unsigned i = 0; i < 4; ++i)
		bytes[12 + i] = code[i];
	bytes[0x12] = unit;
	bytes[0x21] = 2;
	bytes[0x2c] = 16;
	bytes[0x30] = 16;
	bytes[0x31] = 2;
	bytes[0x3c] = 16;
	std::ofstream out(path, std::ios::binary);
	out.write(reinterpret_cast<const char *>(bytes.data()), bytes.size());
}
static void Gba(const std::filesystem::path &path)
{
	std::vector<unsigned char> bytes(192);
	bytes[0xa0] = 'T';
	bytes[0xa1] = 'I';
	bytes[0xa2] = 'N';
	bytes[0xa3] = 'Y';
	bytes[0xac] = 'A';
	bytes[0xad] = 'B';
	bytes[0xae] = 'C';
	bytes[0xaf] = 'E';
	bytes[0xb2] = 0x96;
	bytes[0xbd] = 0x2;
	std::ofstream out(path, std::ios::binary);
	out.write(reinterpret_cast<const char *>(bytes.data()), bytes.size());
}
int main()
{
	namespace fs = std::filesystem;
	char pattern[] = "/tmp/ndsh-catalog-XXXXXX";
	const char *temporary = mkdtemp(pattern);
	assert(temporary);
	const fs::path root(temporary);
	Image(root / "Zeta.NDS");
	Image(root / "alpha.nds");
	Image(root / "hidden.srl", "ABCD", 3); // DSiWare is not a DS save-policy entry.
	Image(root / "homebrew.nds", "####");
	Image(root / "._metadata.nds");
	Image(root / "not-a-game.bin");
	std::ofstream(root / "broken.nds") << "truncated";
	fs::create_directory(root / "folder.nds");
	std::vector<GameEntry> entries;
	assert(ListNdsGames(root.string(), entries) == 0);
	assert(entries.size() == 2);
	assert(fs::path(entries[0].path).filename() == "alpha.nds");
	assert(fs::path(entries[1].path).filename() == "Zeta.NDS");
	std::string path;
	assert(SelectGame("@1", entries, path) == 0 && path == entries[0].path);
	assert(SelectGame("@2", entries, path) == 0 && path == entries[1].path);
	for (const char *invalid : {"@0", "@-1", "@", "@2x", "@999999999999999999999999999999999999"})
		assert(SelectGame(invalid, entries, path) != 0 && path.empty());
	assert(SelectGame("@3", entries, path) != 0);
	path = "@1";
	assert(SelectGame(path, entries, path) == 0 && path == entries[0].path);
	assert(SelectGame("some/path.nds", entries, path) == 0 && path == "some/path.nds");
	assert(ListNdsGames(root.string(), entries, 1) != 0 && entries.empty());
	Gba(root / "Emerald.GBA");
	Gba(root / "zeta.agb");
	Gba(root / "._hidden.gba");
	std::ofstream(root / "invalid.gba") << "short";
	std::filesystem::create_symlink(root / "Emerald.GBA", root / "link.gba");
	assert(ListGbaGames(root.string(), entries) == 0 && entries.size() == 2);
	assert(fs::path(entries[0].path).filename() == "Emerald.GBA");
	assert(entries[0].title == "TINY" && entries[0].game_code == "ABCE");
	assert(SelectGame("@2", entries, path) == 0 && fs::path(path).filename() == "zeta.agb");
	assert(ListGbaGames(root.string(), entries, 1) != 0 && entries.empty());
	fs::remove_all(root);
	assert(ListNdsGames(root.string(), entries) != 0 && entries.empty());
}
