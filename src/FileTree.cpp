// SPDX-License-Identifier: MIT
#include "FileTree.hpp"
#include <cerrno>
#include <filesystem>
namespace fs = std::filesystem;

static int Describe(const fs::path &path, size_t depth, FileEntry &entry)
{
	std::error_code ec;
	const auto type = fs::symlink_status(path, ec).type();
	if (ec)
		return ec.value();
	if (type == fs::file_type::not_found)
		return ENOENT;
	entry = {
		path.string(),
		type == fs::file_type::directory ? FileKind::Directory
		: type == fs::file_type::regular ? FileKind::Regular
										 : FileKind::Other,
		0,
		depth};
	if (entry.kind == FileKind::Regular)
		entry.size = fs::file_size(path, ec);
	return ec ? ec.value() : 0;
}
int WalkFileTree(const std::string &root, const std::function<int(const FileEntry &)> &visitor, TreeLimits limits)
{
	if (!visitor)
		return EINVAL;
	if (!limits.entries)
		return E2BIG;
	FileEntry entry;
	int error = Describe(root, 0, entry);
	if (error)
		return error;
	if ((error = visitor(entry)))
		return error;
	if (entry.kind != FileKind::Directory)
		return 0;
	std::error_code ec;
	if (!limits.depth)
		return fs::is_empty(root, ec) ? 0 : ec ? ec.value() : E2BIG;
	fs::recursive_directory_iterator it(root, fs::directory_options::none, ec), end;
	if (ec)
		return ec.value();
	size_t count = 1;
	while (it != end)
	{
		if (count++ == limits.entries)
			return E2BIG;
		error = Describe(it->path(), it.depth() + 1, entry);
		if (error)
			return error;
		if (entry.depth > limits.depth)
			return E2BIG;
		if ((error = visitor(entry)))
			return error;
		if (entry.kind == FileKind::Directory && entry.depth == limits.depth)
		{
			const bool empty = fs::is_empty(it->path(), ec);
			if (ec)
				return ec.value();
			if (!empty)
				return E2BIG;
			it.disable_recursion_pending();
		}
		it.increment(ec);
		if (ec)
			return ec.value();
	}
	return 0;
}
