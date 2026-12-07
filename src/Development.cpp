// SPDX-License-Identifier: MIT
#include "Development.hpp"
#include "CliPrompt.hpp"
#include "Inventory.hpp"
#include "Lexer.hpp"
#include "Parser.hpp"
#include "Storage.hpp"
#include "WorkbenchLayout.hpp"
#include "version.h"
#include <cerrno>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <nds.h>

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
