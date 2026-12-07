// SPDX-License-Identifier: MIT
#include "GameCatalog.hpp"
#include "GbaPolicy.hpp"
#include "LaunchPolicy.hpp"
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
enum class Format
{
	Nds,
	Gba
};

static int ListGames(const std::string &directory, Format format, std::vector<GameEntry> &games, size_t limit)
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
		const bool candidate = format == Format::Nds ? extension == ".nds" || extension == ".srl"
													 : extension == ".gba" || extension == ".agb";
		if (!name.empty() && name.front() != '.' && candidate &&
			it->symlink_status(ec).type() == fs::file_type::regular)
		{
			GameEntry game{it->path().string(), {}, {}};
			int error;
			bool include = false;
			if (format == Format::Nds)
			{
				NdsImage image;
				error = ReadNdsImage(game.path, image);
				include = !error && IsDsCardImage(image);
				game.title = std::move(image.title);
				game.game_code = std::move(image.game_code);
			}
			else
			{
				GbaImage image;
				error = ReadGbaImage(game.path, image);
				include = !error;
				game.title = std::move(image.title);
				game.game_code = std::move(image.game_code);
			}
			if (error && error != EINVAL && error != ENOTSUP)
			{
				games.clear();
				return error;
			}
			if (include)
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
int ListNdsGames(const std::string &directory, std::vector<GameEntry> &games, size_t limit)
{
	return ListGames(directory, Format::Nds, games, limit);
}
int ListGbaGames(const std::string &directory, std::vector<GameEntry> &games, size_t limit)
{
	return ListGames(directory, Format::Gba, games, limit);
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
