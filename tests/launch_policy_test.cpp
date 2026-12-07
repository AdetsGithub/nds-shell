#include "LaunchPolicy.hpp"
#include <cassert>
#include <filesystem>
#include <fstream>
#include <unistd.h>
#include <vector>

static void Image(const std::string &path)
{
	std::vector<unsigned char> data(544);
	const char title[] = "TEST ROM";
	for (size_t i = 0; i < sizeof title - 1; ++i)
		data[i] = title[i];
	data[12] = 'A';
	data[13] = 'B';
	data[14] = 'C';
	data[15] = 'E';
	data[0x20] = 0;
	data[0x21] = 2;
	data[0x2c] = 16;
	data[0x30] = 16;
	data[0x31] = 2;
	data[0x3c] = 16;
	std::ofstream output(path, std::ios::binary);
	output.write(reinterpret_cast<char *>(data.data()), data.size());
}
int main()
{
	std::string path;
	assert(ResolveNativePath("../NDS/a.nds", "sd:/apps", path) == 0 && path == "sd:/NDS/a.nds");
	assert(ResolveNativePath("../../a.nds", "sd:/", path) == 0 && path == "sd:/a.nds");
	assert(ResolveNativePath("sd:/NDS/../GBA/a.nds", "sd:/apps", path) == 0 && path == "sd:/GBA/a.nds");
	assert(ResolveNativePath("/NDS/a.nds", "sd:/apps", path) == 0 && path == "sd:/NDS/a.nds");
	assert(ResolveNativePath("fat:/a.nds", "sd:/", path) != 0);
	assert(ResolveNativePath("a\nNDS_PATH=x", "sd:/", path) != 0);
	assert(ResolveNativePath(std::string(300, 'a'), "sd:/", path) != 0);
	const auto original = std::filesystem::current_path();
	char pattern[] = "/tmp/ndsh-launch-XXXXXX";
	const char *temporary = mkdtemp(pattern);
	assert(temporary);
	namespace fs = std::filesystem;
	fs::current_path(temporary);
	fs::create_directories("sd:/NDS/saves");
	fs::create_directories("sd:/_nds");
	Image("sd:/NDS/game.nds");
	Image("sd:/_nds/nds-bootstrap-release.nds");
	NdsImage image;
	assert(ReadNdsImage("sd:/NDS/game.nds", image) == 0);
	assert(image.title == "TEST ROM" && image.game_code == "ABCE");
	assert(image.arm9_size == 16 && image.arm7_size == 16);
	GameLaunchPlan plan;
	assert(PlanGameLaunch("game.nds", "sd:/NDS", plan) != 0); // Never invent a save.
	std::ofstream("sd:/NDS/saves/game.sav") << "save data";
	assert(PlanGameLaunch("game.nds", "sd:/NDS", plan) == 0);
	assert(plan.save == "sd:/NDS/saves/game.sav");
	assert(plan.configuration.find("NDS_PATH=sd:/NDS/game.nds\n") != std::string::npos);
	std::ofstream("sd:/NDS/game.sav") << "different save";
	assert(PlanGameLaunch("game.nds", "sd:/NDS", plan) != 0); // Ambiguous saves must stop.
	fs::remove("sd:/NDS/game.sav");
	std::fstream edit("sd:/NDS/game.nds", std::ios::in | std::ios::out | std::ios::binary);
	edit.seekp(0x12);
	edit.put(3);
	edit.close();
	assert(PlanGameLaunch("game.nds", "sd:/NDS", plan) != 0); // DSiWare needs another save policy.
	fs::resize_file("sd:/NDS/game.nds", 520);
	assert(ReadNdsImage("sd:/NDS/game.nds", image) != 0); // Truncated ARM extents.
	fs::current_path(original);
	fs::remove_all(temporary);
}
