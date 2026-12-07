#include "FileCopy.hpp"
#include <cassert>
#include <cerrno>
#include <cstdarg>
#include <fcntl.h>
#include <filesystem>
#include <fstream>
#include <unistd.h>
#ifdef NDSH_TEST_IGNORED_EXCL
// Model the physical DSi driver: accept open flags but ignore exclusivity.
extern "C" int __real_open(const char *, int, ...);
extern "C" int __wrap_open(const char *path, int flags, ...)
{
	mode_t mode = 0;
	if (flags & O_CREAT)
	{
		va_list args;
		va_start(args, flags);
		mode = va_arg(args, int);
		va_end(args);
	}
	return __real_open(path, flags & ~O_EXCL, mode);
}
#endif
static std::string Read(const std::filesystem::path &path)
{
	std::ifstream input(path, std::ios::binary);
	return {std::istreambuf_iterator<char>(input), {}};
}
int main()
{
	namespace fs = std::filesystem;
	char pattern[] = "/tmp/ndsh-copy-XXXXXX";
	const auto directory = mkdtemp(pattern);
	assert(directory);
	const fs::path root(directory), source = root / "input", target = root / "output";
	std::string data(12345, '\0');
	for (size_t i = 0; i < data.size(); ++i)
		data[i] = i % 256;
	std::ofstream input(source, std::ios::binary);
	input.write(data.data(), data.size());
	input.close();
	assert(CopyFileExclusive(source.string(), target.string()) == 0);
	assert(Read(target) == data);
	std::ofstream(source, std::ios::binary | std::ios::trunc) << "changed source";
	assert(CopyFileExclusive(source.string(), target.string()) == EEXIST && Read(target) == data);
	data = "changed source";
	assert(CopyFileExclusive(source.string(), source.string()) != 0 && Read(source) == data);
	fs::create_symlink(root / "absent", root / "link");
	assert(CopyFileExclusive(source.string(), (root / "link").string()) == EEXIST);
	assert(!fs::exists(root / "absent"));
	assert(CopyFileExclusive(root.string(), (root / "bad").string()) != 0 && !fs::exists(root / "bad"));
	assert(CopyFileExclusive((root / "missing").string(), (root / "bad").string()) != 0);
	assert(CopyFileExclusive(source.string(), (root / "missing/bad").string()) != 0);
	fs::remove_all(root);
}
