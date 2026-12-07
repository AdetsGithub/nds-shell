#include "FileCopy.hpp"
#include <cassert>
#include <filesystem>
#include <fstream>
#include <unistd.h>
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
	assert(CopyFileExclusive(root.string(), (root / "bad").string()) != 0 && !fs::exists(root / "bad"));
	assert(CopyFileExclusive((root / "missing").string(), (root / "bad").string()) != 0);
	assert(CopyFileExclusive(source.string(), (root / "missing/bad").string()) != 0);
	fs::remove_all(root);
}
