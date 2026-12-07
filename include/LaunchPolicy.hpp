#pragma once
#include <cstdint>
#include <string>

struct NdsImage
{
	std::string title, game_code;
	unsigned unit_code = 0;
	uint32_t arm9_size = 0, arm7_size = 0;
};
struct GameLaunchPlan
{
	std::string rom, save, bootstrap, configuration;
};
// Normalise native-SD paths without POSIX assumptions about the sd: volume.
int ResolveNativePath(const std::string &input, const std::string &cwd, std::string &result);
int ReadNdsImage(const std::string &path, NdsImage &image);
bool IsDsCardImage(const NdsImage &image);
// Read-only policy: existing DS saves only, no DSiWare or save creation.
int PlanGameLaunch(const std::string &input, const std::string &cwd, GameLaunchPlan &plan);
