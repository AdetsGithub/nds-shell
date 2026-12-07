#pragma once
#include "LaunchPolicy.hpp"
#include <cstddef>
#include <string>
#include <vector>

struct GameEntry
{
	std::string path;
	NdsImage image;
};
// Direct children only, sorted by filename. Hidden/invalid/non-card images are omitted.
int ListNdsGames(const std::string &directory, std::vector<GameEntry> &games, size_t limit = 512);
// @1 selects the first entry. Ordinary paths are left for the launch policy to resolve.
int SelectGame(std::string reference, const std::vector<GameEntry> &games, std::string &path);
