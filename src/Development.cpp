// SPDX-License-Identifier: MIT
#include "Development.hpp"
#include "BinaryTools.hpp"
#include "CliPrompt.hpp"
#include "FileCopy.hpp"
#include "FileHash.hpp"
#include "FileTree.hpp"
#include "GameCatalog.hpp"
#include "GbaPolicy.hpp"
#include "HashArt.hpp"
#include "Inventory.hpp"
#include "LaunchPolicy.hpp"
#include "Lexer.hpp"
#include "Monotonic.hpp"
#include "NetworkProbe.hpp"
#include "Parser.hpp"
#include "Storage.hpp"
#include "TextFilter.hpp"
#include "WorkbenchLayout.hpp"
#include "WorkbenchRelease.hpp"
#include "version.h"
#include <cerrno>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <nds.h>
#include <sstream>

static unsigned input_events, button_events, touch_events, touch_down, touch_x, touch_y;
static int commands_active;
static CliPrompt *active_prompt;
DevelopmentCommandGuard::DevelopmentCommandGuard()
{
	++commands_active;
}
DevelopmentCommandGuard::~DevelopmentCommandGuard()
{
	--commands_active;
}
void DevelopmentPrompt(CliPrompt *prompt)
{
	active_prompt = prompt;
}
static int idle()
{
	return commands_active == 0;
}

static int test(const char *name, char *result, size_t capacity)
{
	if (std::strcmp(name, "publish") == 0)
	{
#ifdef NDSH_DEV_LAUNCHER
		return ENOTSUP;
#else
		const char *source = ddev_nds_running_path();
		if (!source || !*source)
			return ENOTSUP;
		const int error = PublishWorkbench(FilesystemRoot(), source);
		if (error)
			return error;
		std::snprintf(result, capacity, "{\"published\":true,\"path\":\"sd:/apps/Workbench/Workbench.nds\"}");
		return 0;
#endif
	}
	if (std::strcmp(name, "copy") == 0)
	{
		const char *source = "sd:/DSiDev/work/results/copy-source.bin";
		const char *target = "sd:/DSiDev/work/results/copy-target.bin";
		const char *legacy = "sd:/DSiDev/work/results/copy-legacy.bin";
		std::ofstream fixture(source, std::ios::binary);
		for (unsigned i = 0; i < 12345; ++i)
			fixture.put(static_cast<char>(i));
		fixture.close();
		if (!fixture)
			return EIO;
		if (std::remove(target) && errno != ENOENT)
			return errno;
		if (std::remove(legacy) && errno != ENOENT)
			return errno;
		std::error_code remove_error, status_error, legacy_error;
		(void)std::filesystem::remove(legacy, remove_error);
		(void)std::filesystem::symlink_status(source, status_error);
		std::filesystem::copy_file(source, legacy, std::filesystem::copy_options::none, legacy_error);
		int error = CopyFileExclusive(source, target);
		std::string before, after;
		if (!error)
			error = HashFile(source, before);
		// A second copy must preserve the destination even when its input changes.
		std::ofstream changed(source, std::ios::binary | std::ios::trunc);
		changed << "different source content";
		changed.close();
		if (!changed && !error)
			error = EIO;
		const int overwrite_error = error ? -1 : CopyFileExclusive(source, target);
		std::ofstream diagnostic("sd:/DSiDev/work/results/copy-check.txt");
		diagnostic << "legacy_remove_errno=" << remove_error.value() << '\n'
				   << "legacy_lstat_errno=" << status_error.value() << '\n'
				   << "legacy_copy_errno=" << legacy_error.value() << '\n'
				   << "copy_errno=" << error << '\n'
				   << "overwrite_errno=" << overwrite_error << '\n';
		diagnostic.close();
		if (error)
			return error;
		if (overwrite_error != EEXIST)
			return EIO;
		if ((error = HashFile(target, after)))
			return error;
		if (before != after)
			return EIO;
		if ((error = HashFile(target, after)) || after != before)
			return error ? error : EIO;
		std::snprintf(
			result,
			capacity,
			"{\"copy_verified\":true,\"overwrite_refused\":true,\"legacy_errno\":%d}",
			legacy_error.value());
		return 0;
	}
	if (std::strcmp(name, "filter") == 0)
	{
		const char *input_path = "sd:/DSiDev/work/results/filter-input.tsv";
		const char *output_path = "sd:/DSiDev/work/results/filter-output.tsv";
		std::ofstream fixture(input_path);
		fixture << "port\tstate\n2224\topen\n1\treset\n";
		fixture.close();
		if (!fixture)
			return EIO;
		std::ifstream input(input_path);
		std::ofstream output(output_path);
		GrepOptions options;
		options.numbers = true;
		FilterStats stats;
		const int error = GrepFixed(input, output, "open", options, stats);
		output.close();
		if (error)
			return error;
		if (!output || stats.lines != 3 || stats.matches != 1)
			return EIO;
		std::ifstream readback(output_path);
		const std::string text((std::istreambuf_iterator<char>(readback)), {});
		if (text != "2:2224\topen\n")
			return EIO;
		std::snprintf(result, capacity, "{\"lines\":3,\"matches\":1,\"readback\":true}");
		return 0;
	}
	if (std::strcmp(name, "find") == 0)
	{
		std::ofstream output("sd:/DSiDev/work/results/find.txt");
		unsigned count = 0;
		bool boot = false, gba = false;
		const int error = WalkFileTree(
			FilesystemRoot(),
			[&](const FileEntry &entry)
			{
				++count;
				boot = boot || entry.path == "sd:/BOOT.NDS";
				gba = gba || entry.path == "sd:/GBA";
				output << entry.path << '\n';
				return output ? 0 : EIO;
			});
		output.close();
		if (error)
			return error;
		if (!output || !boot || !gba)
			return EIO;
		std::snprintf(result, capacity, "{\"entries\":%u,\"boot_found\":true,\"gba_found\":true}", count);
		return 0;
	}
	if (std::strcmp(name, "syntax") == 0)
	{
		// Suppress expected fixture diagnostics; never redirect a user's command.
		std::ostringstream errors;
		struct RestoreError
		{
			std::streambuf *previous;
			~RestoreError() { std::cerr.rdbuf(previous); }
		} restore{std::cerr.rdbuf(errors.rdbuf())};
		std::vector<Token> tokens;
		for (const char *invalid : {"'", "\"", "\\", "$'", "$\""})
			if (LexLine(tokens, invalid, {}))
				return EIO;
		const char bounded[] = {'"', 'x'};
		if (LexLine(tokens, std::string_view(bounded, sizeof bounded), {}))
			return EIO;
		std::vector<IoRedirect> redirects;
		std::vector<EnvAssign> assignments;
		std::vector<std::string> arguments;
		if (!LexLine(tokens, "play --plan @4", {}) || !ParseTokens(tokens, redirects, assignments, arguments) ||
			arguments != std::vector<std::string>{"play", "--plan", "@4"})
			return EIO;
		redirects.clear();
		assignments.clear();
		arguments.clear();
		if (!LexLine(tokens, "capture state=open '' \"2\">file", {}) ||
			!ParseTokens(tokens, redirects, assignments, arguments) ||
			arguments != std::vector<std::string>{"capture", "state=open", "", "2"} || redirects.size() != 1 ||
			redirects[0].fd != 1)
			return EIO;
		for (const char *invalid : {"echo a | echo b", "echo a && echo b", "echo 9>file"})
		{
			redirects.clear();
			assignments.clear();
			arguments.clear();
			if (!LexLine(tokens, invalid, {}) || ParseTokens(tokens, redirects, assignments, arguments))
				return EIO;
		}
		std::printf("\e[2J\e[HDSi shell syntax: PASS\nBounded input / operator checks\nBuild: %s\n", GIT_HASH.data());
		std::snprintf(result, capacity, "{\"syntax\":true,\"bounded_input\":true,\"invalid_controls_rejected\":true}");
		return 0;
	}
	if (std::strcmp(name, "gba-plan") == 0)
	{
		const char *configuration = "sd:/_nds/nds-bootstrap.ini";
		const char *save = "sd:/GBA/Pokemon - Emerald Version (USA, Europe).sav";
		std::string configuration_before, save_before, after;
		int error = HashFile(configuration, configuration_before);
		if (error)
			return error;
		if ((error = HashFile(save, save_before)))
			return error;
		GbaLaunchPlan plan;
		error = PlanGbaLaunch("sd:/GBA/Pokemon - Emerald Version (USA, Europe).gba", "sd:/", plan);
		if (error)
			return error;
		if (!plan.existing_save)
			return EIO;
		if ((error = HashFile(configuration, after)) || after != configuration_before)
			return error ? error : EIO;
		if ((error = HashFile(save, after)) || after != save_before)
			return error ? error : EIO;
		std::ofstream output("sd:/DSiDev/work/results/gba-plan.ini");
		output << plan.configuration;
		output.close();
		if (!output)
			return EIO;
		std::snprintf(
			result,
			capacity,
			"{\"gba_planned\":true,\"existing_save\":true,\"save_unchanged\":true,\"bootstrap_unchanged\":true}");
		return 0;
	}
	if (std::strcmp(name, "network") == 0)
	{
		// Fixed laptop-owned fixtures only. Never reenter the agent during a hook.
		const NetworkProbe::Hooks hooks{
			MonotonicMilliseconds,
			[]()
			{
				swiWaitForVBlank();
				return true;
			}};
		const auto open = NetworkProbe::Tcp("10.42.0.1", 2224, 1500, hooks);
		const auto refused = NetworkProbe::Tcp("10.42.0.1", 1, 1500, hooks);
		std::ofstream output("sd:/DSiDev/work/results/network.tsv");
		output << "address\tport\tstate\tms\terrno\n";
		output << "10.42.0.1\t2224\t" << NetworkProbe::StateName(open.state) << '\t' << open.elapsed_ms << '\t'
			   << open.error << '\n';
		output << "10.42.0.1\t1\t" << NetworkProbe::StateName(refused.state) << '\t' << refused.elapsed_ms << '\t'
			   << refused.error << '\n';
		output.close();
		if (!output)
			return EIO;
		std::snprintf(
			result,
			capacity,
			"{\"open\":\"%s\",\"closed\":\"%s\"}",
			NetworkProbe::StateName(open.state),
			NetworkProbe::StateName(refused.state));
		return open.state == NetworkProbe::State::Open &&
					   (refused.state == NetworkProbe::State::Refused || refused.state == NetworkProbe::State::Reset)
				   ? 0
				   : EIO;
	}
	if (std::strcmp(name, "catalog") == 0 || std::strcmp(name, "gba-catalog") == 0)
	{
		std::vector<GameEntry> entries;
		const bool gba = std::strcmp(name, "gba-catalog") == 0;
		const int error = gba ? ListGbaGames("sd:/GBA", entries) : ListNdsGames("sd:/NDS", entries);
		if (error)
			return error;
		std::ofstream output(gba ? "sd:/DSiDev/work/results/gba-games.tsv" : "sd:/DSiDev/work/results/games.tsv");
		output << "index\tcode\ttitle\tpath\n";
		for (size_t i = 0; i < entries.size(); ++i)
			output << i + 1 << '\t' << entries[i].game_code << '\t' << entries[i].title << '\t' << entries[i].path
				   << '\n';
		output.close();
		if (!output)
			return EIO;
		std::snprintf(result, capacity, "{\"games\":%u}", static_cast<unsigned>(entries.size()));
		return 0;
	}
	if (std::strcmp(name, "play-plan") == 0)
	{
		GameLaunchPlan plan;
		const int error = PlanGameLaunch("sd:/NDS/Mario Kart.nds", "sd:/", plan);
		if (error)
			return error;
		std::ofstream output("sd:/DSiDev/work/results/launch-plan.ini");
		output << plan.configuration;
		output.close();
		if (!output)
			return EIO;
		std::snprintf(result, capacity, "{\"planned\":true,\"configuration_changed\":false}");
		return 0;
	}
	if (std::strcmp(name, "triage") == 0)
	{
		static constexpr char fixture[] = "DSi workbench\n\0ELF-test\1TAIL";
		const std::string path = std::string(FilesystemRoot()) + "DSiDev/work/results/triage.bin";
		std::ofstream file(path, std::ios::binary | std::ios::trunc);
		file.write(fixture, sizeof fixture - 1);
		file.close();
		if (!file)
			return EIO;
		std::string digest;
		int error = HashFile(path, digest);
		if (error)
			return error;
		if (digest != "e26647dd5b8f8789223d647f9459f5642ded64afb9734e96fbc08ff5c6cf4f9b")
			return EIO;
		std::ifstream input(path, std::ios::binary);
		std::ostringstream report;
		error = BinaryTools::Hexdump(input, report, 256);
		if (error)
			return error;
		input.clear();
		input.seekg(0);
		error = BinaryTools::Strings(input, report, 4);
		if (error)
			return error;
		input.clear();
		input.seekg(0);
		BinaryTools::Counts counts;
		error = BinaryTools::Count(input, counts);
		if (error || counts.bytes != sizeof fixture - 1)
			return EIO;
		report << "SHA-256: " << digest << '\n';
		if (!DrawHashArt(digest, report))
			return EIO;
		report << "lines=" << counts.lines << " words=" << counts.words << " bytes=" << counts.bytes << '\n';
		std::ofstream output(std::string(FilesystemRoot()) + "DSiDev/work/results/triage.txt");
		output << report.str();
		output.close();
		if (!output)
			return EIO;
		std::printf(
			"\e[2J\e[HDSi workbench\nNative SD binary triage: PASS\nSHA-256: verified\nHexdump / strings / wc: "
			"PASS\nBuild: %s\n",
			GIT_HASH.data());
		DrawHashArt(digest, std::cout);
		std::snprintf(
			result,
			capacity,
			"{\"test\":\"triage\",\"sha256\":\"%s\",\"bytes\":%llu}",
			digest.c_str(),
			static_cast<unsigned long long>(counts.bytes));
		return 0;
	}
	if (std::strcmp(name, "organize") == 0)
	{
		const int error = OrganizeWorkbench(FilesystemRoot());
		std::snprintf(result, capacity, "{\"layout\":1,\"receipts\":\"sd:/Workbench/migrations\"}");
		return error;
	}
	if (std::strcmp(name, "inventory") == 0)
	{
		std::ofstream output("sd:/DSiDev/work/results/inventory.jsonl", std::ios::trunc);
		if (!output)
			return EIO;
		const int error = WriteInventory(FilesystemRoot(), output);
		output.close();
		if (!output)
			return EIO;
		std::snprintf(result, capacity, "{\"inventory\":\"results/inventory.jsonl\"}");
		return error;
	}
	if (std::strcmp(name, "input-check") == 0)
	{
		std::snprintf(result, capacity, "{\"input_events\":%u}", input_events);
		return button_events && touch_events ? 0 : EIO;
	}
	if (std::strcmp(name, "smoke") != 0)
		return ENOENT;
	input_events = button_events = touch_events = 0;
	if (active_prompt)
	{
		active_prompt->clearLineHistory();
		active_prompt->prepareForNextLine();
	}
	std::vector<Token> tokens;
	std::vector<IoRedirect> redirects;
	std::vector<EnvAssign> assignments;
	std::vector<std::string> arguments;
	Env environment;
	if (!LexLine(tokens, "echo DSiDev > sd:/DSiDev/work/results/smoke.txt", environment) ||
		!ParseTokens(tokens, redirects, assignments, arguments) || arguments.size() != 2 || redirects.size() != 1)
		return EIO;
	// The fixture is controlled text only, never a user's shell session.
	std::printf("\e[2J\e[HDSiDev nds-shell test\nBuild: %s\nParser: PASS\n", GIT_HASH.data());
	std::snprintf(result, capacity, "{\"test\":\"smoke\",\"parser\":true,\"build\":\"%s\"}", GIT_HASH.data());
	return 0;
}
void DevelopmentInit()
{
	DdevHooks hooks{ddev_nds_launch, test, ddev_nds_capture, idle};
#ifdef NDSH_DEV_LAUNCHER
	const char *application = "launcher";
#else
	const char *application = "nds-shell";
#endif
	const int result = ddev_nds_init(application, GIT_REVISION, &hooks);
	if (result)
	{
		std::printf(
			"DSiDev failed: %s\nError %d: %s\nSTART: local shell\n",
			ddev_nds_startup_stage(),
			result,
			std::strerror(result));
	}
	else
	{
		std::printf("DSiDev: waiting for laptop\nSTART: local shell\n");
	}
}
void DevelopmentTick()
{
	ddev_nds_tick();
	if (((~REG_KEYINPUT) & (KEY_L | KEY_R | KEY_SELECT)) == (KEY_L | KEY_R | KEY_SELECT))
	{
		ddev_nds_stop();
		std::printf("DSiDev stopped by physical controls.\n");
	}
}
void DevelopmentInput(unsigned &held, unsigned &pressed, unsigned &x, unsigned &y)
{
	ddev_nds_input(&held, &pressed, &x, &y);
	if (ddev_nds_testing() && pressed)
	{
		++input_events;
		if (pressed & ~KEY_TOUCH)
			++button_events;
		if (pressed & KEY_TOUCH)
			++touch_events;
	}
	touch_down = ddev_nds_testing() && (pressed & KEY_TOUCH);
	touch_x = x;
	touch_y = y;
}

int DevelopmentKeyboard()
{
	return touch_down ? keyboardGetKey(touch_x, touch_y) : 0;
}
