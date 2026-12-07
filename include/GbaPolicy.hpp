#pragma once
#include <string>

struct GbaImage
{
	std::string title, game_code;
};
struct GbaLaunchPlan
{
	std::string rom, save, runner, bootstrap, configuration;
	bool existing_save = false;
};
// Structural header and extent checks; this is not an authenticity check.
int ReadGbaImage(const std::string &path, GbaImage &image);
// Read-only plan using the installed ARM7 no-DSP runner and homebrew bootstrap.
// Save creation/detection remains the runner's responsibility.
int PlanGbaLaunch(const std::string &input, const std::string &cwd, GbaLaunchPlan &plan);
