// SPDX-License-Identifier: MIT
#include "GameCatalog.hpp"
#include <algorithm>
#include <cerrno>
#include <charconv>
#include <filesystem>

namespace fs = std::filesystem;

static std::string FoldAscii(std::string value)
{
	for (char &c : value)
		if (c >= 'A' && c <= 'Z')
			c += 'a' - 'A';
	return value;
}
int ListNdsGames(const std::string &directory, std::vector<GameEntry> &games, size_t limit)
{
	games.clear();
	std::error_code ec;
	fs::directory_iterator it(directory, ec), end;
	if (ec)
		return ec.value();
	// Bound scanned entries as well as retained results, even in malformed folders.
	size_t scanned = 0;
	while (it != end)
	{
		if (++scanned > 8192)
		{
			games.clear();
			return E2BIG;
		}
		const auto name = it->path().filename().string();
		const auto extension = FoldAscii(it->path().extension().string());
		if (!name.empty() && name.front() != '.' && (extension == ".nds" || extension == ".srl") &&
			it->symlink_status(ec).type() == fs::file_type::regular)
		{
			GameEntry game{it->path().string(), {}};
			const int error = ReadNdsImage(game.path, game.image);
			if (error && error != EINVAL)
			{
				games.clear();
				return error;
			}
			if (!error && IsDsCardImage(game.image))
			{
				if (games.size() == limit)
				{
					games.clear();
					return E2BIG;
				}
				games.push_back(std::move(game));
			}
		}
		if (ec)
		{
			games.clear();
			return ec.value();
		}
		it.increment(ec);
		if (ec)
		{
			games.clear();
			return ec.value();
		}
	}
	std::sort(
		games.begin(),
		games.end(),
		[](const auto &left, const auto &right)
		{
			const auto a = FoldAscii(fs::path(left.path).filename().string());
			const auto b = FoldAscii(fs::path(right.path).filename().string());
			return a == b ? left.path < right.path : a < b;
		});
	return 0;
}
int SelectGame(std::string reference, const std::vector<GameEntry> &games, std::string &path)
{
	path.clear();
	if (reference.empty())
		return EINVAL;
	if (!reference.starts_with('@'))
	{
		path = reference;
		return 0;
	}
	size_t index = 0;
	const auto parsed = std::from_chars(reference.data() + 1, reference.data() + reference.size(), index);
	if (parsed.ec != std::errc{} || parsed.ptr != reference.data() + reference.size() || !index)
		return EINVAL;
	if (index > games.size())
		return ENOENT;
	path = games[index - 1].path;
	return 0;
}
