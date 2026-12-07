// SPDX-License-Identifier: MIT
#include "Commands.hpp"
#include "FileCopy.hpp"
#include "FileHash.hpp"
#include "GameCatalog.hpp"
#include "GbaPolicy.hpp"
#include "LaunchPolicy.hpp"
#include "ddev_nds.h"
#include "ddev_storage.h"
#include <cerrno>
#include <cstdio>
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
static int InstallConfiguration(const std::string &configuration, const char *&stage)
{
	constexpr const char *target = "sd:/_nds/nds-bootstrap.ini";
	stage = "recover bootstrap configuration";
	int error = ddev_restore(target);
	if (error)
		return error;
	std::error_code ec;
	if (fs::exists(target, ec))
	{
		std::string digest;
		stage = "hash existing configuration";
		error = HashFile(target, digest);
		if (error)
			return error;
		const std::string directory = "sd:/Workbench/launch";
		stage = "create backup directory";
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
			stage = "clear backup staging";
			if (std::remove(staging.c_str()) && errno != ENOENT)
				return errno;
			stage = "copy configuration backup";
			error = CopyFileExclusive(target, staging);
			if (error)
				return error;
			std::string saved;
			error = HashFile(staging, saved);
			if (error || saved != digest)
				return error ? error : EIO;
			stage = "publish configuration backup";
			fs::rename(staging, backup, ec);
			if (ec)
				return ec.value();
		}
	}
	if (ec)
		return ec.value();
	const std::string temporary = std::string(target) + ".workbench.tmp";
	stage = "write launch configuration";
	std::ofstream output(temporary, std::ios::binary | std::ios::trunc);
	output << configuration;
	output.close();
	if (!output)
		return EIO;
	stage = "activate launch configuration";
	return ddev_replace(temporary.c_str(), target);
}
static int ResolveSelection(const std::string &reference, bool gba, std::string &path)
{
	if (!reference.starts_with('@'))
	{
		path = reference;
		return 0;
	}
	std::vector<GameEntry> entries;
	const int error = gba ? ListGbaGames("sd:/GBA", entries) : ListNdsGames("sd:/NDS", entries);
	if (error)
		return error;
	return SelectGame(reference, entries, path);
}
void games(const Context &ctx)
{
	if (!Shell::fsInitialized())
	{
		ctx.err << "games: fs not initialized\n";
		return;
	}
	const bool gba = ctx.args.size() > 1 && ctx.args[1] == "gba";
	const size_t selection = gba ? 2 : 1;
	if (ctx.args.size() > selection + 1 || (ctx.args.size() == selection + 1 && !ctx.args[selection].starts_with('@')))
	{
		ctx.err << "usage: games [gba] [@index]\n";
		return;
	}
	std::vector<GameEntry> entries;
	int error = gba ? ListGbaGames("sd:/GBA", entries) : ListNdsGames("sd:/NDS", entries);
	if (!error && ctx.args.size() == selection + 1)
	{
		std::string path;
		error = SelectGame(ctx.args[selection], entries, path);
		if (!error)
			ctx.out << path << '\n';
	}
	else if (!error)
	{
		ctx.out << (gba ? "GBA games: sd:/GBA\n" : "DS games: sd:/NDS\n");
		for (size_t i = 0; i < entries.size(); ++i)
			ctx.out << i + 1 << "  " << entries[i].title << " [" << entries[i].game_code << "]\n";
		if (gba)
			ctx.out << "games gba @1: path; gba --plan @1: preview\ngba @1: launch through runner\n";
		else
			ctx.out << "games @1: path; play --plan @1: preview\nplay @1: launch with existing save\n";
	}
	if (error)
		ctx.err << "games: " << std::strerror(error) << '\n';
}
void gba(const Context &ctx)
{
	if (!Shell::fsInitialized())
	{
		ctx.err << "gba: fs not initialized\n";
		return;
	}
	const bool dry = ctx.args.size() == 3 && ctx.args[1] == "--plan";
	if (!dry && ctx.args.size() != 2)
	{
		ctx.err << "usage: gba [--plan] <game.gba|@index>\n";
		return;
	}
	GbaLaunchPlan plan;
	const char *stage = "select GBA image";
	std::string selected;
	int error = ResolveSelection(ctx.args[dry ? 2 : 1], true, selected);
	if (!error)
	{
		stage = "plan GBA handoff";
		error = PlanGbaLaunch(selected, CurrentDirectory(), plan);
	}
	if (!error && dry)
	{
		ctx.out << plan.configuration;
		return;
	}
	if (!error)
		error = InstallConfiguration(plan.configuration, stage);
	if (!error)
	{
		ctx.out << "Launching GBA through homebrew bootstrap and the no-DSP runner.\n"
				<< "Exit/reboot to return; save handling belongs to the runner.\n"
				<< std::flush;
		stage = "chainload bootstrap";
		error = ddev_nds_launch_local(plan.bootstrap.c_str());
	}
	if (error)
		ctx.err << "gba: " << stage << ": " << std::strerror(error) << '\n';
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
		ctx.err << "usage: play [--plan] <ds-game.nds|@index>\n";
		return;
	}
	GameLaunchPlan plan;
	const char *stage = "select DS image";
	std::string selected;
	int error = ResolveSelection(ctx.args[dry ? 2 : 1], false, selected);
	if (!error)
	{
		stage = "plan DS handoff";
		error = PlanGameLaunch(selected, CurrentDirectory(), plan);
	}
	if (!error && dry)
	{
		ctx.out << plan.configuration;
		return;
	}
	if (!error)
		error = InstallConfiguration(plan.configuration, stage);
	if (!error)
	{
		ctx.out << "Launching DS game with existing save. Exit/reboot to return.\n" << std::flush;
		stage = "chainload bootstrap";
		error = ddev_nds_launch_local(plan.bootstrap.c_str());
	}
	if (error)
		ctx.err << "play: " << stage << ": " << std::strerror(error)
				<< "\nRequires a DS game, one existing nonempty .sav (adjacent or saves/), and nds-bootstrap.\n";
}
} // namespace Commands
