// SPDX-License-Identifier: MIT
#include "FileCopy.hpp"
#include <cerrno>
#include <cstdio>
#include <fcntl.h>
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
	// Native DSi FAT also ignores O_EXCL. No cooperative tick or other writer
	// runs between this check and open; retain O_EXCL for kernels supporting it.
	if (!lstat(destination.c_str(), &metadata))
		return EEXIST;
	if (errno != ENOENT)
		return errno ? errno : EIO;
	FILE *input = std::fopen(source.c_str(), "rb");
	if (!input)
		return errno ? errno : EIO;
	// Some embedded newlib versions accept but ignore fopen's C11 'x' mode.
	// Request exclusivity at the device open layer, without O_TRUNC.
	const int descriptor = open(destination.c_str(), O_WRONLY | O_CREAT | O_EXCL, 0600);
	if (descriptor < 0)
	{
		const int error = errno ? errno : EIO;
		std::fclose(input);
		return error;
	}
	FILE *output = fdopen(descriptor, "wb");
	if (!output)
	{
		const int error = errno ? errno : EIO;
		close(descriptor);
		std::fclose(input);
		(void)std::remove(destination.c_str());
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
