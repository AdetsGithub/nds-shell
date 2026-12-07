// SPDX-License-Identifier: MIT
#include "Commands.hpp"
#include "Development.hpp"
#include "FileTree.hpp"
#include <cerrno>
#include <cstring>
namespace Commands
{
void find(const Context &ctx)
{
	if (!Shell::fsInitialized())
	{
		ctx.err << "find: fs not initialized\n";
		return;
	}
	std::string root = ".";
	size_t index = 1;
	if (ctx.args.size() > 1 && ctx.args[1] != "-type")
		root = ctx.args[index++];
	char filter = 0;
	if (index < ctx.args.size())
	{
		if (ctx.args.size() != index + 2 || ctx.args[index] != "-type" ||
			(ctx.args[index + 1] != "f" && ctx.args[index + 1] != "d"))
		{
			ctx.err << "usage: find [path] [-type f|d]\n";
			return;
		}
		filter = ctx.args[index + 1][0];
	}
	const int error = WalkFileTree(
		root,
		[&](const FileEntry &entry)
		{
			DevelopmentTick();
			if (!filter || (filter == 'f' && entry.kind == FileKind::Regular) ||
				(filter == 'd' && entry.kind == FileKind::Directory))
				ctx.out << entry.path << '\n';
			return ctx.out ? 0 : EIO;
		});
	if (error)
		ctx.err << "find: " << std::strerror(error) << " (walk incomplete)\n";
}
} // namespace Commands
