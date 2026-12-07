#include "Commands.hpp"
#include "LaunchPolicy.hpp"
#include <cassert>
#include <filesystem>
#include <fstream>
#include <sstream>
#include <unistd.h>
#include <vector>

namespace Commands
{
void play(const Context &);
void gba(const Context &);
void games(const Context &);
void run(const Context &);
} // namespace Commands
static std::string launched;
extern "C" int ddev_nds_launch_local(const char *path)
{
	launched = path;
	return EIO;
}
Shell::Shell(int index)
	: ostr(std::cout),
	  console(index)
{
}
Shell::~Shell() = default;
bool Shell::fsInitialized()
{
	return true;
}
void CliPrompt::prepareForNextLine()
{
}
static void Image(const std::string &path)
{
	std::vector<char> data(544);
	data[12] = 'A';
	data[13] = 'B';
	data[14] = 'C';
	data[15] = 'E';
	data[0x21] = 2;
	data[0x2c] = 16;
	data[0x30] = 16;
	data[0x31] = 2;
	data[0x3c] = 16;
	std::ofstream out(path, std::ios::binary);
	out.write(data.data(), data.size());
}
static std::string Read(const std::string &path)
{
	std::ifstream input(path, std::ios::binary);
	return std::string(std::istreambuf_iterator<char>(input), {});
}
int main()
{
	namespace fs = std::filesystem;
	auto original = fs::current_path();
	char pattern[] = "/tmp/ndsh-launch-command-XXXXXX";
	auto root = mkdtemp(pattern);
	assert(root);
	fs::current_path(root);
	fs::create_directories("sd:/NDS/saves");
	fs::create_directories("sd:/_nds");
	Image("sd:/NDS/game.nds");
	Image("sd:/_nds/nds-bootstrap-release.nds");
	std::ofstream("sd:/NDS/saves/game.sav") << "original save";
	const std::string before = "[NDS-BOOTSTRAP]\nCUSTOM_OPTION=preserved in backup\n";
	std::ofstream("sd:/_nds/nds-bootstrap.ini") << before;
	std::vector<std::string> args{"play", "--plan", "sd:/NDS/game.nds"};
	Env env;
	Shell shell(0);
	std::ostringstream out, err;
	std::istringstream in;
	Commands::Context ctx{out, err, in, args, env, shell};
	// Native tests don't have a devoptab cwd. Full sd: paths must work regardless.
	Commands::play(ctx);
	assert(err.str().empty());
	assert(out.str().find("SAV_PATH=sd:/NDS/saves/game.sav") != std::string::npos);
	assert(Read("sd:/_nds/nds-bootstrap.ini") == before);
	assert(launched.empty());
	args = {"games"};
	out.str("");
	Commands::games(ctx);
	assert(out.str().find("[ABCE]") != std::string::npos);
	args = {"games", "@1"};
	out.str("");
	Commands::games(ctx);
	assert(out.str() == "sd:/NDS/game.nds\n");
	args = {"play", "--plan", "@1"};
	out.str("");
	Commands::play(ctx);
	assert(err.str().empty());
	assert(out.str().find("NDS_PATH=sd:/NDS/game.nds") != std::string::npos);
	assert(Read("sd:/_nds/nds-bootstrap.ini") == before);
	args = {"play", "sd:/NDS/game.nds"};
	Commands::play(ctx);
	assert(launched == "sd:/_nds/nds-bootstrap-release.nds");
	assert(Read("sd:/_nds/nds-bootstrap.ini").find("NDS_PATH=sd:/NDS/game.nds") != std::string::npos);
	assert(Read("sd:/NDS/saves/game.sav") == "original save");
	std::string backup_path;
	size_t backups = 0;
	for (const auto &entry : fs::directory_iterator("sd:/Workbench/launch"))
	{
		assert(Read(entry.path().string()) == before);
		backup_path = entry.path().string();
		++backups;
	}
	assert(backups == 1);
	// A corrupted backup must stop a subsequent launch without changing config.
	std::ofstream("sd:/_nds/nds-bootstrap.ini", std::ios::trunc) << before;
	std::ofstream(backup_path, std::ios::trunc) << "corrupt backup";
	launched.clear();
	Commands::play(ctx);
	assert(launched.empty());
	assert(Read("sd:/_nds/nds-bootstrap.ini") == before);
	launched.clear();
	args = {"run", "sd:/NDS/game.nds"};
	Commands::run(ctx);
	assert(launched == "sd:/NDS/game.nds");
	fs::create_directories("sd:/GBA");
	Image("sd:/_nds/GBARunner2_arm7dldi_nodsp_dsi.nds");
	Image("sd:/_nds/nds-bootstrap-hb-release.nds");
	std::vector<unsigned char> gba_header(0xc0);
	gba_header[0xb2] = 0x96;
	unsigned sum = 0x19;
	for (unsigned i = 0xa0; i <= 0xbc; ++i)
		sum += gba_header[i];
	gba_header[0xbd] = static_cast<unsigned char>(0 - sum);
	std::ofstream gba_file("sd:/GBA/game.gba", std::ios::binary);
	gba_file.write(reinterpret_cast<const char *>(gba_header.data()), gba_header.size());
	gba_file.close();
	std::ofstream("sd:/GBA/game.sav") << "original GBA save";
	std::ofstream("sd:/_nds/nds-bootstrap.ini", std::ios::trunc) << "GBA configuration baseline\n";
	launched.clear();
	out.str("");
	err.str("");
	args = {"gba", "--plan", "sd:/GBA/game.gba"};
	Commands::gba(ctx);
	assert(err.str().empty() && launched.empty());
	assert(out.str().find("HOMEBREW_ARG=sd:/GBA/game.gba\n") != std::string::npos);
	assert(Read("sd:/_nds/nds-bootstrap.ini") == "GBA configuration baseline\n");
	args = {"games", "gba", "@1"};
	out.str("");
	Commands::games(ctx);
	assert(out.str() == "sd:/GBA/game.gba\n");
	args = {"gba", "--plan", "@1"};
	out.str("");
	Commands::gba(ctx);
	assert(err.str().empty());
	assert(out.str().find("HOMEBREW_ARG=sd:/GBA/game.gba\n") != std::string::npos);
	assert(Read("sd:/_nds/nds-bootstrap.ini") == "GBA configuration baseline\n");
	args = {"gba", "sd:/GBA/game.gba"};
	Commands::gba(ctx);
	assert(launched == "sd:/_nds/nds-bootstrap-hb-release.nds");
	assert(Read("sd:/GBA/game.sav") == "original GBA save");
	assert(Read("sd:/_nds/nds-bootstrap.ini").find("DSI_MODE=0\nBOOST_CPU=1") != std::string::npos);
	fs::current_path(original);
	fs::remove_all(root);
}
