// SPDX-License-Identifier: MIT
#include "FileCopy.hpp"
#include <cerrno>
#include <cstdio>
#include <sys/stat.h>
#include <unistd.h>

int CopyFileExclusive(const std::string &source, const std::string &destination, void (*tick)())
{
	if (source.find('\0') != std::string::npos || destination.find('\0') != std::string::npos)
		return EINVAL;
	struct stat metadata
	{
	};
	if (stat(source.c_str(), &metadata))
		return errno;
	if (!S_ISREG(metadata.st_mode))
		return EINVAL;
	FILE *input = std::fopen(source.c_str(), "rb");
	if (!input)
		return errno ? errno : EIO;
	FILE *output = std::fopen(destination.c_str(), "wbx");
	if (!output)
	{
		const int error = errno ? errno : EIO;
		std::fclose(input);
		return error;
	}
	int error = 0;
	char bytes[4096];
	for (;;)
	{
		const size_t count = std::fread(bytes, 1, sizeof bytes, input);
		if (count && std::fwrite(bytes, 1, count, output) != count)
		{
			error = errno ? errno : EIO;
			break;
		}
		if (tick)
			tick();
		if (count < sizeof bytes)
		{
			if (std::ferror(input))
				error = errno ? errno : EIO;
			break;
		}
	}
	if (std::fclose(input) && !error)
		error = errno ? errno : EIO;
	if (std::fflush(output) && !error)
		error = errno ? errno : EIO;
	if (!error && fsync(fileno(output)) < 0 && errno != ENOSYS && errno != EINVAL)
		error = errno ? errno : EIO;
	if (std::fclose(output) && !error)
		error = errno ? errno : EIO;
	if (error)
		(void)std::remove(destination.c_str());
	return error;
}
