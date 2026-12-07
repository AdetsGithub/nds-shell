// SPDX-License-Identifier: MIT
#include "Development.hpp"
#include "FileCopy.hpp"
#include "FilesystemCommands.hpp"
#include "Storage.hpp"
#include <cstring>
#include <filesystem>
#include <fstream>
namespace fs = std::filesystem;
namespace Commands
{
void ls(const Context &ctx)
{
	if (!Shell::fsInitialized())
	{
		ctx.err << "\e[91mshell: fs not initialized\e[39m\n";
		return;
	}

	const std::string path = ctx.args.size() == 1 ? "." : ctx.args[1];

	std::error_code ec;
	fs::directory_iterator entry(path, ec), end;
	if (ec)
	{
		ctx.err << "ls: " << ec.message() << '\n';
		return;
	}
	while (entry != end)
	{
		ctx.out << entry->path().filename().string();
		if (entry->is_directory(ec))
			ctx.out << '/';
		ctx.out << '\n';
		if (ec)
		{
			ctx.err << "ls: " << ec.message() << '\n';
			return;
		}
		entry.increment(ec);
		if (ec)
		{
			ctx.err << "ls: " << ec.message() << '\n';
			return;
		}
	}
}

void cd(const Context &ctx)
{
	if (!Shell::fsInitialized())
	{
		ctx.err << "\e[91mshell: fs not initialized\e[39m\n";
		return;
	}

	const std::string path = ctx.args.size() == 1 ? FilesystemRoot() : ctx.args[1];
	std::error_code ec;
	fs::current_path(path, ec);
	if (ec)
	{
		ctx.err << "\e[91mcd: " << ec.message() << "\e[39m\n";
		return;
	}
	const auto cwd = fs::current_path(ec);
	if (!ec)
		ctx.shell.SetEnv("PWD", cwd.string());
}

void cat(const Context &ctx)
{
	if (!Shell::fsInitialized())
	{
		ctx.err << "\e[91mshell: fs not initialized\e[39m\n";
		return;
	}

	if (ctx.args.size() < 2)
	{
		ctx.err << "args: <filepath>\n";
		return;
	}

	std::error_code ec;
	if (!fs::exists(ctx.args[1], ec) && !ec)
	{
		ctx.err << "\e[91mcat: file does not exist: " << ctx.args[1] << "\e[39m\n";
		return;
	}
	else if (ec)
	{
		ctx.err << "\e[91mcat: " << ec.message() << "\e[39m\n";
		return;
	}

	const std::ifstream file{ctx.args[1]};

	if (!file)
	{
		ctx.err << "\e[91mcat: cannot open file: " << ctx.args[1] << "\e[39m\n";
		return;
	}

	ctx.out << file.rdbuf();
}

void rm(const Context &ctx)
{
	if (!Shell::fsInitialized())
	{
		ctx.err << "\e[91mshell: fs not initialized\e[39m\n";
		return;
	}

	if (ctx.args.size() == 1)
	{
		ctx.err << "args: <filepaths...>\n";
		return;
	}

	for (auto itr = ctx.args.cbegin() + 1; itr < ctx.args.cend(); ++itr)
	{
		std::error_code ec;
		if (!fs::remove(*itr, ec))
			ctx.err << "\e[91mrm: failed to remove: '" << *itr << "': " << ec.message() << "\e[39m\n";
	}
}

void rename(const Context &ctx)
{
	if (!Shell::fsInitialized())
	{
		ctx.err << "\e[91mshell: fs not initialized\e[39m\n";
		return;
	}

	if (ctx.args.size() != 3)
	{
		ctx.err << "args: <oldpath> <newpath>\n";
		return;
	}

	std::error_code ec;
	if (fs::exists(ctx.args[2], ec))
	{
		ctx.err << "mv: destination already exists\n";
		return;
	}
	if (!ec)
		fs::rename(ctx.args[1], ctx.args[2], ec);
	if (ec)
		ctx.err << "\e[91mrename: " << ec.message() << "\e[39m\n";
}

void pwd(const Context &ctx)
{
	std::error_code ec;
	const auto path = fs::current_path(ec);
	if (ec)
		ctx.err << "pwd: " << ec.message() << '\n';
	else
		ctx.out << path.string() << '\n';
}

void mkdir(const Context &ctx)
{
	if (!Shell::fsInitialized())
	{
		ctx.err << "mkdir: fs not initialized\n";
		return;
	}
	const bool parents = ctx.args.size() > 1 && ctx.args[1] == "-p";
	const size_t first = parents ? 2 : 1;
	if (ctx.args.size() <= first)
	{
		ctx.err << "usage: mkdir [-p] <paths...>\n";
		return;
	}
	for (size_t i = first; i < ctx.args.size(); ++i)
	{
		std::error_code ec;
		const bool created = parents ? fs::create_directories(ctx.args[i], ec) : fs::create_directory(ctx.args[i], ec);
		if (ec || (!created && !parents))
			ctx.err << "mkdir: " << ctx.args[i] << ": " << (ec ? ec.message() : "already exists") << '\n';
	}
}
void cp(const Context &ctx)
{
	if (!Shell::fsInitialized())
	{
		ctx.err << "cp: fs not initialized\n";
		return;
	}
	if (ctx.args.size() != 3)
	{
		ctx.err << "usage: cp <source> <new-file>\n";
		return;
	}
	const int error = CopyFileExclusive(ctx.args[1], ctx.args[2], DevelopmentTick);
	if (error)
		ctx.err << "cp: " << std::strerror(error) << '\n';
}
} // namespace Commands
