#pragma once
#include <cstddef>
#include <cstdint>
#include <functional>
#include <string>

enum class FileKind
{
	Directory,
	Regular,
	Other
};
struct FileEntry
{
	std::string path;
	FileKind kind;
	uintmax_t size = 0;
	size_t depth = 0;
};
struct TreeLimits
{
	size_t entries = 8192, depth = 16;
};
// Visits the root and descendants, never following symlinks. Stops on visitor
// errors or bounds, returning positive errno. Partial output is never success.
int WalkFileTree(const std::string &root, const std::function<int(const FileEntry &)> &visitor, TreeLimits limits = {});
