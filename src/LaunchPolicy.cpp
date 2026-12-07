// SPDX-License-Identifier: MIT
#include "LaunchPolicy.hpp"
#include <cerrno>
#include <filesystem>
#include <fstream>
#include <vector>

namespace fs = std::filesystem;

int ResolveNativePath(const std::string &input, const std::string &cwd, std::string &result)
{
	result.clear();
	if (input.empty() || input.find_first_of("\r\n\\") != std::string::npos || input.find('\0') != std::string::npos)
		return EINVAL;
	std::string path;
	if (input.starts_with("sd:/"))
		path = input.substr(4);
	else if (input.starts_with('/'))
		path = input.substr(1);
	else
	{
		if (!cwd.starts_with("sd:/"))
			return EINVAL;
		path = cwd.substr(4) + '/' + input;
	}
	if (path.find(':') != std::string::npos)
		return EINVAL;
	std::vector<std::string> components;
	size_t begin = 0;
	while (begin <= path.size())
	{
		const auto end = path.find('/', begin);
		const auto part = path.substr(begin, end == std::string::npos ? end : end - begin);
		if (part == "..")
		{
			if (!components.empty())
				components.pop_back();
		}
		else if (!part.empty() && part != ".")
			components.push_back(part);
		if (end == std::string::npos)
			break;
		begin = end + 1;
	}
	result = "sd:/";
	for (size_t i = 0; i < components.size(); ++i)
	{
		if (i)
			result += '/';
		result += components[i];
	}
	if (result.size() > 255)
	{
		result.clear();
		return ENAMETOOLONG;
	}
	return 0;
}

static uint32_t Little32(const unsigned char *p)
{
	return uint32_t(p[0]) | uint32_t(p[1]) << 8 | uint32_t(p[2]) << 16 | uint32_t(p[3]) << 24;
}
int ReadNdsImage(const std::string &path, NdsImage &image)
{
	image = {};
	std::ifstream input(path, std::ios::binary);
	if (!input)
		return errno ? errno : EIO;
	unsigned char header[512];
	input.read(reinterpret_cast<char *>(header), sizeof header);
	if (input.gcount() != sizeof header)
		return EINVAL;
	input.seekg(0, std::ios::end);
	const auto size = input.tellg();
	if (size < 512)
		return EIO;
	for (unsigned at : {0x20u, 0x30u})
	{
		const uint32_t start = Little32(header + at), length = Little32(header + at + 12);
		if (!length || start < 512 || uint64_t(start) > uint64_t(size) || length > uint64_t(size) - start)
			return EINVAL;
	}
	for (unsigned i = 0; i < 12 && header[i]; ++i)
		image.title += header[i] >= 32 && header[i] <= 126 ? char(header[i]) : '.';
	while (!image.title.empty() && image.title.back() == ' ')
		image.title.pop_back();
	for (unsigned i = 12; i < 16; ++i)
		image.game_code += header[i] >= 32 && header[i] <= 126 ? char(header[i]) : '.';
	image.unit_code = header[0x12];
	image.arm9_size = Little32(header + 0x2c);
	image.arm7_size = Little32(header + 0x3c);
	return 0;
}

bool IsDsCardImage(const NdsImage &image)
{
	if (image.unit_code != 0 && image.unit_code != 2)
		return false;
	if (image.game_code.size() != 4)
		return false;
	for (char c : image.game_code)
		if (!((c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9')))
			return false;
	return true;
}

int PlanGameLaunch(const std::string &input, const std::string &cwd, GameLaunchPlan &plan)
{
	plan = {};
	int error = ResolveNativePath(input, cwd, plan.rom);
	if (error)
		return error;
	NdsImage image;
	error = ReadNdsImage(plan.rom, image);
	if (error)
		return error;
	// Retail DS/DSi-enhanced cards use four uppercase alphanumeric characters.
	// DSiWare has different public/private save handling and needs its own policy.
	if (!IsDsCardImage(image))
		return ENOTSUP;
	fs::path rom(plan.rom);
	const auto name = rom.stem().string() + ".sav";
	const auto adjacent = (rom.parent_path() / name).string();
	const auto savedir = (rom.parent_path() / "saves" / name).string();
	std::error_code ec;
	const bool has_adjacent = fs::exists(adjacent, ec);
	if (ec)
		return ec.value();
	const bool has_savedir = fs::exists(savedir, ec);
	if (ec)
		return ec.value();
	if (has_adjacent && has_savedir)
		return EEXIST;
	if (!has_adjacent && !has_savedir)
		return ENOENT;
	plan.save = has_savedir ? savedir : adjacent;
	if (!fs::is_regular_file(plan.save, ec))
		return ec ? ec.value() : EINVAL;
	if (!fs::file_size(plan.save, ec))
		return ec ? ec.value() : EINVAL;
	if (ec)
		return ec.value();
	plan.bootstrap = "sd:/_nds/nds-bootstrap-release.nds";
	error = ReadNdsImage(plan.bootstrap, image);
	if (error)
		return error;
	plan.configuration = "[NDS-BOOTSTRAP]\nNDS_PATH=" + plan.rom + "\nSAV_PATH=" + plan.save +
						 "\nQUIT_PATH=sd:/NDS/dsidev-launcher.nds\nLANGUAGE=-1\nDSI_MODE=0\nCONSOLE_MODEL=0\n"
						 "BOOST_CPU=-1\nBOOST_VRAM=0\nASYNC_CARD_READ=-1\nCARD_READ_DMA=-1\n";
	return 0;
}
