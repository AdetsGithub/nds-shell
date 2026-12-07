#include "FileHash.hpp"
#include <cassert>
#include <filesystem>
#include <fstream>
#include <unistd.h>
int main()
{
	char pattern[] = "/tmp/ndsh-hash-XXXXXX";
	int fd = mkstemp(pattern);
	assert(fd >= 0);
	close(fd);
	std::string digest;
	assert(HashFile(pattern, digest) == 0);
	assert(digest == "e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855");
	std::ofstream(pattern) << "abc";
	assert(HashFile(pattern, digest) == 0);
	assert(digest == "ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad");
	std::ofstream big(pattern, std::ios::binary | std::ios::trunc);
	for (int i = 0; i < 1000000; ++i)
		big.put('a');
	big.close();
	assert(HashFile(pattern, digest) == 0);
	assert(digest == "cdc76e5c9914fb9281a1c7e284d73e67f1809a48a497200e046d39ccc7112cd0");
	std::filesystem::remove(pattern);
	assert(HashFile(pattern, digest) != 0);
	assert(digest.empty());
}
