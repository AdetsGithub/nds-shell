#include "GbaPolicy.hpp"
#include <cassert>
#include <filesystem>
#include <fstream>
#include <unistd.h>
#include <vector>
static void Nds(const std::string &path)
{
	std::vector<unsigned char> bytes(544);
	bytes[0x21] = 2;
	bytes[0x2c] = 16;
	bytes[0x30] = 16;
	bytes[0x31] = 2;
	bytes[0x3c] = 16;
	std::ofstream out(path, std::ios::binary);
	out.write(reinterpret_cast<const char *>(bytes.data()), bytes.size());
}
int main()
{
	namespace fs = std::filesystem;
	const auto original = fs::current_path();
	char pattern[] = "/tmp/ndsh-gba-XXXXXX";
	const auto directory = mkdtemp(pattern);
	assert(directory);
	fs::current_path(directory);
	fs::create_directories("sd:/GBA");
	fs::create_directories("sd:/_nds");
	Nds("sd:/_nds/GBARunner2_arm7dldi_nodsp_dsi.nds");
	Nds("sd:/_nds/nds-bootstrap-hb-release.nds");
	std::vector<unsigned char> header(0xc0);
	const char title[] = "GBA FIXTURE";
	for (unsigned i = 0; i < sizeof title - 1; ++i)
		header[0xa0 + i] = title[i];
	header[0xac] = 'T';
	header[0xad] = 'E';
	header[0xae] = 'S';
	header[0xaf] = 'T';
	header[0xb2] = 0x96;
	unsigned sum = 0x19;
	for (unsigned i = 0xa0; i <= 0xbc; ++i)
		sum += header[i];
	header[0xbd] = static_cast<unsigned char>(0 - sum);
	auto write = [&]()
	{
		std::ofstream out("sd:/GBA/game.gba", std::ios::binary);
		out.write(reinterpret_cast<const char *>(header.data()), header.size());
	};
	write();
	GbaImage image;
	assert(ReadGbaImage("sd:/GBA/game.gba", image) == 0 && image.title == "GBA FIXTURE");
	GbaLaunchPlan plan;
	assert(PlanGbaLaunch("game.gba", "sd:/GBA", plan) == 0);
	assert(!plan.existing_save && !fs::exists("sd:/GBA/game.sav"));
	assert(plan.configuration.find("HOMEBREW_ARG=sd:/GBA/game.gba\n") != std::string::npos);
	assert(plan.runner.find("nodsp") != std::string::npos);
	std::ofstream("sd:/GBA/game.sav") << "existing save";
	assert(PlanGbaLaunch("game.gba", "sd:/GBA", plan) == 0 && plan.existing_save);
	assert(fs::file_size("sd:/GBA/game.sav") == 13);
	fs::create_directories("sd:/GBA/saves");
	std::ofstream("sd:/GBA/saves/game.sav") << "alternate";
	assert(PlanGbaLaunch("game.gba", "sd:/GBA", plan) != 0);
	fs::remove("sd:/GBA/saves/game.sav");
	header[0xbd] ^= 1;
	write();
	assert(ReadGbaImage("sd:/GBA/game.gba", image) != 0);
	header[0xbd] ^= 1;
	write();
	fs::resize_file("sd:/GBA/game.gba", 100);
	assert(ReadGbaImage("sd:/GBA/game.gba", image) != 0);
	write();
	fs::resize_file("sd:/GBA/game.gba", 32 * 1024 * 1024 + 1);
	assert(ReadGbaImage("sd:/GBA/game.gba", image) != 0);
	write();
	fs::remove("sd:/_nds/nds-bootstrap-hb-release.nds");
	assert(PlanGbaLaunch("game.gba", "sd:/GBA", plan) != 0);
	fs::current_path(original);
	fs::remove_all(directory);
}
