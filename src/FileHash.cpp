// SPDX-License-Identifier: MIT
#include "FileHash.hpp"
#include "ddev_crypto.h"
#include <cerrno>
#include <filesystem>
#include <fstream>

int HashFile(const std::string &path, std::string &hex, void (*tick)())
{
	hex.clear();
	std::error_code ec;
	if (!std::filesystem::is_regular_file(path, ec))
		return ec ? ec.value() : EINVAL;
	std::ifstream file(path, std::ios::binary);
	if (!file)
		return errno ? errno : EIO;
	DdevSha state;
	ddev_sha_init(&state);
	char buffer[4096];
	while (file.read(buffer, sizeof buffer) || file.gcount())
	{
		ddev_sha_update(&state, buffer, file.gcount());
		if (tick)
			tick();
	}
	if (!file.eof())
		return EIO;
	uint8_t digest[32];
	ddev_sha_final(&state, digest);
	constexpr char digits[] = "0123456789abcdef";
	hex.reserve(64);
	for (auto byte : digest)
	{
		hex += digits[byte >> 4];
		hex += digits[byte & 15];
	}
	return 0;
}
