// SPDX-License-Identifier: MIT
#include "Commands.hpp"
#include "FileHash.hpp"
#include "LaunchPolicy.hpp"
#include "ddev_nds.h"
#include "ddev_storage.h"
#include <cstring>
#include <filesystem>
#include <fstream>

namespace fs = std::filesystem;
namespace Commands
{
static std::string CurrentDirectory()
{
	std::error_code ec;
	const auto path = fs::current_path(ec);
	return ec ? "" : path.string();
}
void rominfo(const Context &ctx)
{
	if (!Shell::fsInitialized())
	{
		ctx.err << "rominfo: fs not initialized\n";
		return;
	}
	if (ctx.args.size() != 2)
	{
		ctx.err << "usage: rominfo <nds-file>\n";
		return;
	}
	NdsImage image;
	const int error = ReadNdsImage(ctx.args[1], image);
	if (error)
	{
		ctx.err << "rominfo: " << std::strerror(error) << '\n';
		return;
	}
	ctx.out << "Title: " << image.title << "\nGame code: " << image.game_code << "\nUnit: " << image.unit_code
			<< "\nARM9 bytes: " << image.arm9_size << "\nARM7 bytes: " << image.arm7_size << '\n';
}
void run(const Context &ctx)
{
	if (!Shell::fsInitialized())
	{
		ctx.err << "run: fs not initialized\n";
		return;
	}
	if (ctx.args.size() != 2)
	{
		ctx.err << "usage: run <homebrew.nds>\n";
		return;
	}
	std::string path;
	int error = ResolveNativePath(ctx.args[1], CurrentDirectory(), path);
	if (!error)
	{
		ctx.out << "Launching homebrew. Exit/reboot to return to the shell.\n" << std::flush;
		error = ddev_nds_launch_local(path.c_str());
	}
	if (error)
		ctx.err << "run: " << std::strerror(error) << '\n';
}
static int InstallConfiguration(const std::string &configuration)
{
	constexpr const char *target = "sd:/_nds/nds-bootstrap.ini";
	int error = ddev_restore(target);
	if (error)
		return error;
	std::error_code ec;
	if (fs::exists(target, ec))
	{
		std::string digest;
		error = HashFile(target, digest);
		if (error)
			return error;
		const std::string directory = "sd:/Workbench/launch";
		fs::create_directories(directory, ec);
		if (ec)
			return ec.value();
		const auto backup = directory + "/bootstrap-" + digest + ".ini";
		if (fs::exists(backup, ec))
		{
			std::string saved;
			error = HashFile(backup, saved);
			if (error || saved != digest)
				return error ? error : EIO;
		}
		else if (!ec)
		{
			const auto staging = backup + ".tmp";
			fs::remove(staging, ec);
			if (ec)
				return ec.value();
			fs::copy_file(target, staging, fs::copy_options::none, ec);
			if (ec)
				return ec.value();
			std::string saved;
			error = HashFile(staging, saved);
			if (error || saved != digest)
				return error ? error : EIO;
			fs::rename(staging, backup, ec);
			if (ec)
				return ec.value();
		}
	}
	if (ec)
		return ec.value();
	const std::string temporary = std::string(target) + ".workbench.tmp";
	std::ofstream output(temporary, std::ios::binary | std::ios::trunc);
	output << configuration;
	output.close();
	if (!output)
		return EIO;
	return ddev_replace(temporary.c_str(), target);
}
void play(const Context &ctx)
{
	if (!Shell::fsInitialized())
	{
		ctx.err << "play: fs not initialized\n";
		return;
	}
	const bool dry = ctx.args.size() == 3 && ctx.args[1] == "--plan";
	if ((!dry && ctx.args.size() != 2))
	{
		ctx.err << "usage: play [--plan] <ds-game.nds>\n";
		return;
	}
	GameLaunchPlan plan;
	int error = PlanGameLaunch(ctx.args[dry ? 2 : 1], CurrentDirectory(), plan);
	if (!error && dry)
	{
		ctx.out << plan.configuration;
		return;
	}
	if (!error)
		error = InstallConfiguration(plan.configuration);
	if (!error)
	{
		ctx.out << "Launching DS game with existing save. Exit/reboot to return.\n" << std::flush;
		error = ddev_nds_launch_local(plan.bootstrap.c_str());
	}
	if (error)
		ctx.err << "play: " << std::strerror(error)
				<< "\nRequires a DS game, one existing nonempty .sav (adjacent or saves/), and nds-bootstrap.\n";
}
} // namespace Commands
