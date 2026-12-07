#include "FileTree.hpp"
#include <cassert>
#include <cerrno>
#include <filesystem>
#include <fstream>
#include <set>
#include <unistd.h>
int main()
{
	namespace fs = std::filesystem;
	char pattern[] = "/tmp/ndsh-tree-XXXXXX";
	const auto temporary = mkdtemp(pattern);
	assert(temporary);
	const fs::path root(temporary);
	fs::create_directory(root / "nested");
	std::ofstream(root / "nested/file.txt") << "abc";
	std::ofstream(root / ".hidden") << "secret content must not be read";
	fs::create_directory_symlink(root, root / "cycle");
	std::set<std::string> paths;
	auto collect = [&](const FileEntry &entry)
	{
		paths.insert(entry.path);
		if (entry.path == (root / "nested/file.txt").string())
			assert(entry.size == 3 && entry.depth == 2);
		return 0;
	};
	assert(WalkFileTree(root.string(), collect) == 0 && paths.size() == 5);
	assert(
		WalkFileTree(
			(root / "cycle").string(),
			[&](const FileEntry &e)
			{
				assert(e.kind == FileKind::Other);
				return 0;
			}) == 0);
	assert(WalkFileTree(root.string(), collect, {1, 16}) == E2BIG);
	assert(WalkFileTree(root.string(), collect, {8192, 1}) == E2BIG);
	assert(WalkFileTree(root.string(), collect, {8192, 0}) == E2BIG);
	unsigned calls = 0;
	assert(
		WalkFileTree(
			root.string(),
			[&](const FileEntry &)
			{
				++calls;
				return ECANCELED;
			}) == ECANCELED &&
		calls == 1);
	paths.clear();
	assert(
		WalkFileTree(
			(root / "nested/file.txt").string(),
			[&](const FileEntry &e)
			{
				paths.insert(e.path);
				assert(e.depth == 0);
				return 0;
			}) == 0 &&
		paths.size() == 1);
	fs::create_directory(root / "empty");
	assert(WalkFileTree((root / "empty").string(), collect, {1, 0}) == 0);
	fs::remove_all(root);
	assert(WalkFileTree(root.string(), collect) != 0);
}
