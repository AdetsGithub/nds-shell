// SPDX-License-Identifier: MIT
#include "GbaPolicy.hpp"
#include "LaunchPolicy.hpp"
#include <cerrno>
#include <filesystem>
#include <fstream>

namespace fs = std::filesystem;
int ReadGbaImage(const std::string &path, GbaImage &image)
{
	image = {};
	std::ifstream input(path, std::ios::binary);
	if (!input)
		return errno ? errno : EIO;
	unsigned char header[0xc0];
	input.read(reinterpret_cast<char *>(header), sizeof header);
	if (input.gcount() != sizeof header)
		return EINVAL;
	input.seekg(0, std::ios::end);
	if (!input)
		return EIO;
	if (input.tellg() > 32 * 1024 * 1024)
		return ENOTSUP;
	if (header[0xb2] != 0x96)
		return EINVAL;
	unsigned sum = 0x19;
	for (unsigned i = 0xa0; i <= 0xbc; ++i)
		sum += header[i];
	if (static_cast<unsigned char>(0 - sum) != header[0xbd])
		return EINVAL;
	for (unsigned i = 0xa0; i < 0xac && header[i]; ++i)
		image.title += header[i] >= 32 && header[i] <= 126 ? char(header[i]) : '.';
	while (!image.title.empty() && image.title.back() == ' ')
		image.title.pop_back();
	for (unsigned i = 0xac; i < 0xb0; ++i)
		image.game_code += header[i] >= 32 && header[i] <= 126 ? char(header[i]) : '.';
	return 0;
}
int PlanGbaLaunch(const std::string &input, const std::string &cwd, GbaLaunchPlan &plan)
{
	plan = {};
	int error = ResolveNativePath(input, cwd, plan.rom);
	if (error)
		return error;
	std::string extension = fs::path(plan.rom).extension().string();
	for (char &c : extension)
		if (c >= 'A' && c <= 'Z')
			c += 'a' - 'A';
	if (extension != ".gba" && extension != ".agb")
		return EINVAL;
	GbaImage image;
	if ((error = ReadGbaImage(plan.rom, image)))
		return error;
	fs::path save(plan.rom);
	save.replace_extension(".sav");
	plan.save = save.string();
	const auto other = (save.parent_path() / "saves" / save.filename()).string();
	std::error_code ec;
	// A save stored elsewhere must not be silently replaced by a new adjacent save.
	if (fs::exists(other, ec))
		return EEXIST;
	if (ec)
		return ec.value();
	plan.existing_save = fs::exists(plan.save, ec);
	if (ec)
		return ec.value();
	if (plan.existing_save)
	{
		if (!fs::is_regular_file(plan.save, ec))
			return ec ? ec.value() : EINVAL;
		if (!fs::file_size(plan.save, ec))
			return ec ? ec.value() : EINVAL;
		if (ec)
			return ec.value();
	}
	// This installed variant avoids requiring DSP/DSi WRAM access. The bootstrap
	// supplies the legacy ARM7 DLDI SD interface; the native loader does not.
	plan.runner = "sd:/_nds/GBARunner2_arm7dldi_nodsp_dsi.nds";
	plan.bootstrap = "sd:/_nds/nds-bootstrap-hb-release.nds";
	NdsImage executable;
	if ((error = ReadNdsImage(plan.runner, executable)))
		return error;
	if ((error = ReadNdsImage(plan.bootstrap, executable)))
		return error;
	plan.configuration = "[NDS-BOOTSTRAP]\nNDS_PATH=" + plan.runner + "\nHOMEBREW_ARG=" + plan.rom +
						 "\nRAM_DRIVE_PATH=\nDSI_MODE=0\nBOOST_CPU=1\nBOOST_VRAM=0\nLANGUAGE=-1\nCONSOLE_MODEL=0\n"
						 "QUIT_PATH=sd:/NDS/dsidev-launcher.nds\n";
	return 0;
}
